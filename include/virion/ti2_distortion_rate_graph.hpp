#pragma once
#include "ti2_distortion_rate_word.hpp"

namespace virion::ti2::distortion_rate_word {
// Actual56BD5 boundary: mix X566A1, unity X1F04; drive X566A0,
// smoothing X566A4, tableOffset Y16, rate Y43, cutoffHigh X1E72,
// bitLimit X1FA8, bitUnity Y17 and cooldown reload X1FA7. Legacy raw
// controls come from the separately selected actual PART X34/Y34.
struct GraphVisit {
    Word mix=0,unity=0;
    unsigned legacySelector=0;
    c::RawControls legacy{};
    Word legacyRateScale=0,legacyRateOffset=0;
    std::optional<c::CommonLegacyState> actualLegacyHistory;
    Word drive=0,smoothing=0,tableOffset=0,rate=0,cutoffHigh=0,bitLimit=0,bitUnity=0,reload=0;
    std::optional<ModernControls> produced;
};
class Graph final {
public:
    bool construct(unsigned s)noexcept {if(!selector(s))return false;*this=Graph{};selector_=s;return true;}
    bool processOriginal(const Resources& resources,const c::ControlResources& controls,const c::Resources& primary,
            const c::CommonResources* common,GraphVisit visit,std::array<std::array<Word,64>,2>& words)noexcept {
        if(selector_>=18){visit.produced=modernControls(resources,controls,selector_,visit.drive,visit.smoothing,visit.tableOffset,visit.rate,visit.cutoffHigh,visit.bitUnity);if(!visit.produced)return false;}
        return process(resources,controls,primary,common,visit,words);
    }
    bool process(const Resources& resources,const c::ControlResources& controls,const c::Resources& primary,
            const c::CommonResources* common,const GraphVisit& visit,std::array<std::array<Word,64>,2>& words)noexcept {
        if(!selector_||!resources.valid()||!character::sampleWord(visit.mix)||!character::sampleWord(visit.unity)||!character::sampleWord(visit.reload))return false;
        for(auto w:{visit.drive,visit.smoothing,visit.tableOffset,visit.rate,visit.cutoffHigh,visit.bitLimit,visit.bitUnity,visit.legacyRateScale,visit.legacyRateOffset})if(!character::sampleWord(w))return false;
        if(visit.actualLegacyHistory)for(auto row:visit.actualLegacyHistory->history)for(auto w:row)if(!character::sampleWord(w))return false;
        for(auto row:words)for(auto w:row)if(!character::sampleWord(w))return false;
        auto next=*this;auto audio=words;std::array<std::array<Word,64>,2> dry{};
        const bool mixed=visit.mix<0x7ffff0;
        Word wet=0;
        if(mixed){const auto gain=transfer(2*std::int64_t(visit.unity)*(8388608-std::int64_t(visit.mix)));wet=transfer(2*std::int64_t(visit.unity)*visit.mix);
            for(unsigned ch=0;ch<2;++ch){character::GainVector vector;if(!vector.begin(gain,next.dry_[ch],64,6,false))return false;for(unsigned i=0;i<64;++i){const auto out=vector.step(audio[ch][i]);if(!out)return false;dry[ch][i]=*out;}}}
        next.legacyHistory_=visit.actualLegacyHistory;
        if(selector_<18){
            if(visit.legacySelector>11)return false;
            if(visit.legacySelector){
                const bool stateful=visit.legacySelector==7||visit.legacySelector>=9;
                if(stateful&&!visit.actualLegacyHistory)return false;
                c::CommonLegacyState actual=visit.actualLegacyHistory.value_or(c::CommonLegacyState{});
                if(visit.legacySelector<=4){if(!c::processLegacy(primary,visit.legacySelector,visit.legacy,audio))return false;}
                else if(visit.legacySelector<=7){if(!common||!c::processCommonLegacy(primary,*common,visit.legacySelector,visit.legacy,visit.legacyRateOffset,actual,audio))return false;}
                else if(!processLegacy(resources,visit.legacySelector,visit.legacy,visit.legacyRateScale,visit.legacyRateOffset,actual.history,audio))return false;
                if(visit.actualLegacyHistory)next.legacyHistory_=actual;
            }
        }else {
            const auto countdown=visit.drive?visit.reload:std::max<Word>(0,next.countdown_-64);next.countdown_=countdown;
            if(std::int64_t(visit.drive)+countdown!=0){
                if(!visit.produced)return false;
                for(unsigned ch=0;ch<2;++ch){if(selector_==18){if(!processRate(*visit.produced,next.rate_[ch],audio[ch],audio[ch]))return false;}
                    else for(auto& input:audio[ch]){const auto out=processBit(controls,*visit.produced,visit.bitLimit,visit.bitUnity,input);if(!out)return false;input=*out;}}
            }
        }
        if(mixed)for(unsigned ch=0;ch<2;++ch){character::GainVector vector;if(!vector.begin(wet,next.wet_[ch],64,6,true))return false;for(unsigned i=0;i<64;++i){const auto out=vector.stepAdd(audio[ch][i],dry[ch][i]);if(!out)return false;audio[ch][i]=*out;}}
        *this=next;words=audio;return true;
    }
    unsigned selected()const noexcept{return selector_;}
    const auto& legacyHistory()const noexcept{return legacyHistory_;}
    const auto& dryHistory()const noexcept{return dry_;}const auto& wetHistory()const noexcept{return wet_;}
    const auto& rateHistory()const noexcept{return rate_;}Word countdown()const noexcept{return countdown_;}
private:
    unsigned selector_=0;Word countdown_=0;
    std::array<character::GainHistory,2> dry_{},wet_{};
    std::array<RateState,2> rate_{};
    std::optional<c::CommonLegacyState> legacyHistory_;
};
} // namespace virion::ti2::distortion_rate_word
