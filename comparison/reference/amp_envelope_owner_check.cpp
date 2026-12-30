#include "virion/ti2_amp_envelope_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace amp=virion::ti2::amp_envelope;
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w;
        while(f>>std::hex>>w)memory.set(MemArea_P,at++,w);return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
    const auto put=[&](EMemArea a,unsigned at,std::int64_t v){memory.set(a,at,amp::address(v));};
    const auto get=[&](EMemArea a,unsigned at){return memory.get(a,at);};
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return v.var;};
    const auto run=[&](unsigned entry){
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);
        unsigned count=0;while(dsp.getPC().var!=0x20002&&count++<128)dsp.execInterpreter();
        return dsp.getPC().var==0x20002;};
    const auto install=[&](const amp::State& s){
        put(MemArea_X,0x50,s.envelope.level48>>24);put(MemArea_Y,0x50,s.envelope.level48);
        put(MemArea_X,0x51,s.envelope.stage);put(MemArea_Y,0x51,s.marker);
        put(MemArea_X,0x52,s.timer48>>24);put(MemArea_Y,0x52,s.timer48);};
    const auto equal=[&](const amp::State& s){return get(MemArea_X,0x50)==amp::address(s.envelope.level48>>24)&&
        get(MemArea_Y,0x50)==amp::address(s.envelope.level48)&&get(MemArea_X,0x51)==s.envelope.stage&&
        get(MemArea_Y,0x51)==amp::address(s.marker)&&get(MemArea_X,0x52)==amp::address(s.timer48>>24)&&
        get(MemArea_Y,0x52)==amp::address(s.timer48);};
    std::mt19937 rng(250029);constexpr std::int64_t unit=std::int64_t{1}<<24;
    for(unsigned test=0;test<100000;++test) {
        amp::State s{{std::int64_t(rng()&0x7fffff)*unit+(rng()&0xffffff),test%3==0?0xb12u:test%3==1?0xb14u:0x74000u},
            test%2?-0x100000:0,std::int64_t(rng()%256)*unit+(rng()&0xffffff)};
        install(s);wr(Reg_R0,0x50);wr(Reg_N0,0);wr(Reg_R1,0x71000);
        if(test<10000) {
            const int trigger=int(test%3)-1;put(MemArea_X,0x49238,trigger);
            amp::initialize(s,0x71000,trigger);
            if(!run(0x4f3cf)||!equal(s)){std::cerr<<"init mismatch "<<test<<'\n';return 1;}
            continue;
        }
        const auto coefficient=std::int32_t(rng()&0xffffff)-8388608;
        const auto target=test%4==0?-0x100000:test%4==1?-1:std::int32_t(rng()&0x7fffff);
        const unsigned shift=test%8,stage=s.envelope.stage;
        put(MemArea_X,stage,coefficient);put(MemArea_Y,stage+(stage>=0x4000?0x169:0),target);
        put(MemArea_Y,0x4856b,shift);
        const auto output=amp::visit(s,{coefficient,target},shift);
        if(!run(0x29b)||!equal(s)||reg(Reg_A1)!=amp::address(output)) {
            std::cerr<<"visit mismatch case="<<test<<" coeff="<<coefficient<<" target="<<target<<" shift="<<shift
                <<" stage="<<stage<<" expected output="<<output<<" actual="<<reg(Reg_A1)
                <<" level="<<s.highWord()<<" actual level="<<get(MemArea_X,0x50)<<" marker="<<s.marker
                <<" actual marker="<<get(MemArea_Y,0x51)<<'\n';return 1;
        }
    }
    amp::Descriptors bank;std::ifstream descriptors(argv[3]);
    if(!amp::loadDescriptors(descriptors,bank,0x74040))return 2;
    for(unsigned test=0;test<4096;++test) {
        amp::State s;s.envelope.stage=test%8==0?bank.partR1-0x3e:0xb14+test%8;
        const bool samePart=(test&8)!=0;
        put(MemArea_X,0x51,s.envelope.stage);put(MemArea_X,0x7502c,bank.partR1+(samePart?0:1));
        wr(Reg_SR,0);wr(Reg_R0,0x50);wr(Reg_R5,0x75000);wr(Reg_X1,bank.partR1-0x3e);
        wr(Reg_A0,0);wr(Reg_A1,bank.partR1);wr(Reg_A2,0);
        amp::retargetSustain(s,bank,samePart);dsp.setPC(0x4f47a);
        unsigned count=0;while(dsp.getPC().var!=0x4f488&&count++<32)dsp.execInterpreter();
        if(dsp.getPC().var!=0x4f488||get(MemArea_X,0x51)!=s.envelope.stage){std::cerr<<"sustain retarget mismatch "<<test<<'\n';return 1;}
    }
    for(unsigned test=0;test<4096;++test) {
        amp::Descriptors controls=bank;controls.ordinary[2]={std::int32_t(rng()&0xffffff)-8388608,std::int32_t(rng()&0x7fffff)};
        controls.ordinary[1].target=std::int32_t(rng()&0x7fffff);
        wr(Reg_R1,0x74040);wr(Reg_R4,0x741a9);
        put(MemArea_X,0x74002,controls.ordinary[2].coefficient);
        put(MemArea_Y,0x7416b,controls.ordinary[2].target);put(MemArea_Y,0x7416a,controls.ordinary[1].target);
        controls.refreshSharedSlope();
        if(!run(0x4f48c)||get(MemArea_X,0xb16)!=amp::address(controls.internal[4].coefficient)||
           get(MemArea_Y,0xb16)!=amp::address(controls.internal[4].target)||
           get(MemArea_X,0xb18)!=amp::address(controls.internal[6].coefficient)||
           get(MemArea_Y,0xb18)!=amp::address(controls.internal[6].target)){
            std::cerr<<"shared-slope mismatch "<<test<<" expected="<<controls.internal[4].coefficient<<" actual="<<get(MemArea_X,0xb16)<<'\n';return 1;
        }
    }
    const auto upload=[&](){
        for(unsigned i=0;i<6;++i){put(MemArea_X,0x74000+i,bank.ordinary[i].coefficient);put(MemArea_Y,0x74169+i,bank.ordinary[i].target);}
        for(unsigned i=0;i<8;++i){put(MemArea_X,0xb12+i,bank.internal[i].coefficient);put(MemArea_Y,0xb12+i,bank.internal[i].target);}
    };
    unsigned sequenceVisits=0;
    for(unsigned scenario=0;scenario<8;++scenario) {
        amp::State s;amp::initialize(s,bank.partR1,1);install(s);upload();
        for(unsigned tick=0;tick<1024;++tick) {
            if(tick==100)amp::release(s,bank.partR1,true);
            if(tick==400)amp::initialize(s,bank.partR1,0);
            if(tick==500)s.envelope.stage=0xb12+scenario;
            if(tick==700)amp::initialize(s,bank.partR1,1);
            // Events are applied to both owners before this vector visit.
            if(tick==100||tick==400||tick==500||tick==700)install(s);
            wr(Reg_R0,0x50);wr(Reg_N0,0);
            put(MemArea_Y,0x4856b,scenario);
            const auto output=amp::service(s,bank,scenario);
            if(!output||!run(0x29b)||!equal(s)||reg(Reg_A1)!=amp::address(*output)||reg(Reg_R0)!=0x53) {
                std::cerr<<"sequence mismatch scenario="<<scenario<<" tick="<<tick<<'\n';return 1;
            }
            ++sequenceVisits;
        }
    }
    std::cout<<"PASS 10000 initializations and 90000 original AMP ordinary/marker/internal-descriptor owner visits; exact six state words and A1; "
        <<sequenceVisits<<" chained original-template visits with release/retrigger/B12..B19 and exact R0+3 cadence; 4096 shared slope descriptor updates; 4096 live sustain retarget decisions\n";
}
