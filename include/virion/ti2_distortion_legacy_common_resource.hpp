#pragma once
#include "ti2_distortion_legacy_common_stream.hpp"
#include <istream>

namespace virion::ti2::distortion_classic_word {
// Only Digital/Rectifier data. Primary curves and mutable Wave Shaper words
// remain unavailable; neither can be selected by LegacyCommonStream.
struct LegacyCommonTables {
    ControlResources controls{};CommonResources transfer{};Resources primary{};
    Word unity=0,reload=0,rateOffset=0;
    static constexpr unsigned byteSize=32+ControlResources::byteSize+CommonResources::byteSize+36;
    bool valid()const noexcept {
        if(!controls.valid()||!transfer.valid()||!primary.valid()||
           controls.firstOrder.rateWords!=controls.denominator.rateWords)return false;
        for(auto word:{unity,reload,rateOffset})if(!character::sampleWord(word))return false;
        if(unity<=0||reload<0)return false;
        for(auto row:primary.initialized)for(auto known:row)if(known)return false;
        for(auto known:transfer.waveKnown)if(known)return false;
        return true;
    }
    static std::optional<LegacyCommonTables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x4c434456,1,byteSize,48000,5,7,64,0x56b80}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        const auto controls=ControlResources::parse(data+32,ControlResources::byteSize);
        const auto transfer=CommonResources::parse(data+32+ControlResources::byteSize,CommonResources::byteSize);
        if(!controls||!transfer)return {};
        LegacyCommonTables result;result.controls=*controls;result.transfer=*transfer;
        unsigned at=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+size-36,36,at++,{3,24,dsp_lab::ByteOrder::little}));};
        for(auto& word:result.primary.drive)word=get();result.unity=get();result.reload=get();result.rateOffset=get();
        return result.valid()?std::optional<LegacyCommonTables>{result}:std::nullopt;
    }
};
inline std::optional<LegacyCommonTables> loadLegacyCommonTables(std::istream& input) {
    std::array<std::uint8_t,LegacyCommonTables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return LegacyCommonTables::parse(bytes.data(),bytes.size());
}
} // namespace virion::ti2::distortion_classic_word
