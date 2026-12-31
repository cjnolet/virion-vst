#pragma once
#include "ti2_kernels.hpp"
#include <array>
#include <istream>
#include <optional>
#include <string>

namespace virion::ti2::amp_envelope {
// Original ordinary AMP descriptor owner. All values are original integer
// words; this is not the native audible envelope/interpolation adapter.
struct State {
    EnvelopeState envelope{}; // L:voice+0; X:voice+1 stage address
    std::int32_t marker=0;     // Y:voice+1
    std::int64_t timer48=0;    // L:voice+2, signed 48-bit countdown
    std::int32_t highWord() const noexcept {
        return std::int32_t(envelope.level48/(std::int64_t{1}<<24));
    }
};
struct Descriptor {
    std::int32_t coefficient=0; // X:stage
    std::int32_t target=0;      // Y:stage (+$169 for external stage)
};
// Caller-supplied original template (X/Y C00..C05) and shared X/Y B12..B19.
// Shared descriptors belong to the executing firmware part/context, not each
// voice. Keep one bank for that context and resolve the current pointer anew.
struct Descriptors {
    std::uint32_t partR1=0;
    std::array<Descriptor,6> ordinary{};
    std::array<Descriptor,8> internal{};
    std::optional<Descriptor> at(std::uint32_t stage) const noexcept {
        if(stage>=partR1-0x40 && stage<partR1-0x3a)return ordinary[stage-(partR1-0x40)];
        if(stage>=0xb12 && stage<=0xb19)return internal[stage-0xb12];
        return std::nullopt;
    }
    // P4F48C..49C, after the original coefficient/target setters.
    void refreshSharedSlope() noexcept {
        internal[6]=ordinary[2]; // B18
        internal[4]={ordinary[2].coefficient>0?-0x1000:0x800,ordinary[1].target}; // B16
    }
    // Values are the existing exact envelope-table/control helpers' integer
    // results. Original setter writes affect descriptors, never level/fraction.
    void setAttackCoefficient(std::int32_t c) noexcept { ordinary[0].coefficient=c; }
    void setDecayCoefficient(std::int32_t c) noexcept { ordinary[1].coefficient=c; }
    void setReleaseCoefficient(std::int32_t c) noexcept { ordinary[4].coefficient=c; }
    // Sustain (P4F447) additionally scans selected-part voices using
    // retargetSustain below. That scan belongs to the caller's actual owner list.
    void setSustainTarget(std::int32_t target) noexcept {
        ordinary[1].target=target;refreshSharedSlope();
    }
    // P4F451..467. The neutral slope leaves the prior target word intact.
    // Pass target $100 for raw<64, $7F0000 for raw>64, nullopt for raw64.
    // The raw branch must not be inferred from a potentially rounded coefficient.
    void setSlopeCoefficient(std::int32_t coefficient,std::optional<std::int32_t> target) noexcept {
        ordinary[2].coefficient=coefficient;
        if(target)ordinary[2].target=*target;
        refreshSharedSlope();
    }
};
inline bool loadDescriptors(std::istream& input,Descriptors& destination,std::uint32_t partR1) {
    if(partR1<0x40 || partR1>0xffffc0)return false;
    std::string magic;unsigned version=0;
    if(!(input>>magic>>version)||magic!="VirionAmpDescriptors"||version!=1)return false;
    Descriptors candidate;candidate.partR1=partR1;
    const auto read=[&](auto& descriptors){
        for(auto& d:descriptors) {
            for(auto* p:{&d.coefficient,&d.target}) {
                std::int64_t v;if(!(input>>v)||v< -8388608||v>8388607)return false;*p=std::int32_t(v);
            }
        }
        return true;
    };
    if(!read(candidate.ordinary)||!read(candidate.internal))return false;
    destination=candidate;return true;
}
inline std::uint32_t address(std::int64_t x) noexcept {
    return std::uint32_t(x)&0xffffffu;
}
// Common P4F3CF/DC/E8/F4 initialization. Caller supplies the original bank's
// initial high word (AMP $1000, the other banks zero). Negative X49238 does
// absolutely nothing. Zero restarts the descriptor and clears its marker but
// preserves BOTH level fractions. All branches preserve the timer. Inputs are
// original signed24 words and a descriptor base satisfying Descriptors' bounds.
inline void initializeAtLevel(State& s,std::uint32_t partR1,std::int32_t trigger,
                              std::int32_t initialHigh) noexcept {
    if(trigger<0)return;
    s.envelope.stage=address(std::int64_t(partR1)-0x40);s.marker=0;
    if(trigger>0)s.envelope.level48=std::int64_t(initialHigh)*(std::int64_t{1}<<24)+
        std::int64_t(std::uint64_t(s.envelope.level48)&0xffffffu);
}
inline void initialize(State& s,std::uint32_t partR1,std::int32_t trigger) noexcept {
    initializeAtLevel(s,partR1,trigger,0x1000);
}
// P563F0..F2 (also P55E87..89). Release changes only the AMP pointer.
// The event owner supplies its original X1F84 decision; no guessed note gate.
inline void release(State& s,std::uint32_t partR1,bool ownerReleases) noexcept {
    if(ownerReleases)s.envelope.stage=address(std::int64_t(partR1)-0x3c);
}
// P4F474..487, called for each voice selected by the original live sustain
// setter's part scan. Caller supplies the identity comparison Xvoice+2C==R1.
inline void retargetSustain(State& s,const Descriptors& d,bool samePart) noexcept {
    if(samePart && (s.envelope.stage==d.partR1-0x3e ||
        (s.envelope.stage>=0xb16 && s.envelope.stage<=0xb19)))s.envelope.stage=0xb16;
}
// P29B..2E6, one ORIGINAL owner visit, not one audio sample. Y4856B is
// explicit; ordinary measured 16-frame visits use shift2. Do not loop through
// multiple descriptors when a stage finishes: the successor runs next visit.
// Preconditions match stepEnvelope for ordinary levels/targets, shift<=7.
// Descriptor values must be looked up afresh at the current pointer each visit
// so live part edits and shared B16/B18 descriptor edits take effect directly.
// Return is original A1 (published to Y7 by P56494), not necessarily level high.
inline std::int32_t visit(State& s,Descriptor d,unsigned shift) noexcept {
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    if(d.target<0) {
        if(s.marker!=0) {
            s.timer48-=unit*(std::int64_t{1}<<shift);
            if(s.timer48<0){s.marker=0;s.envelope.stage=address(s.envelope.stage+1);}
        } else if(d.target==-0x100000) {
            if(d.coefficient>=0){s.marker=-0x100000;s.timer48=std::int64_t(d.coefficient)*unit;}
        } else s.envelope.stage=address(std::int64_t(s.envelope.stage)-d.coefficient);
        return s.highWord();
    }
    // BSEQ at P2AF/P2B2 is a conditional SUBROUTINE call. P2BC cancels
    // the subsequent multiplicative MAC and adds the coefficient instead.
    if(d.coefficient<0 && (s.envelope.stage==0xb12 || s.envelope.stage==0xb14)) {
        const auto c=std::max(std::int64_t{-8388608},std::int64_t(d.coefficient)*(std::int64_t{1}<<shift));
        const auto next=s.envelope.level48+c*unit;
        if(next<=std::int64_t(d.target)*unit) {
            s.envelope.level48=std::int64_t(d.target)*unit;++s.envelope.stage;
        } else s.envelope.level48=next;
        return s.highWord();
    }
    return stepEnvelope(s.envelope,d.coefficient,d.target,shift);
}
// Executes at most one descriptor and publishes one raw word per owner visit.
// An unknown descriptor rejects the call without mutating voice state.
inline std::optional<std::int32_t> service(State& s,const Descriptors& d,unsigned shift) noexcept {
    if(shift>7)return std::nullopt;
    const auto descriptor=d.at(s.envelope.stage);
    if(!descriptor)return std::nullopt;
    return visit(s,*descriptor,shift);
}
} // namespace virion::ti2::amp_envelope
