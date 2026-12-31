#pragma once
#include "ti2_distortion_rate_stream.hpp"
#include <istream>

namespace virion::ti2::distortion_rate_word {
// Private static tables and authenticated standard MAIN globals for the48kHz
// modern reducer adapter. No retained legacy PART or mutable waveform is used.
struct ModernTables {
    c::ControlResources controls{};
    Resources transfer{};
    Word unity=0,limit=0,bitUnity=0,reload=0,tableOffset=0,cutoffHigh=0;
    static constexpr unsigned byteSize=32+c::ControlResources::byteSize+Resources::byteSize+18;
    bool valid()const noexcept {
        if(!controls.valid()||!transfer.valid()||controls.firstOrder.rateWords!=controls.denominator.rateWords)return false;
        for(auto word:{unity,limit,bitUnity,reload,tableOffset,cutoffHigh})
            if(!character::sampleWord(word))return false;
        return unity>0&&bitUnity>0&&reload>=0&&tableOffset==1;
    }
    static std::optional<ModernTables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x52444456,1,byteSize,48000,18,19,64,0x5654e}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        const auto controls=c::ControlResources::parse(data+32,c::ControlResources::byteSize);
        const auto transfer=Resources::parse(data+32+c::ControlResources::byteSize,Resources::byteSize);
        if(!controls||!transfer)return {};
        ModernTables result;result.controls=*controls;result.transfer=*transfer;
        unsigned at=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+size-18,18,at++,{3,24,dsp_lab::ByteOrder::little}));};
        result.unity=get();result.limit=get();result.bitUnity=get();result.reload=get();
        result.tableOffset=get();result.cutoffHigh=get();
        return result.valid()?std::optional<ModernTables>{result}:std::nullopt;
    }
};
inline std::optional<ModernTables> loadModernTables(std::istream& input) {
    std::array<std::uint8_t,ModernTables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return ModernTables::parse(bytes.data(),bytes.size());
}
} // namespace virion::ti2::distortion_rate_word
