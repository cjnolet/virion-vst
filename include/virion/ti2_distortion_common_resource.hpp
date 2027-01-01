#pragma once
#include "ti2_distortion_common_stream.hpp"
#include <istream>

namespace virion::ti2::distortion_classic_word {
// Private static tables and the standard modern MAIN5654E globals. The
// extractor authenticates MAIN's actual56533 copy node and source56521.
// This resource describes the 48-kHz native adapter, not arbitrary live DSPs.
struct CommonTables {
    ControlResources controls{};
    CommonResources transfer{};
    Word unity=0,offset=0,coordinate=0,reload=0;
    static constexpr unsigned byteSize=32+ControlResources::byteSize+CommonResources::byteSize+12;
    bool valid()const noexcept {
        if(!controls.valid()||!transfer.valid())return false;
        for(auto w:{unity,offset,coordinate,reload})if(!character::sampleWord(w))return false;
        if(unity<=0||reload<0||controls.firstOrder.rateWords!=controls.denominator.rateWords)return false;
        for(auto known:transfer.foldingKnown)if(known!=1)return false;
        constexpr std::array<std::array<Word,3>,6> records{{
            {{0x5c0d8,1,0x60000}},{{0x5c014,192,0xd7356}},{{0x5c0d8,3,0x98adc}},
            {{0x5c014,128,0x9e87a}},{{0x5c0d8,2,0x60000}},{{0x5c0d8,1,0}}
        }};
        return transfer.record==records;
    }
    static std::optional<CommonTables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,8> header{{0x53434456,1,byteSize,48000,12,17,64,0x5654e}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        const auto ct=ControlResources::parse(data+32,ControlResources::byteSize);
        const auto tr=CommonResources::parse(data+32+ControlResources::byteSize,CommonResources::byteSize);
        if(!ct||!tr)return {};
        CommonTables r;r.controls=*ct;r.transfer=*tr;
        unsigned at=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(data+size-12,12,at++,{3,24,dsp_lab::ByteOrder::little}));};
        r.unity=get();r.offset=get();r.coordinate=get();r.reload=get();
        return r.valid()?std::optional<CommonTables>{r}:std::nullopt;
    }
};
inline std::optional<CommonTables> loadCommonTables(std::istream& input) {
    std::array<std::uint8_t,CommonTables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return CommonTables::parse(bytes.data(),bytes.size());
}
} // namespace virion::ti2::distortion_classic_word
