#pragma once
#include "ti2_amp_envelope_owner.hpp"

namespace virion::ti2 {
// Streaming adapter for an ORIGINAL ordinary envelope bank. Descriptor and
// source state arithmetic belongs to amp_envelope; no seconds/ADSR law is
// evaluated here. The surrounding Engine owns the visit cadence, events,
// shared-descriptor publication and eventual physical-voice retirement.
class OrdinaryEnvelope final {
public:
    bool configure(const amp_envelope::Descriptors& descriptors,bool amplitude) noexcept {
        if(descriptors.partR1<0x40 || descriptors.partR1>0xffffc0)return false;
        if(configured_ && active_ && (descriptors.partR1!=descriptors_.partR1 || amplitude!=amplitude_))return false;
        for(auto d:descriptors.ordinary)
            if(!word(d.coefficient)||!word(d.target))return false;
        for(auto d:descriptors.internal)if(!word(d.coefficient)||!word(d.target))return false;
        descriptors_=descriptors;amplitude_=amplitude;configured_=true;return true;
    }
    bool update(const amp_envelope::Descriptors& descriptors,bool sustainReceiver) noexcept {
        if(!configured_ || descriptors.partR1!=descriptors_.partR1)return false;
        if(!configure(descriptors,amplitude_))return false;
        if(sustainReceiver)amp_envelope::retargetSustain(state_,descriptors_,true);
        return true;
    }
    void start(std::int32_t trigger=1) noexcept {
        if(!configured_ || trigger<0)return;
        amp_envelope::initializeAtLevel(state_,descriptors_.partR1,trigger,amplitude_?0x1000:0);
        active_=true;released_=false;
    }
    void release(bool ownerReleases) noexcept {
        if(!configured_ || !active_ || !ownerReleases)return;
        amp_envelope::release(state_,descriptors_.partR1,true);released_=true;
    }
    // One actual source-owner visit. No private clock, ramp, automatic stage
    // skipping or quiet-release mutation. A failed visit preserves all state.
    std::optional<std::int32_t> visit(unsigned shift) noexcept {
        if(!configured_ || !active_)return std::nullopt;
        return amp_envelope::service(state_,descriptors_,shift);
    }
    bool configured()const noexcept{return configured_;}
    bool amplitude()const noexcept{return amplitude_;}
    bool active()const noexcept{return active_;}
    bool released()const noexcept{return released_;}
    void retire()noexcept{active_=false;}
    const amp_envelope::State& state()const noexcept{return state_;}
    const amp_envelope::Descriptors& descriptors()const noexcept{return descriptors_;}
private:
    static bool word(std::int32_t value)noexcept{return value>=-8388608 && value<=8388607;}
    amp_envelope::State state_{};
    amp_envelope::Descriptors descriptors_{};
    bool configured_=false,amplitude_=false,active_=false,released_=false;
};
} // namespace virion::ti2
