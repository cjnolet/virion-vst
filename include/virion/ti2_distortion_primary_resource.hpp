#pragma once
#include "ti2_distortion_primary_stream.hpp"
#include <istream>

namespace virion::ti2::distortion_classic_word {
// Soft/Medium's complete immutable neighborhoods. This does not make the
// unavailable Light/Hard neighbors or mutable Wave Shaper memory available.
struct PrimaryTables {
    ControlResources controls{};Resources transfer{};Word unity=0,reload=0;
    static constexpr unsigned byteSize=32+ControlResources::byteSize+Resources::byteSize+6;
    bool valid()const noexcept {
        if(!controls.valid()||!transfer.valid()||
           controls.firstOrder.rateWords!=controls.denominator.rateWords)return false;
        if(!character::sampleWord(unity)||unity<=0||!character::sampleWord(reload)||reload<0)return false;
        for(unsigned row:{1u,2u})for(auto known:transfer.initialized[row])if(known!=1)return false;
        return true;
    }
    static std::optional<PrimaryTables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x50534456,1,byteSize,48000,2,3,64,0x56b80}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        const auto controls=ControlResources::parse(data+32,ControlResources::byteSize);
        const auto transfer=Resources::parse(data+32+ControlResources::byteSize,Resources::byteSize);
        if(!controls||!transfer)return {};
        PrimaryTables result;result.controls=*controls;result.transfer=*transfer;
        result.unity=Word(dsp_lab::read_signed_word(data+size-6,6,0,{3,24,dsp_lab::ByteOrder::little}));
        result.reload=Word(dsp_lab::read_signed_word(data+size-6,6,1,{3,24,dsp_lab::ByteOrder::little}));
        return result.valid()?std::optional<PrimaryTables>{result}:std::nullopt;
    }
};
inline std::optional<PrimaryTables> loadPrimaryTables(std::istream& input) {
    std::array<std::uint8_t,PrimaryTables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return PrimaryTables::parse(bytes.data(),bytes.size());
}
} // namespace virion::ti2::distortion_classic_word
