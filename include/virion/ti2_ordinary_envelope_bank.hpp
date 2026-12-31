#pragma once
#include "ti2_part_control_owner.hpp"
#include "ti2_ordinary_envelope.hpp"

namespace virion::ti2 {
// One part's four ordinary descriptor banks. B12..B19 and the rate word belong
// to the executing DSP's caller-owned Globals, shared across retained parts.
// This is control/source ownership, not an alternate ADSR implementation.
class OrdinaryEnvelopeBank final {
public:
    using Status=part_control::Status;
    bool initialize(const part_control::Resources& resources,
                    const ti2_control_receivers::Metadata& metadata,
                    std::uint32_t part,
                    std::int32_t filterSlope,std::int32_t filterRelease) noexcept {
        if(!metadata.valid() || part>0xffffae)return false;
        for(const auto& receiver:part_control::receivers) {
            const auto binding=metadata.binding(receiver.ordinal);
            if(!binding || binding->callback!=receiver.callback)return false;
        }
        part_control::EnvelopeOwner owner;
        if(!owner.initialize(resources,part,filterSlope,filterRelease))return false;
        owner_=owner;metadata_=metadata;revisions_={};ready_=true;
        return true;
    }
    Status receive(unsigned ordinal,std::int32_t rawQ16,part_control::Globals& globals) noexcept {
        if(!ready_)return Status::uninitialized;
        // Live source pointers remain with the renderer. It observes the
        // published per-bank sustain revision and retargets its own states.
        part_control::Voices voices;
        const auto status=owner_.receive(ordinal,rawQ16,metadata_,globals,voices);
        if(status==Status::applied) {
            const auto* receiver=part_control::receiver(ordinal);
            if(receiver && receiver->stage==2)++revisions_[receiver->bank];
        }
        return status;
    }
    std::optional<amp_envelope::Descriptors> descriptors(unsigned bank,const part_control::Globals& globals)const noexcept {
        if(!ready_ || bank>=4)return std::nullopt;
        amp_envelope::Descriptors value;
        value.partR1=owner_.part()+6*bank;
        value.ordinary=owner_.ordinary()[bank];value.internal=globals.shared;
        return value;
    }
    bool synchronize(OrdinaryEnvelope& envelope,unsigned bank,const part_control::Globals& globals,
                     std::uint64_t& revision)const noexcept {
        const auto descriptor=descriptors(bank,globals);if(!descriptor)return false;
        const bool sustainReceiver=revision!=revisions_[bank];
        if(envelope.configured()) {
            if(envelope.amplitude()!=(bank==0))return false;
            if(!envelope.update(*descriptor,sustainReceiver))return false;
        } else if(!envelope.configure(*descriptor,bank==0))return false;
        revision=revisions_[bank];return true;
    }
    // Resolve the executing DSP's current shared descriptors on EVERY source
    // visit, even when no local receiver ran. Another retained part can change
    // B16/B18 without changing this part's sustain revision.
    std::optional<std::int32_t> visit(OrdinaryEnvelope& envelope,unsigned bank,
                    const part_control::Globals& globals,std::uint64_t& revision,unsigned shift)const noexcept {
        if(shift>7 || !envelope.active())return std::nullopt;
        const auto descriptor=descriptors(bank,globals);
        if(!descriptor || !descriptor->at(envelope.state().envelope.stage))return std::nullopt;
        if(!synchronize(envelope,bank,globals,revision))return std::nullopt;
        return envelope.visit(shift);
    }
    bool ready()const noexcept{return ready_;}
    std::uint64_t sustainRevision(unsigned bank)const noexcept{return bank<4?revisions_[bank]:0;}
private:
    part_control::EnvelopeOwner owner_{};
    ti2_control_receivers::Metadata metadata_{};
    std::array<std::uint64_t,4> revisions_{};
    bool ready_=false;
};
} // namespace virion::ti2
