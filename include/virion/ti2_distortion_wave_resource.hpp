#pragma once
#include "ti2_distortion_legacy_common_stream.hpp"
#include "ti2_distortion_primary_resource.hpp"
#include "ti2_filter.hpp"

namespace virion::ti2::distortion_classic_word {
// One setup epoch of the existing decoded FilterTables sine atlas and gain
// owner, together with the authenticated primary graph coefficient controls.
// No broad wave-memory mask, inferred sine curve or current OS state is added.
struct WaveShaperTables {
    ControlResources controls{};CommonResources transfer{};Resources primary{};
    Word unity=0,reload=0;
    bool valid()const noexcept {
        if(!controls.valid()||!transfer.valid()||!primary.valid()||
           controls.firstOrder.rateWords!=controls.denominator.rateWords||
           !character::sampleWord(unity)||unity<=0||!character::sampleWord(reload)||reload<0)return false;
        for(auto row:primary.initialized)for(auto known:row)if(known)return false;
        for(unsigned i=0;i<transfer.waveKnown.size();++i)
            if(transfer.waveKnown[i]!=(i>=64&&i<=192?1:0))return false;
        return true;
    }
    static std::optional<WaveShaperTables> bind(const PrimaryTables& primary,const FilterTables& atlas)noexcept {
        if(!primary.valid()||!atlas.hasParallelShaper)return {};
        WaveShaperTables result;result.controls=primary.controls;result.primary.drive=atlas.hardInputGain;
        result.unity=primary.unity;result.reload=primary.reload;
        result.transfer.gain[1]=atlas.shaperOutputGain;
        for(unsigned i=0;i<129;++i){result.transfer.wave[64+i]=atlas.shaperCurve[i];result.transfer.waveKnown[64+i]=1;}
        return result.valid()?std::optional<WaveShaperTables>{result}:std::nullopt;
    }
};
} // namespace virion::ti2::distortion_classic_word
