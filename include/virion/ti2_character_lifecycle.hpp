#pragma once
#include "ti2_character_runtime.hpp"
#include <cstdint>

namespace virion::ti2::character {
// P541F6 compares owner identity, not selector or parameter-value equality.
// Operands are original signed24 owner words, not native object addresses.
constexpr bool ownerUpdateRequired(std::int32_t activeOwner,
                                   std::int32_t requestedOwner) noexcept {
    return activeOwner!=requestedOwner;
}
// P54270 demotes the old owner before a replacement owner is allocated.
constexpr std::int32_t oldOwnerStateAfterUpdate(std::int32_t state) noexcept {
    return state<0x50000?state:state==0x50000?0x40000:0x10000;
}
// P000E53, called by the owner's control service when X1F6D is nonzero.
// The caller supplies its recovered step and service epoch. No frame clock is
// inferred here. Result is written to X1F6E, X1F6D and X1F4C in the original.
inline std::optional<std::int32_t> advanceOwnerFade(std::int32_t state,
        std::int32_t gain,std::int32_t step) noexcept {
    if(!sampleWord(state)||gain<0||!sampleWord(gain)||step<0||!sampleWord(step))return std::nullopt;
    const auto next=state>0x40000?std::int64_t(gain)+step:std::int64_t(gain)-step;
    return std::int32_t(next<0?0:next>0x7fffff?0x7fffff:next);
}

// Single fixed-Character graph lifecycle, at explicitly supplied owner
// construction/activation boundaries. This is not the original owner-pool,
// background rebuild scheduler, voice fade service, or a float-bus bridge.
//
// A received selector write is an event even when its value is unchanged.
// A routine host setSettings refresh is not such an event. Program reception
// is separately explicit and also requests fresh construction. Construction
// initializes new histories; the replaced owner's histories are transferred
// to the caller for its separately qualified old-owner/tail policy.
class FixedLifecycle final {
public:
    enum class Reason { selectorReceived, programReceived };
    enum class Pending { none, needsConstruction, unsupportedSelector,
                         unsupportedRate, missingResource, constructed };

    bool setResource(const FixedCoefficientBank& bank) noexcept {
        if(!bank.valid())return false;
        active_.setResource(bank);next_.setResource(bank);
        if(rate_==bank.sampleRate)constructed_=false;
        return true;
    }
    void clearResources() noexcept {
        active_.clearResources();next_.clearResources();constructed_=false;
    }
    // Native setup ownership: caller stops rendering before rate/resource
    // changes. No claim that a firmware selector write changes sample rate.
    void prepare(unsigned rate) noexcept {
        rate_=rate;active_.prepare(rate);next_.prepare(rate);constructed_=false;
    }
    void reset() noexcept {
        active_.reset();next_.reset();constructed_=false;
    }
    void receiveSelector(unsigned selector) noexcept {
        request(selector,Reason::selectorReceived);
    }
    void receiveProgram(unsigned selector) noexcept {
        request(selector,Reason::programReceived);
    }
    Pending pending() const noexcept {
        if(!requested_)return Pending::none;
        if(!fixedTopology(selector_))return Pending::unsupportedSelector;
        if(rate_!=44100 && rate_!=48000)return Pending::unsupportedRate;
        if(!active_.resource(rate_))return Pending::missingResource;
        return constructed_?Pending::constructed:Pending::needsConstruction;
    }
    bool constructPending() noexcept {
        if(pending()!=Pending::needsConstruction)return false;
        // Copy only supplies validated resource ownership. reset discards all
        // copied graph, vector and gain-ramp history before construction.
        next_=active_;next_.reset();
        constructed_=next_.construct(selector_);
        return constructed_;
    }
    // Caller chooses the qualified activation epoch. Require a complete
    // original64 vector, and return the complete old owner without resetting
    // it. Caller-owned storage permits more than one outstanding old owner.
    bool activatePending(FixedRuntime& replacedOwner) noexcept {
        if(&replacedOwner==&active_ || &replacedOwner==&next_ ||
           pending()!=Pending::constructed || active_.graph().active())return false;
        replacedOwner=active_;active_=next_;next_.reset();
        requested_=false;constructed_=false;return true;
    }
    std::optional<WordStereo> process(WordStereo input) noexcept {
        return active_.process(input);
    }
    const FixedRuntime& active()const noexcept{return active_;}
    unsigned requestedSelector()const noexcept{return selector_;}
    Reason reason()const noexcept{return reason_;}
private:
    void request(unsigned selector,Reason reason) noexcept {
        selector_=selector;reason_=reason;requested_=true;constructed_=false;
        next_.reset();
    }
    FixedRuntime active_{},next_{};
    unsigned rate_=0,selector_=0;
    Reason reason_=Reason::selectorReceived;
    bool requested_=false,constructed_=false;
};
} // namespace virion::ti2::character
