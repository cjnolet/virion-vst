#pragma once
#include "ti2_biquad_denominator.hpp"
#include <dsp_lab/words.hpp>
#include <istream>

namespace virion::ti2_filterbank {
inline constexpr std::size_t biquadDenominatorResourceBytes=32+(26*129+129+2)*3;
// Setup-only bounded parser. Original firmware SHA and complete payload SHA
// are authenticated by the extractor/provenance receipt, outside the audio path.
inline std::optional<BiquadDenominatorTables> parseBiquadDenominatorTables(
    const std::uint8_t* data,std::size_t size) noexcept {
    if(!data||size!=biquadDenominatorResourceBytes)return std::nullopt;
    constexpr dsp_lab::WordFormat u32{4,32,dsp_lab::ByteOrder::little};
    constexpr dsp_lab::WordFormat s24{3,24,dsp_lab::ByteOrder::little};
    constexpr std::array<unsigned,8> header{{0x44425654,1,26,129,129,2,0,0}};
    for(unsigned i=0;i<header.size();++i)
        if(dsp_lab::read_unsigned_word(data,32,i,u32)!=header[i])return std::nullopt;
    BiquadDenominatorTables result;std::size_t index=0;
    const auto word=[&](){return std::int32_t(dsp_lab::read_signed_word(data+32,size-32,index++,s24));};
    for(auto& x:result.resonance)x=word();
    for(auto& x:result.frequency)x=word();
    for(auto& x:result.rateWords)x=word();
    return result;
}
inline std::optional<BiquadDenominatorTables> loadBiquadDenominatorTables(std::istream& input) {
    std::array<std::uint8_t,biquadDenominatorResourceBytes> data{};
    if(!input.read(reinterpret_cast<char*>(data.data()),data.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return std::nullopt;
    return parseBiquadDenominatorTables(data.data(),data.size());
}
} // namespace virion::ti2_filterbank
