// Executes user-provided original TI2 instructions; no firmware in native DSP.
#include "virion/ti2_channel_volume.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <fstream>
#include <iostream>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=4){std::cerr<<"usage: channel-volume-check internal.words program.words private-envelope.tables\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at) {
        std::ifstream stream(path);unsigned word=0;
        while(stream>>std::hex>>word){if(word>0xffffff)return false;memory.set(MemArea_P,at++,word);}
        return stream.eof();
    };
    std::ifstream input(argv[3]);virion::ti2::EnvelopeTables tables;
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||!virion::ti2::loadEnvelopeTables(input,tables)||
       memory.get(MemArea_P,0x233)!=0x0d01b9)return 2;
    for(unsigned i=0;i<33;++i)memory.set(MemArea_Y,0x46d05+i,unsigned(tables.sustain[i]));
    const auto wr=[&](EReg r,unsigned word){dsp.writeReg(r,TReg24(word));};
    const auto reset=[&] {
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_R1,0x10000);wr(Reg_R4,0x11000);
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
    };
    const auto run=[&](unsigned begin,unsigned end) {
        dsp.setPC(begin);unsigned steps=0;
        while(unsigned(dsp.getPC().var)!=end && steps++<512)dsp.execInterpreter();
        return unsigned(dsp.getPC().var)==end;
    };
    unsigned checked=0;
    for(unsigned test=0;test<65536+128;++test) {
        const auto raw=test<128?std::int32_t(test*65536):
            std::int32_t((std::uint64_t(test-128)*2654435761u)%0x7f0001u);
        reset();dsp.writeReg(Reg_A,TReg56(std::uint64_t(raw)*(std::uint64_t{1}<<24)));
        if(!run(0x233,0x1b3))return 3;
        std::int64_t actual=0;if(!dsp.readRegToInt(Reg_A,actual))return 4;
        if(actual!=*virion::ti2::channelVolumeAccumulator(tables,raw)) {
            std::cerr<<"FAIL: original full lookup accumulator raw="<<raw<<" actual="<<actual
                     <<" expected="<<*virion::ti2::channelVolumeAccumulator(tables,raw)<<'\n';return 1;
        }
        ++checked;
    }
    unsigned combined=0;
    for(unsigned channel=0;channel<128;++channel)for(unsigned patch:{0u,1u,32u,64u,80u,127u})
    for(unsigned a:{0u,32u,127u})for(unsigned b:{0u,64u,127u})for(bool flag:{false,true}) {
        reset();
        memory.set(MemArea_X,0x10028,channel*65536);memory.set(MemArea_Y,0x11028,patch*65536);
        memory.set(MemArea_X,0x1002a,a*65536);memory.set(MemArea_X,0x10029,b*65536);
        memory.set(MemArea_X,0x1002e,flag?0x400000:0);
        const virion::ti2::PartVolumeControls c{std::int32_t(channel*65536),std::int32_t(patch*65536),
            std::int32_t(a*65536),std::int32_t(b*65536),flag};
        const auto trace=*virion::ti2::partVolumeTrace(tables,c);
        const std::array<unsigned,9> stops{{0x504bb,0x504be,0x504c1,0x504c4,0x504c7,0x504ca,0x504ce,0x504d5,0x504d7}};
        const std::array<EReg,9> registers{{Reg_Y1,Reg_X0,Reg_Y1,Reg_X0,Reg_Y1,Reg_X0,Reg_Y1,Reg_Y1,Reg_A1}};
        const std::array<std::int32_t,9> expectedWords{{trace.channel,trace.patch,trace.channelPatch,trace.field2a,
            trace.with2a,trace.field29,trace.with29,trace.beforeFinal,trace.output}};
        unsigned pc=0x504b8;
        for(unsigned stage=0;stage<stops.size();++stage) {
            if(!run(pc,stops[stage]))return 3;
            TReg24 actual;dsp.readReg(registers[stage],actual);
            if(actual.var!=(unsigned(expectedWords[stage])&0xffffff)) {
                std::cerr<<"FAIL: intermediate stage="<<stage<<" channel="<<channel<<" patch="<<patch
                         <<" actual="<<actual.var<<" expected="<<expectedWords[stage]<<'\n';return 1;
            }
            pc=stops[stage];
        }
        const auto expected=*virion::ti2::partVolumeWord(tables,c);
        if(trace.output!=expected) {
            std::cerr<<"FAIL: combined gain channel="<<channel<<" patch="<<patch<<" a="<<a<<" b="<<b
                     <<" flag="<<flag<<" expected="<<expected<<'\n';return 1;
        }
        ++combined;
    }
    std::cout<<"PASS: "<<checked<<" original full lookup accumulators and "<<combined<<" original combined part-volume words, each with nine exact intermediate words\n";
}
