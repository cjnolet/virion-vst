#pragma once
#include "ti2_distortion_primary_stream.hpp"
#include <istream>

namespace virion::ti2::distortion_classic_word {
// v1 supplies complete Soft/Medium neighborhoods. v2 additionally supplies
// the native startup-owned Light neighborhood. Hard outer words remain absent.
struct PrimaryTables {
    ControlResources controls{};Resources transfer{};Word unity=0,reload=0;unsigned firstSelector=2;
    static constexpr unsigned byteSize=32+ControlResources::byteSize+Resources::byteSize+6;
    bool supports(unsigned selector)const noexcept{return selector>=firstSelector&&selector<=3;}
    bool valid()const noexcept {
        if((firstSelector!=1&&firstSelector!=2)||!controls.valid()||!transfer.valid()||
           controls.firstOrder.rateWords!=controls.denominator.rateWords)return false;
        if(!character::sampleWord(unity)||unity<=0||!character::sampleWord(reload)||reload<0)return false;
        for(unsigned row=firstSelector-1;row<3;++row)for(auto known:transfer.initialized[row])if(known!=1)return false;
        return true;
    }
    static std::optional<PrimaryTables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x50534456,1,byteSize,48000,2,3,64,0x56b80}};
        const auto get=[&](unsigned i){return unsigned(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little}));};
        const auto version=get(1),first=get(4);
        if(!((version==1&&first==2)||(version==2&&first==1)))return {};
        for(unsigned i=0;i<header.size();++i)if(i!=1&&i!=4&&get(i)!=header[i])return {};
        const auto controls=ControlResources::parse(data+32,ControlResources::byteSize);
        const auto transfer=Resources::parse(data+32+ControlResources::byteSize,Resources::byteSize);
        if(!controls||!transfer)return {};
        PrimaryTables result;result.firstSelector=first;result.controls=*controls;result.transfer=*transfer;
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
