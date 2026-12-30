// Original interpreter differential: supplied local images, no embedded firmware.
#include "virion/ti2_matrix_target.hpp"
#include "virion/ti2_channel_volume.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
using namespace dsp56k;
int main(int argc,char** argv) {
    if(argc!=4){std::cerr<<"usage: matrix-target-check internal.words program.words private-envelope.tables\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at) {
        std::ifstream stream(path);unsigned word=0;
        while(stream>>std::hex>>word){if(word>0xffffff)return false;memory.set(MemArea_P,at++,word);}
        return stream.eof();
    };
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0xcb9)!=0x247e51 ||
       memory.get(MemArea_P,0x504a5)!=0x5ff000 || memory.get(MemArea_P,0x519b5)!=0x0d021e)return 2;
    const auto wr=[&](EReg r,unsigned word){dsp.writeReg(r,TReg24(word&0xffffffu));};
    const auto reset=[&](std::int32_t raw) {
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_R1,0x10000);wr(Reg_R4,0x11000);wr(Reg_R2,0x12000);
        wr(Reg_Y0,unsigned(raw));
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(raw)*(std::uint64_t{1}<<24)));
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
    };
    const auto run=[&](unsigned begin,unsigned end,unsigned alternate=0) {
        dsp.setPC(begin);unsigned steps=0;
        while(unsigned(dsp.getPC().var)!=end && unsigned(dsp.getPC().var)!=alternate && steps++<128)dsp.execInterpreter();
        return unsigned(dsp.getPC().var)==end || unsigned(dsp.getPC().var)==alternate;
    };
    virion::ti2::EnvelopeTables tables;std::ifstream resource(argv[3]);
    if(!virion::ti2::loadEnvelopeTables(resource,tables))return 2;
    for(unsigned i=0;i<33;++i)memory.set(MemArea_Y,0x46d05+i,unsigned(tables.sustain[i]));
    unsigned volumeChecks=0;
    for(unsigned raw=0x7f0000;raw<=0x7fffff;++raw) {
        for(unsigned entry:{0x233u,0x244u}) {
            reset(std::int32_t(raw));
            if(!run(entry,0x1b3))return 3;
            // P244 has a JSR lookup: complete its remainder before transfer.
            if(entry==0x244 && !run(0x1b3,0x24b))return 3;
            dsp.setPC(0x21a);dsp.execInterpreter();TReg24 actual;dsp.readReg(Reg_Y0,actual);
            const auto trace=*virion::ti2::partVolumeTrace(tables,{0,0,std::int32_t(raw),0,false});
            const auto expected=entry==0x233?*virion::ti2::channelVolumeWordAtControl(tables,std::int32_t(raw)):trace.field2a;
            if(actual.var!=expected){std::cerr<<"volume entry="<<entry<<" raw="<<raw<<" actual="<<actual.var<<" expected="<<expected<<'\n';return 5;}
            ++volumeChecks;
        }
    }
    // The independently verified loader binding supplies these descriptor
    // cells. Execute the actual assignment walk and first-owner seed.
    for(unsigned raw=0;raw<128;++raw) {
        reset(0);memory.set(MemArea_X,4,0x10000);memory.set(MemArea_Y,4,0x11000);
        memory.set(MemArea_Y,5,65536);memory.set(MemArea_Y,0xb50,0x10000);
        memory.set(MemArea_Y,0x48214,0x47c07);
        memory.set(MemArea_X,0x47c07,raw*65536);memory.set(MemArea_X,0x47c08,0x504b3);
        for(unsigned owner=0;owner<20;++owner)memory.set(MemArea_X,0x100d5+3*owner,0);
        if(!run(0x51d5e,0x51da1))return 3;
        virion::ti2::MatrixTarget seeded(std::int32_t(raw*65536));
        if(memory.get(MemArea_X,0x100d5)!=0x47c08 || memory.get(MemArea_X,0x100d6)!=unsigned(seeded.high()) ||
           memory.get(MemArea_X,0x100d7)!=seeded.low() || memory.get(MemArea_Y,0x110d5)!=raw*65536) {
            std::cerr<<"assignment raw="<<raw<<'\n';return 8;
        }
    }
    unsigned checks=0;
    for(int depth=-64;depth<=63;++depth) {
        reset((depth+64)*65536);
        if(!run(0x1b4,0x1b8))return 3;
        dsp.setPC(0x21a);dsp.execInterpreter();
        TReg24 word;dsp.readReg(Reg_Y0,word);
        if(word.var!=(unsigned(virion::ti2::matrixDepthWord(depth))&0xffffffu)){std::cerr<<"depth="<<depth<<" actual="<<word.var<<" expected="<<virion::ti2::matrixDepthWord(depth)<<'\n';return 4;}
    }
    std::uint32_t rng=0x126cafeu;
    const auto next=[&] {rng=rng*1664525u+1013904223u;return rng;};
    virion::ti2::MatrixTarget target;
    std::int32_t oldSource=0,oldAmount=0;
    for(unsigned test=0;test<65536;++test) {
        if(test%32==0) {target.seed(std::int32_t(next()&0x7fffff));oldSource=0;oldAmount=0;}
        const auto source=std::int32_t(next()&0xffffffu)-0x800000;
        const auto amount=virion::ti2::matrixDepthWord(int(next()%128)-64);
        reset(0);wr(Reg_R0,0x14000);wr(Reg_R2,0x15000);wr(Reg_X0,unsigned(amount));
        const bool editAmount=test%2;
        wr(Reg_Y0,unsigned(editAmount?amount:source));wr(Reg_X1,unsigned(oldSource));
        wr(Reg_X0,unsigned(oldAmount));
        memory.set(MemArea_X,0xb4f,unsigned(oldSource)&0xffffffu);
        memory.set(MemArea_X,0x140d6,unsigned(target.high())&0xffffffu);
        memory.set(MemArea_X,0x140d7,target.low());
        memory.set(MemArea_Y,5,unsigned(source)&0xffffffu);
        TReg24 priorX1;dsp.readReg(Reg_X1,priorX1);
        const auto priorRetained=target.retained();
        const auto expected=editAmount?target.replaceAmount(oldSource,oldAmount,amount):
            target.replaceSource(oldSource,source,oldAmount);
        memory.set(MemArea_X,0x140d5,0x15000);
        if(!run(editAmount?0x51ca0:0x20a,editAmount?0x51cb6:0x21b))return 3;
        TReg24 actual;dsp.readReg(Reg_Y0,actual);
        if(unsigned(actual.var)!=unsigned(expected) || memory.get(MemArea_X,0x140d6)!=(unsigned(target.high())&0xffffffu) ||
           memory.get(MemArea_X,0x140d7)!=target.low()) {
            std::cerr<<"FAIL matrix test="<<test<<" coordinate="<<actual.var<<" expected="<<expected
                     <<" high="<<memory.get(MemArea_X,0x140d6)<<" expectedHigh="<<(unsigned(target.high())&0xffffffu)
                     <<" low="<<memory.get(MemArea_X,0x140d7)<<" expectedLow="<<target.low()<<" oldSource="<<oldSource<<" source="<<source<<" oldAmount="<<oldAmount<<" amount="<<amount<<" retained="<<priorRetained<<" actualPriorX1="<<priorX1.var<<'\n';return 1;
        }
        if(editAmount)oldAmount=amount;else oldSource=source;
        ++checks;
    }
    unsigned lifecycleChecks=0;
    for(unsigned test=0;test<16384;++test) {
        target.restore(std::int32_t(next()&0xffffffu)-0x800000,next()&0xffffffu);
        const auto source=std::int32_t(next()&0xffffffu)-0x800000;
        const auto amount=virion::ti2::matrixDepthWord(int(next()%128)-64);
        reset(0);wr(Reg_R0,0x14000);wr(Reg_R2,0x15000);
        memory.set(MemArea_X,0x140d6,unsigned(target.high())&0xffffffu);
        memory.set(MemArea_X,0x140d7,target.low());
        memory.set(MemArea_X,0x100c1,unsigned(amount)&0xffffffu);
        memory.set(MemArea_X,0xb4f,unsigned(source)&0xffffffu);
        const auto expected=target.attach(source,amount);
        if(!run(0x51da7,0x51db6))return 3;
        TReg24 actual;dsp.readReg(Reg_Y0,actual);
        if(actual.var!=expected || memory.get(MemArea_X,0x140d6)!=(unsigned(target.high())&0xffffffu) ||
           memory.get(MemArea_X,0x140d7)!=target.low()) {
            std::cerr<<"attach test="<<test<<" actual="<<actual.var<<" expected="<<expected<<'\n';return 6;
        }
        ++lifecycleChecks;
        const auto oldBase=std::int32_t(next()&0x7fffffu),newBase=std::int32_t(next()&0x7fffffu);
        reset(0);wr(Reg_R1,0x14000);
        memory.set(MemArea_X,0x140d6,unsigned(target.high())&0xffffffu);
        memory.set(MemArea_X,0x140d7,target.low());
        memory.set(MemArea_Y,0x110d5,unsigned(oldBase));memory.set(MemArea_Y,5,unsigned(newBase));
        const auto baseExpected=target.replaceBase(oldBase,newBase);
        if(!run(0xcf6,0xd09))return 3;
        dsp.readReg(Reg_Y0,actual);
        if(actual.var!=baseExpected || memory.get(MemArea_X,0x140d6)!=(unsigned(target.high())&0xffffffu) ||
           memory.get(MemArea_X,0x140d7)!=target.low()) {
            std::cerr<<"base test="<<test<<" actual="<<actual.var<<" expected="<<baseExpected<<'\n';return 7;
        }
        ++lifecycleChecks;
    }
    std::cout<<"PASS: 128 original destination1 owner assignments, 128 exact signed depths and "<<checks<<" retained original matrix target updates/publications and "<<volumeChecks<<" high fractional P233/P244 words and "<<lifecycleChecks<<" attach/base lifecycle words\n";
}
