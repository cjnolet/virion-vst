#pragma once
#include "ti2_channel_volume.hpp"
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2 {
// P:$CB9-$CBE, before notifying matrix slots. This is a signed24 transfer
// of a nonnegative accumulator: MIDI127 saturates, while126 stays126/128.
// The incoming receiver coordinate has NOT been expanded yet.
inline std::optional<std::int32_t> matrixControllerSourceWord(std::int32_t rawQ16) noexcept {
    if(rawQ16<0 || rawQ16>0x7f0000)return std::nullopt;
    const auto expanded=rawQ16<0x7e0000?rawQ16:2*rawQ16-0x7e0000;
    return std::min(expanded,0x7fffff);
}
inline constexpr std::array<unsigned,16> performanceMatrixControllers{{
    1,2,3,4,6,8,9,11,12,13,14,15,16,64,65,66}};

// Value storage only. Construction requires the owner's initial snapshot;
// this API deliberately does not claim a firmware prepare/panic/reset law.
// Program-dump descriptor writes must not be routed through receiveMidi().
class PerformanceMatrixWords {
public:
    explicit PerformanceMatrixWords(std::array<std::int32_t,16> initial) noexcept:words_(initial) {}
    bool receiveMidi(unsigned controller,unsigned value) noexcept {
        if(value>127)return false;
        for(unsigned i=0;i<performanceMatrixControllers.size();++i) {
            if(performanceMatrixControllers[i]!=controller)continue;
            words_[i]=*matrixControllerSourceWord(std::int32_t(value*65536));
            return true;
        }
        return false;
    }
    std::optional<std::int32_t> source(unsigned sourceId)const noexcept {
        if(sourceId<3 || sourceId>18)return std::nullopt;
        const auto word=words_[sourceId-3];
        if(word<0 || word>0x7fffff)return std::nullopt;
        return word;
    }
private:
    std::array<std::int32_t,16> words_;
};

struct PerformanceMatrixSlotWord {
    unsigned sourceId;
    std::int32_t word;
    // Unexpanded receiver coordinate retained only for native authoring.
    std::int32_t rawQ16=0;
};
// Original matrix slots cache their source words separately. P:$51BC8 clears
// Y:$5 during source selection; P:$51B15/$27/$39/$67/$79/$8B then stores it.
// Rebinding therefore does not seed a slot from the most recent global CC.
// Only the controller-source subset (3..18) is represented by this boundary.
class PerformanceMatrixSlots {
public:
    explicit PerformanceMatrixSlots(std::array<PerformanceMatrixSlotWord,6> initial) noexcept:slots_(initial) {}
    // Selecting another source family also removes the old controller
    // subscription. Its actual signal still belongs to that source's consumer.
    bool bindSource(unsigned slot,unsigned sourceId) noexcept {
        if(slot>=slots_.size())return false;
        slots_[slot]={sourceId,0};return true;
    }
    bool bindControllerSource(unsigned slot,unsigned sourceId) noexcept {
        if(slot>=slots_.size() || sourceId<3 || sourceId>18)return false;
        return bindSource(slot,sourceId);
    }
    bool receiveMidi(unsigned controller,unsigned value) noexcept {
        if(value>127)return false;
        return receiveRawQ16(controller,std::int32_t(value*65536));
    }
    bool receiveRawQ16(unsigned controller,std::int32_t rawQ16) noexcept {
        const auto expanded=matrixControllerSourceWord(rawQ16);
        if(!expanded)return false;
        bool recognized=false;
        for(unsigned i=0;i<performanceMatrixControllers.size();++i) {
            if(performanceMatrixControllers[i]!=controller)continue;
            recognized=true;
            const auto word=*expanded;
            for(auto& slot:slots_)if(slot.sourceId==i+3){slot.word=word;slot.rawQ16=rawQ16;}
        }
        return recognized;
    }
    std::optional<PerformanceMatrixSlotWord> slot(unsigned index)const noexcept {
        if(index>=slots_.size())return std::nullopt;
        const auto result=slots_[index];
        if(result.sourceId<3 || result.sourceId>18 || result.word<0 || result.word>0x7fffff)return std::nullopt;
        return result;
    }
private:
    std::array<PerformanceMatrixSlotWord,6> slots_;
};

struct PerformanceReceiverContext {
    bool bulkContext; // Y:$481A6 !=0. A specific bulk-load caller sets this.
    bool partVolumeEnabled; // Y:(partY+$2A) !=0
    bool volumeReceiveEnabled; // X:$48101 !=0
};
struct PerformanceReceiveResult {
    bool valid=false,markPart=false,write=false,recomputePartVolume=false;
    std::int32_t word=0;
};

// P:$5049A-$504B2. CC7 aborts via P:$21E in bulk context; CC11 instead
// substitutes127, then follows both volume admission gates. The part marker
// is written before the gates, and the incoming word is never expanded here.
inline PerformanceReceiveResult performanceVolumeReceive(unsigned controller,std::int32_t rawQ16,
                                                         PerformanceReceiverContext context) noexcept {
    if((controller!=7 && controller!=11) || rawQ16<0 || rawQ16>0x7f0000)return {};
    if(controller==7 && context.bulkContext)return {true,false,false,false,rawQ16};
    const auto word=controller==11 && context.bulkContext?0x7f0000:rawQ16;
    const bool write=context.partVolumeEnabled && context.volumeReceiveEnabled;
    return {true,true,write,write,word};
}

// P:$519B5-$519B9, used by the CC8 descriptor and other simple controller
// receivers. This models the callback only, not the upstream descriptor or
// matrix notification. A program write alone is not a MIDI performance event.
inline PerformanceReceiveResult performanceSimpleReceive(std::int32_t rawQ16,bool bulkContext) noexcept {
    if(rawQ16<0 || rawQ16>0x7f0000)return {};
    return {true,!bulkContext,!bulkContext,false,rawQ16};
}

// Explicit binding of recovered performance words to P:$504B8 composition.
// patchVolume and field2a remain caller-owned; no duplicate gain is applied.
inline PartVolumeControls performancePartVolume(std::int32_t channelVolumeQ16,
                                               std::int32_t expressionQ16,
                                               std::int32_t patchVolumeQ16,
                                               std::int32_t field2aQ16,bool modeBit22) noexcept {
    return {channelVolumeQ16,patchVolumeQ16,field2aQ16,expressionQ16,modeBit22};
}
}
