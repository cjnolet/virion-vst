#pragma once
#include "ti2_voice_two_pass.hpp"
#include "ti2_voice_vector_context.hpp"
#include <array>
#include <cstdint>

namespace virion::ti2::engine_word_bus {
// Explicit original-visit input. This is not a conversion of native VoiceState
// or a claim that native MIDI allocation/service phase is the original owner.
struct Visit {
    voice_gain::Controls controls{};
    std::int32_t voiceLevel=0,rampControl=0;
    std::uint32_t graphPointer=0,voiceDirty=0;
    voice_vector::Context context{};
    unsigned originalX54139=0,sourceOffset=0;
};
enum class Status { uninitialized,needsVisit,collecting,applied,
                    unsupportedTopology,twoPassRequired,invalidInput,
                    generationChanged };
// A caller-owned Single graph ring endpoint. Its slot count is a declared
// native storage budget, not original P5340B's 55 physical slot allocator.
// Every visit must come from its actual original owner. Missing visits are
// unavailable; append never fabricates envelopes, fades, dirty or pan words.
template<std::size_t Slots> class Bus final {
public:
    using Rings=std::array<insert_bus::Ring,2>;
    Bus(const voice_gain::PanCoefficients& pan,const Rings& originalRings)
        :pan_(pan),left_(originalRings[0]),right_(originalRings[1]) {}
    struct Result {
        Status status=Status::uninitialized;
        std::uint32_t voiceDirty=0;
        voice_gain::History history{};
        voice_gain::BusVectorResult vector{};
        unsigned collected=0;
    };
    bool initialize(std::size_t id,std::uint64_t generation,
                    const voice_gain::History& originalHistory) noexcept {
        if(id>=Slots || !voice_gain::word(originalHistory.gain) ||
           !voice_gain::word(originalHistory.left) || !voice_gain::word(originalHistory.right))return false;
        auto& slot=slots_[id];if(slot.result.status==Status::collecting)return false;
        slot=Slot{};slot.generation=generation;slot.result.history=originalHistory;
        slot.result.status=Status::needsVisit;return true;
    }
    bool arm(std::size_t id,std::uint64_t generation,const Visit& visit) noexcept {
        if(id>=Slots)return false;
        auto& slot=slots_[id];
        if(slot.result.status==Status::uninitialized || slot.result.status==Status::collecting ||
           generation!=slot.generation)return false;
        const auto& c=visit.context;
        if(c.gainShift>9 || c.gainShift<2 || c.frames!=(1u<<c.gainShift) ||
           c.modulo!=c.frames-1 || c.envelopeShift!=c.gainShift-2 ||
           c.halfFrames!=c.frames/2 || c.sourceModulo<63 || c.sourceModulo>511 ||
           ((c.sourceModulo+1)&c.sourceModulo) ||
           c.additionalPasses!=(c.sourceModulo+1)/c.frames-1 ||
           visit.sourceOffset>c.sourceModulo || visit.sourceOffset%c.frames ||
           c.frames>c.sourceModulo+1-visit.sourceOffset ||
           visit.graphPointer>0xffffff || visit.voiceDirty>0xffffff ||
           !voice_gain::word(visit.voiceLevel) || !voice_gain::word(visit.rampControl))return false;
        if(voice_gain::requiresTwoPassSource(visit.graphPointer))return false;
        const auto offset=voice_vector::ringOffset(visit.originalX54139,{visit.sourceOffset});
        auto checked=slot.result.history;
        if(!offset || !voice_gain::advance(visit.controls,pan_,checked))return false;
        slot.visit=visit;slot.ringOffset=*offset;slot.result.collected=0;
        slot.result.voiceDirty=visit.voiceDirty;slot.result.status=Status::collecting;return true;
    }
    // Called by Engine at the literal Filter::processWord endpoint, before
    // /2^20, floating lane pan, audible AMP, velocity, punch or voice sum.
    // Present admission is a first-filter endpoint intervention selected by
    // the native serial endpoint, NOT proof of the original final X:C00
    // source after its coupled X/Y filter callbacks. That upstream producer
    // must replace this boundary before full original-voice admission.
    void append(std::size_t id,std::uint64_t generation,std::int32_t sourceWord,
                bool firstFilterSerialEndpoint) noexcept {
        if(id>=Slots)return;
        auto& slot=slots_[id];
        if(slot.result.status==Status::applied){slot.result.status=Status::needsVisit;return;}
        if(slot.result.status!=Status::collecting)return;
        if(generation!=slot.generation){slot.result.status=Status::generationChanged;return;}
        if(!firstFilterSerialEndpoint){slot.result.status=Status::unsupportedTopology;return;}
        if(!voice_gain::word(sourceWord)){slot.result.status=Status::invalidInput;return;}
        slot.source[slot.result.collected++]=sourceWord;
        if(slot.result.collected!=slot.visit.context.frames)return;
        slot.result.vector=voice_gain::processAndAccumulate(slot.visit.controls,pan_,slot.result.history,
            slot.source.data(),slot.visit.context.frames,slot.visit.voiceLevel,slot.visit.rampControl,
            slot.visit.graphPointer,slot.result.voiceDirty,left_,right_,slot.ringOffset,
            slot.visit.context.gainShift);
        switch(slot.result.vector.status) {
        case voice_gain::VectorStatus::applied:slot.result.status=Status::applied;break;
        case voice_gain::VectorStatus::twoPassRequired:slot.result.status=Status::twoPassRequired;break;
        default:slot.result.status=Status::invalidInput;break;
        }
    }
    Result result(std::size_t id)const noexcept {
        return id<Slots?slots_[id].result:Result{};
    }
    template<std::size_t N>
    bool copySource(std::size_t id,std::array<std::int32_t,N>& output)const noexcept {
        if(id>=Slots || slots_[id].result.status!=Status::applied ||
           N>512 || N<slots_[id].result.collected)return false;
        std::copy_n(slots_[id].source.begin(),N,output.begin());return true;
    }
    // A native panic invalidates the binding. It is not evidence that an
    // original graph ring or owner history was zeroed at the same event.
    void invalidateBindings() noexcept {slots_={};}
    // Literal global 64-word stereo copy/clear. No normalized float bridge,
    // fitted gain, automatic cursor, FX substitution or owner retirement.
    bool take(unsigned ringOffset,std::array<insert_bus::InsertVector,2>& output) noexcept {
        if(ringOffset>=insert_bus::ringFrames || ringOffset%64)return false;
        for(const auto& slot:slots_)if(slot.result.status==Status::collecting)return false;
        auto l=left_,r=right_;auto result=output;
        if(insert_bus::takeInsertVector(l,ringOffset,result[0])!=insert_bus::Status::applied ||
           insert_bus::takeInsertVector(r,ringOffset,result[1])!=insert_bus::Status::applied)return false;
        left_=l;right_=r;output=result;return true;
    }
private:
    struct Slot {
        Result result{};Visit visit{};
        std::uint64_t generation=0;
        unsigned ringOffset=0;
        std::array<std::int32_t,512> source{};
    };
    voice_gain::PanCoefficients pan_{};
    std::array<Slot,Slots> slots_{};
    insert_bus::Ring left_{},right_{};
};
} // namespace virion::ti2::engine_word_bus
