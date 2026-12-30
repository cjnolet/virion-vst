// Original instruction/layout and secondary queue oracle; never native audio.
#include "virion/ti2_control_cadence.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <vector>
using namespace dsp56k;
namespace s=virion::ti2_control_smooth;
using Calls=std::vector<std::pair<unsigned,std::int32_t>>;
int main(int argc,char** argv){
    if(argc!=3){std::cerr<<"usage: control-cadence-check private-internal.words private-program.words\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned address){std::ifstream f(path);unsigned w;
        while(f>>std::hex>>w)memory.set(MemArea_P,address++,w);return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||
       memory.get(MemArea_P,0x530f5)!=0x5fa900||
       memory.get(MemArea_P,0xbfb)!=0x5ff000)return 2;
    const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
    const auto prepare=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R1,0x10000);wr(Reg_R4,0x10169);};
    Calls actual;
    const auto run=[&](unsigned start,unsigned stop=0u){
        dsp.setPC(start);
        for(unsigned n=0;n<100000;++n){const auto pc=unsigned(dsp.getPC().var);
            if(pc==stop||(memory.get(MemArea_P,pc)==0x00000c&&reg(Reg_SP)==0))return true;
            if(pc==0xcb4){actual.emplace_back(reg(Reg_R2),std::int32_t(dsp_lab::sign_extend(reg(Reg_Y0),24)));return true;}
            dsp.execInterpreter();}
        std::cerr<<"original runaway at "<<std::hex<<dsp.getPC().var<<'\n';return false;
    };
    unsigned layoutWords=0,copyWords=0,replayWords=0,callbackChecks=0,musicChecks=0;
    const auto checkLayout=[&](s::BlockLayout x,bool part){
        const unsigned expected[]{x.controlShift,x.spanFrames,x.spanMask,x.halfSpan,x.spanExponent,x.extraSpans};
        for(unsigned i=0;i<(part?6u:5u);++i){
            if(memory.get(MemArea_Y,0x4856b+i)!=expected[i]){
                std::cerr<<"layout mismatch address "<<std::hex<<(0x4856b+i)<<" actual "<<memory.get(MemArea_Y,0x4856b+i)<<" expected "<<expected[i]<<'\n';return false;}
            ++layoutWords;}
        if(part){if(reg(Reg_M6)!=x.totalMask)return false;++layoutWords;}return true;
    };
    for(unsigned exponent=2;exponent<=10;++exponent){
        prepare();memory.set(MemArea_Y,0x16,1);memory.set(MemArea_Y,0x28,1u<<exponent);memory.set(MemArea_Y,0x29,exponent);
        if(!run(0x530f5)||!checkLayout(*s::globalBlockLayout(1u<<exponent,exponent),false))return 1;
        for(unsigned limit=2;limit<=10;++limit){
            prepare();memory.set(MemArea_Y,0x55fd9,1u<<exponent);memory.set(MemArea_Y,0x55fda,exponent);memory.set(MemArea_Y,0x56267,limit);
            if(!run(0x530c4)||!checkLayout(*s::partBlockLayout(1u<<exponent,exponent,limit),true))return 1;
        }
    }
    const auto words=[](const s::Record& r){return std::array<std::int32_t,7>{{r.active,r.sequence,r.owner,r.receiver,r.current,r.target,r.increment}};};
    const auto compareBank=[&](const s::Controller& model,unsigned address,unsigned& count){
        for(unsigned i=0;i<16;++i){const auto w=words(model.records()[i]);for(unsigned j=0;j<7;++j){
            if(memory.get(MemArea_X,address+7*i+j)!=(unsigned(w[j])&0xffffff)){
                std::cerr<<"record mismatch bank "<<std::hex<<address<<" slot "<<i<<" field "<<j<<" actual "<<memory.get(MemArea_X,address+7*i+j)<<" expected "<<(unsigned(w[j])&0xffffff)<<'\n';return false;}
            ++count;}}
        return true;
    };
    for(unsigned mode:{0u,1u,2u,3u,5u})for(unsigned exponent=2;exponent<=6;++exponent)for(unsigned gate=0;gate<3;++gate){
        s::Controller primary;primary.setMode(mode);
        for(unsigned i=0;i<8;++i){primary.receive(0x12001+2*i,0x200000,true);primary.receive(0x12001+2*i,0x600000,true);}
        for(unsigned i=0;i<16;++i){const auto w=words(primary.records()[i]);for(unsigned j=0;j<7;++j)
            memory.set(MemArea_X,0x49951+7*i+j,unsigned(w[j])&0xffffff);}
        Calls expectedPrimary;const auto marker=s::primaryService(primary,*s::globalBlockLayout(64,6),
            [&](unsigned r,std::int32_t v){expectedPrimary.emplace_back(r,v);});
        if(!marker)return 2;
        prepare();memory.set(MemArea_X,0x100b1,unsigned(primary.modeWord()));
        memory.set(MemArea_Y,0x4856b,4);actual.clear();
        if(!run(0x51a80,0xc1c))return 2;
        for(unsigned slot=0;slot<16;++slot){prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);
            const auto before=actual.size();if(!run(0xc1e,0xc4b))return 2;
            if(actual.size()!=before&&!run(0xc44,0xc4b))return 2;}
        if(actual!=expectedPrimary || (memory.get(MemArea_Y,0x481a4)!=0)!=*marker ||
           !compareBank(primary,0x49951,replayWords)){
            std::cerr<<"primary marker/callback mismatch mode "<<mode<<" actual marker "<<memory.get(MemArea_Y,0x481a4)<<" expected "<<*marker<<'\n';return 1;}
        ++callbackChecks;
        prepare();memory.set(MemArea_Y,0x481a4,1);
        if(!run(0xbfb)||!compareBank(primary,0x499c1,copyWords))return 1;
        const auto layout=*s::partBlockLayout(64,6,exponent);s::ReplayBank replay;
        if(!replay.begin(primary,0x10000,layout,true)||
           !replay.begin(primary,0x10000,layout,gate!=1))return 2;
        for(unsigned step=0;step<layout.extraSpans;++step){
            prepare();memory.set(MemArea_X,0,0x10000);memory.set(MemArea_X,0x100b1,unsigned(primary.modeWord()));
            memory.set(MemArea_Y,0x48295,gate==2?127:0);memory.set(MemArea_Y,0x481a4,gate==1?0:1);
            memory.set(MemArea_Y,0x4856b,layout.controlShift);
            actual.clear();Calls expected;
            const auto status=replay.next(gate==2?127:0,[&](unsigned r,std::int32_t v){expected.emplace_back(r,v);});
            if(!run(0xc0e,0xc1c))return 2;
            if(status==s::ReplayStep::serviced){
                if(unsigned(dsp.getPC().var)!=0xc1c)return 1;
                for(unsigned slot=0;slot<16;++slot){prepare();wr(Reg_R5,0x499c1+7*slot);wr(Reg_N5,2);
                    const auto before=actual.size();if(!run(0xc1e,0xc4b))return 2;
                    if(actual.size()!=before&&!run(0xc44,0xc4b))return 2;}
            }else if(unsigned(dsp.getPC().var)==0xc1c)return 1;
            if(actual!=expected){std::cerr<<"callback mismatch mode "<<mode<<" exponent "<<exponent<<" gate "<<gate<<" step "<<step<<'\n';return 1;}
            ++callbackChecks;
            if(!compareBank(*replay.working(),0x499c1,replayWords)||!compareBank(primary,0x49951,replayWords))return 1;
        }
    }
    for(unsigned mode=4;mode<=20;++mode)for(std::int32_t pulse:{-1,0,1})
    for(std::int32_t first:{-1,0,1})for(std::int32_t second:{-1,0,1}){
        s::Controller music;music.setMode(mode);music.receive(0x12001,0x200000,true);music.receive(0x12001,0x600000,true);
        for(unsigned i=0;i<16;++i){const auto w=words(music.records()[i]);for(unsigned j=0;j<7;++j)
            memory.set(MemArea_X,0x49951+7*i+j,unsigned(w[j])&0xffffff);}
        memory.set(MemArea_X,0x100b1,unsigned(music.modeWord()));memory.set(MemArea_Y,0x1021a,0);
        memory.set(MemArea_X,0xb54,unsigned(pulse)&0xffffff);memory.set(MemArea_X,0x46eaf,unsigned(first)&0xffffff);
        memory.set(MemArea_X,0xb57,unsigned(second)&0xffffff);Calls expected;actual.clear();
        if(!s::musicalService(music,{pulse,first,second},[&](unsigned r,std::int32_t v){expected.emplace_back(r,v);}))return 2;
        prepare();if(!run(0x51a8b,0x51aa9))return 2;
        if(unsigned(dsp.getPC().var)==0x51aa9)for(unsigned slot=0;slot<16;++slot){
            prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);memory.set(MemArea_X,0,0x10000);
            if(!run(0x51ab0,0x51ac7))return 2;
        }
        if(actual!=expected || memory.get(MemArea_Y,0x1021a)!=(unsigned(music.countdown())&0xffffff) ||
           !compareBank(music,0x49951,replayWords)){
            std::cerr<<"musical raw gate mismatch "<<mode<<' '<<pulse<<' '<<first<<' '<<second<<'\n';return 1;}
        ++musicChecks;
    }
    std::cout<<"PASS: "<<layoutWords<<" original layout words, "<<copyWords<<" copy words, "<<replayWords
             <<" secondary/unchanged-primary words, "<<callbackChecks<<" callback sequences, "<<musicChecks<<" signed musical services\n";
}
