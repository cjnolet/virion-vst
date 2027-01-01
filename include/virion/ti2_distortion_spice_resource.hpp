#pragma once
#include "ti2_distortion_spice_stream.hpp"
#include <istream>

namespace virion::ti2::distortion_spice_word {
struct Tables {
    c::ControlResources controls{};
    Resources transfer{};
    Word unity=0,offset=0,coordinate=0,lookupOffset=0,reload=0;
    static constexpr unsigned byteSize=32+c::ControlResources::byteSize+Resources::byteSize+15;
    bool valid()const noexcept {
        if(!controls.valid()||!transfer.valid()||controls.firstOrder.rateWords!=controls.denominator.rateWords)return false;
        for(auto word:{unity,offset,coordinate,lookupOffset,reload})if(!character::sampleWord(word))return false;
        if(unity<=0||coordinate<=0||lookupOffset!=1||reload<0)return false;
        for(auto known:transfer.known)if(known!=1)return false;
        return transfer.wideRecord==std::array<Word,3>{{0x5c0d8,1,0x60000}}&&
            transfer.at(0x55860)==0x5581f&&transfer.at(0x55861)==64&&transfer.at(0x55862)==0x120000;
    }
    static std::optional<Tables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x53534456,1,byteSize,48000,20,25,64,0x5654e}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        const auto controls=c::ControlResources::parse(data+32,c::ControlResources::byteSize);
        const auto transfer=Resources::parse(data+32+c::ControlResources::byteSize,Resources::byteSize);
        if(!controls||!transfer)return {};
        Tables result;result.controls=*controls;result.transfer=*transfer;
        unsigned at=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+size-15,15,at++,{3,24,dsp_lab::ByteOrder::little}));};
        result.unity=get();result.offset=get();result.coordinate=get();result.lookupOffset=get();result.reload=get();
        return result.valid()?std::optional<Tables>{result}:std::nullopt;
    }
};
inline std::optional<Tables> loadTables(std::istream& input) {
    std::array<std::uint8_t,Tables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return Tables::parse(bytes.data(),bytes.size());
}
} // namespace virion::ti2::distortion_spice_word
