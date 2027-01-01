#pragma once
#include "ti2_distortion_legacy_rate_stream.hpp"
#include <istream>

namespace virion::ti2::distortion_rate_word {
struct LegacyTables {
    Resources transfer{};Word unity=0,rateScale=0,rateOffset=0;
    static constexpr unsigned byteSize=32+Resources::byteSize+9;
    bool valid()const noexcept {
        return transfer.valid()&&character::sampleWord(unity)&&unity>0&&
            character::sampleWord(rateScale)&&rateScale>0&&character::sampleWord(rateOffset);
    }
    static std::optional<LegacyTables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x4c524456,1,byteSize,48000,8,11,64,0x56bd5}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        const auto transfer=Resources::parse(data+32,Resources::byteSize);if(!transfer)return {};
        LegacyTables result;result.transfer=*transfer;
        result.unity=Word(dsp_lab::read_signed_word(data+size-9,9,0,{3,24,dsp_lab::ByteOrder::little}));
        result.rateScale=Word(dsp_lab::read_signed_word(data+size-9,9,1,{3,24,dsp_lab::ByteOrder::little}));
        result.rateOffset=Word(dsp_lab::read_signed_word(data+size-9,9,2,{3,24,dsp_lab::ByteOrder::little}));
        return result.valid()?std::optional<LegacyTables>{result}:std::nullopt;
    }
};
inline std::optional<LegacyTables> loadLegacyTables(std::istream& input) {
    std::array<std::uint8_t,LegacyTables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return LegacyTables::parse(bytes.data(),bytes.size());
}
} // namespace virion::ti2::distortion_rate_word
