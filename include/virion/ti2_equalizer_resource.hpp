#pragma once
#include "ti2_equalizer_stream.hpp"
#include <istream>

namespace virion::ti2::equalizer {
// Private original static curves plus the actual 48k generator rate word.
// The header authenticates the layout, not the data's provenance. The private
// extraction recipe and resource hashes identify the supported firmware input.
struct Tables {
    Resources original;
    Word rateOffset=0;
    static constexpr unsigned magic=0x51455656,version=1,rate=48000;
    static constexpr std::size_t byteSize=32+Resources::byteSize;
    bool valid()const noexcept{return original.valid()&&classic_eq_phaser::word(rateOffset);}
    static std::optional<Tables> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
        if(!bytes||size!=byteSize)return {};
        constexpr dsp_lab::WordFormat u32{4,32,dsp_lab::ByteOrder::little};
        const auto get=[&](unsigned index){return dsp_lab::read_unsigned_word(bytes,32,index,u32);};
        if(get(0)!=magic||get(1)!=version||get(2)!=rate||get(3)!=Resources::byteSize||
           get(4)>0xffffffu||get(5)!=0x50773||get(6)||get(7))return {};
        const auto resource=Resources::parse(bytes+32,size-32);if(!resource)return {};
        return Tables{*resource,Word(dsp_lab::sign_extend(get(4),24))};
    }
};
inline std::optional<Tables> loadTables(std::istream& input) {
    std::array<std::uint8_t,Tables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size()) ||
       input.peek()!=std::char_traits<char>::eof() || input.bad())return {};
    return Tables::parse(bytes.data(),bytes.size());
}
} // namespace virion::ti2::equalizer
