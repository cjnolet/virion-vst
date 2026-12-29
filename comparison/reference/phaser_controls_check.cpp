// Executes the supplied firmware's handlers; no firmware/table bytes shipped.
#include "virion/ti2_classic_phaser.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=5){std::cerr<<"usage: phaser-controls-check internal.words program.words private-mix-table.words private-section-table.words\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned address) {
        std::ifstream input(path);unsigned word=0;
        while(input>>std::hex>>word)memory.set(MemArea_P,address++,word);
        return input.eof();
    };
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||
       memory.get(MemArea_P,0x50b64)!=0x0d01b4||memory.get(MemArea_P,0x50b95)!=0x245000)return 2;
    // Independent X/Y pairs extracted from the original snapshots by DSP Lab
    // WordReader, rather than populating memory from the candidate's constants.
    std::ifstream table(argv[3]);unsigned x=0,y=0;
    for(unsigned i=0;i<3;++i) {
        if(!(table>>std::hex>>x>>y)||x>0xffffff||y>0xffffff)return 2;
        memory.set(MemArea_X,0xb4b+i,x);memory.set(MemArea_Y,0xb4b+i,y);
    }
    std::string extra;if(table>>extra)return 2;
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
    const auto run=[&](unsigned start,unsigned end,unsigned raw) {
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R1,0x10000);wr(Reg_R4,0x11000);
        dsp.writeReg(Reg_A,TReg56(uint64_t(raw)*65536*(uint64_t{1}<<24)));
        wr(Reg_Y0,raw*65536);dsp.setPC(start);unsigned steps=0;
        while(unsigned(dsp.getPC().var)!=end && steps++<80)dsp.execInterpreter();
        return unsigned(dsp.getPC().var)==end;
    };
    const auto check=[&](EMemArea area,unsigned at,int32_t expected,const char* name,unsigned raw) {
        if(memory.get(area,at)!=(unsigned(expected)&0xffffff)) {
            std::cerr<<"FAIL "<<name<<" raw="<<raw<<" actual="<<memory.get(area,at)<<" expected="<<(unsigned(expected)&0xffffff)<<'\n';return false;
        }return true;
    };
    unsigned checked=0;
    for(unsigned raw=0;raw<128;++raw) {
        const auto mix=virion::ti2::classicPhaserMixWords(raw);
        if(!run(0x50b64,0x50b74,raw)||!check(MemArea_X,0x1004d,mix[0],"dry",raw)||
           !check(MemArea_Y,0x1104d,mix[1],"wet",raw))return 1;
        if(!run(0x50b8b,0x50b94,raw)||!check(MemArea_X,0x1004e,virion::ti2::classicPhaserFeedbackWord(raw),"feedback",raw))return 1;
        if(!run(0x50b95,0x50b9b,raw)||!check(MemArea_Y,0x1104b,virion::ti2::classicPhaserSpreadWord(raw),"spread",raw))return 1;
        checked+=4;
        for(unsigned depth=0;depth<128;++depth) {
            memory.set(MemArea_Y,0x1104c,depth*65536);
            if(!run(0x50b79,0x50b8a,raw)||
               !check(MemArea_X,0x1004b,virion::ti2::classicPhaserFrequencyWord(raw),"frequency",raw)||
               !check(MemArea_X,0x1004c,virion::ti2::classicPhaserDepthWord(raw,depth),"depth",raw))return 1;
            checked+=2;
        }
    }
    std::cout<<"PASS: "<<checked<<" exact Phaser stored control words; all128 controls and128x128 frequency/depth pairs\n";
    std::array<int32_t,352> feedback{};std::array<int32_t,32> frequency{};
    std::ifstream section(argv[4]);
    for(unsigned i=0;i<feedback.size();++i) {
        if(!(section>>feedback[i]))return 2;
        memory.set(MemArea_Y,0x46b18+i,unsigned(feedback[i])&0xffffff);
    }
    for(unsigned i=0;i<frequency.size();++i) {
        if(!(section>>frequency[i]))return 2;
        memory.set(MemArea_Y,0x46c78+i,unsigned(frequency[i])&0xffffff);
    }
    if(section>>extra)return 2;
    std::mt19937 random(213218);unsigned coefficients=0;
    for(unsigned test=0;test<32768;++test) {
        const unsigned cutoff=test<128?test*62:random()%7936;
        const int32_t spread=test<128?virion::ti2::classicPhaserSpreadWord(test):int32_t(random()%0x500001);
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        // Enter at the first table lookup with the original preceding
        // coordinate conversion's integer cutoff and stored spread.
        wr(Reg_Y1,cutoff);wr(Reg_Y0,unsigned(spread));wr(Reg_X0,0x800);
        dsp.setPC(0x50a56);unsigned steps=0;
        while(dsp.getPC().var!=0x50a87&&steps++<100)dsp.execInterpreter();
        if(dsp.getPC().var!=0x50a87)return 3;
        const auto expected=virion::ti2::classicPhaserSection(feedback,frequency,cutoff,spread);
        for(unsigned i=0;i<5;++i) {
            if(!check(MemArea_X,0xb30+i,expected[i],"section",test)||
               !check(MemArea_Y,0xb30+i,expected[i],"section mirror",test)) {
                std::cerr<<"cutoff="<<cutoff<<" spread="<<spread<<" coefficient="<<i<<'\n';return 1;
            }
            ++coefficients;
        }
    }
    std::cout<<"PASS: "<<coefficients<<" exact Phaser biquad coefficient pairs, including full spread and fractional coordinates\n";
}
