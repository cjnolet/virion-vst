#pragma once
#include "virion/ti2_phaser_tables.hpp"
#include "virion/ti2_classic_phaser.hpp"
#include <vector>
namespace virion::test {
inline std::optional<ti2_phaser_words::Tables> phaserFixture() {
    // Synthetic stable coefficient axes, not extracted firmware data.
    std::vector<uint8_t> data(ti2_phaser_words::Tables::byteSize);
    const auto store=[&](unsigned at,uint32_t word,unsigned bytes) {
        for(unsigned i=0;i<bytes;++i)data[at+i]=uint8_t(word>>(8*i));
    };
    for(unsigned i=0;i<8;++i)store(i*4,ti2_phaser_words::Tables::header[i],4);
    const auto word=[&](unsigned at,int32_t value){store(32+at*3,uint32_t(value),3);};
    for(unsigned i=0;i<224;++i)word(i,0x100000+int32_t(i)*2048);
    for(unsigned i=0;i<32;++i)word(224+i,-0x200000+int32_t(i)*0x18000);
    for(unsigned i=0;i<128;++i) {
        word(257+i,1000+int32_t(i)*1000);
        const auto mix=virion::ti2::classicPhaserMixWords(i);
        word(385+i,mix[0]);word(513+i,mix[1]);
    }
    word(641,0x300000);word(642,-0x200000);word(643,0x100000);
    for(unsigned i=0;i<10;++i)word(644+i,128+int32_t(i)*16);
    const auto result=ti2_phaser_words::Tables::parse(data.data(),data.size());
    return result;
}
} // namespace virion::test
