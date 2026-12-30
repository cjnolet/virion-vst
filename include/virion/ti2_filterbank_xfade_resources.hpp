#pragma once
#include "ti2_filterbank_xfade_controls.hpp"

namespace virion::ti2_filterbank {
// Setup-only private original lookup resource. Exactly32 header bytes and117
// signed24 LE words. No sampled coefficient/control bank or embedded tables.
inline constexpr std::size_t xfadeControlResourceBytes=32+117*3;
inline std::optional<XFadeControlTables> parseXFadeControlTables(
    const std::uint8_t* data,std::size_t size)noexcept {
    if(!data||size!=xfadeControlResourceBytes)return std::nullopt;
    constexpr dsp_lab::WordFormat u32{4,32,dsp_lab::ByteOrder::little};
    constexpr dsp_lab::WordFormat s24{3,24,dsp_lab::ByteOrder::little};
    constexpr std::array<unsigned,8> header{{0x54434656,1,117,65,34,3,3,0}};
    for(unsigned i=0;i<header.size();++i)if(dsp_lab::read_unsigned_word(data,32,i,u32)!=header[i])return std::nullopt;
    std::size_t index=0;
    const auto word=[&](){return std::int32_t(dsp_lab::read_signed_word(data+32,size-32,index++,s24));};
    XFadeControlTables result;
    result.frequencyBias=word();result.shapeGain=word();result.denominatorShape=word();result.slopeScale=word();
    for(auto& x:result.slopeGain)x=word();result.weightScale=word();
    for(auto& x:result.attenuation)x=word();for(auto& x:result.morph)x=word();
    for(auto& row:result.onePoleShape)for(auto& x:row)x=word();
    return result.valid()?std::optional<XFadeControlTables>{result}:std::nullopt;
}
inline std::optional<XFadeControlTables> loadXFadeControlTables(std::istream& input) {
    std::array<std::uint8_t,xfadeControlResourceBytes> data{};
    if(!input.read(reinterpret_cast<char*>(data.data()),data.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return std::nullopt;
    return parseXFadeControlTables(data.data(),data.size());
}
} // namespace virion::ti2_filterbank
