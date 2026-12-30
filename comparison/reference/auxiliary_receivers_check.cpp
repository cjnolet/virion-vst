#include "virion/ti2_auxiliary_receivers.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace a=virion::ti2::auxiliary_receivers;
int main(int argc,char** argv){try{
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream seed(argv[1]);unsigned bank,at,value;
    while(seed>>std::hex>>bank>>at>>value)memory.set(EMemArea(bank),at,value);
    if(!seed.eof())return 2;
    const auto get=[&](a::Space s,unsigned address){return a::Word(dsp_lab::sign_extend(memory.get(s==a::Space::x?MemArea_X:MemArea_Y,address),24));};
    const auto put=[&](a::Space s,unsigned address,a::Word v){memory.set(s==a::Space::x?MemArea_X:MemArea_Y,address,unsigned(v)&0xffffffu);};
    const auto read=[&](a::Space s,unsigned address)->std::optional<a::Word>{if(address>0xbffff)return {};return get(s,address);};
    const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v&0xffffffu));};
    const unsigned callbacks[]{0x519af,0x519b0,0x519b2,0x5197f,0x50978,0x5097a,0x5097f,0x50982,0x50992,0x50995,0x50998,0x5099f,0x5368f,
        0x4fc97,0x4fbce,0x4ff59,0x4fc48,0x4fc4b,0x4fc59,0x4fc5c,0x4fc68,0x4fc94,0x4feff,0x4ff02,0x4ff0f,0x4ff12,0x4fedf,0x4feef,0x51914,0x51915,0x519b4,0x519b5,
        0x56c9b,0x56ca0,0x56ca5,0x56cb0,0x57384,0x5738a,0x57390,0x5739d,0x57707,0x56670,0x56675,0x57cce,0x57cd3,0x56e47,0x56e5a,
        0x4ff1b,0x4ff31,0x4ff5c,0x4f3b9,0x4fed3,0x4fed9,0x4fd72,0x4fe92,0x4ff0b,0x4ff0d,0x4fc56,0x4fc65,0x4fc2c,0x4fc33,0x4fc50,0x4fc53,0x4fc5f,0x4fc62,0x4fb97,0x4fc3a,0x4fc3d,0x4fc40,0x4fbb0,0x4fba4,0x4fb9b,0x4fc6b,0x4fc86,0x4fc8e,0x4fc91,0x4fe8d,0x4fde7,0x52226};
    std::mt19937 random(950096);std::uint64_t checks=0,scenarios=0;
    const auto word=[&](){return a::Word(dsp_lab::sign_extend(random()&0xffffffu,24));};
    for(unsigned callback:callbacks)for(unsigned test=0;test<2048;++test){
        const unsigned part=std::array<unsigned,3>{{0xc40,0x10000,0x72040}}[test%3];
        a::Input input{callback,part,part+(part>=0x4000?0x169:0),0x71000,word(),word()};
        if(test<128)input.accumulator=input.y0=a::Word(test*65536);
        if(test==128)input.accumulator=input.y0=0x7fffff;
        if(test==129)input.accumulator=input.y0=-8388608;
        if(callback==0x4ff5c&&input.y0<0)input.y0&=0x7fffff;
        std::map<unsigned,a::Word> expected;
        const auto remember=[&](a::Space s,unsigned address){expected[virion::ti2::wave_cache::key(s,address)]=get(s,address);};
        for(unsigned offset=0;offset<0x130;++offset){put(a::Space::x,part+offset,word());put(a::Space::y,input.partY+offset,word());}
        if(callback==0x51914||callback==0x51915)put(a::Space::x,part+0x9f,std::array<a::Word,8>{{0,1,2,3,0x10000,0x1fffe,0x7f0000,-65536}}[test%8]);
        if((callback==0x4fedf||callback==0x4feef)&&test<130){put(a::Space::x,part+0x18,-8388608);put(a::Space::y,input.partY+0x18,-8388608);}
        put(a::Space::y,0x481a6,test%3==0?0:test%3==1?65536:-1);put(a::Space::x,0x482c6,word());
        if(a::modernStore(callback)){
            put(a::Space::x,part+0x126,std::array<a::Word,4>{{0,0x1f38,0x78000,0x79000}}[test%4]);
            put(a::Space::x,0x54133,0x78000);put(a::Space::x,0x54132,test%3==0?0x78000:0x79000);
            put(a::Space::x,0x54136,word());put(a::Space::y,0x34,word());
            for(unsigned context:{0u,0x1f38u,0x78000u,0x79000u}){
                put(a::Space::x,context+2,word());
                put(a::Space::x,context+0x27,std::array<a::Word,4>{{0,0x80,0x100,-0x10000}}[(test/4)%4]);
            }
            remember(a::Space::x,0x54132);remember(a::Space::x,0x54133);remember(a::Space::x,0x54136);remember(a::Space::y,0x34);
            for(const auto& modern:a::modernStores)for(a::Word offset:{0,0x80,0x100,-0x10000})remember(a::Space::x,(modern.address+unsigned(offset))&0xffffffu);
        }
        if(callback==0x4ff1b||callback==0x4ff31||callback==0x4ff5c){
            const unsigned count=1+test%55;put(a::Space::x,0x49236,int(count));remember(a::Space::x,0x49236);
            for(unsigned row=0;row<count;++row){
                put(a::Space::x,0x7c+50*row,row%3?int(part+0x500):int(part));
                for(unsigned offset=0;offset<0x3b;++offset){put(a::Space::x,0x45c80+0x3b*row+offset,word());remember(a::Space::x,0x45c80+0x3b*row+offset);}
            }
            put(a::Space::x,part+0x20,test%2?0xac5:0x50201);put(a::Space::y,input.partY+0x1f,test%2?0x46afd:0x46b0f);
            const auto index=dsp_lab::runtime::floorShiftClampI64x2<16,32>({input.y0,0})[0];
            if(callback==0x4ff1b&&test%3==0)put(a::Space::x,part+0x1f,get(a::Space::y,unsigned(std::min<a::I>(a::I(0x46adc)+index,0x46ae3))));
            if(callback==0x4ff31&&test%3==0)put(a::Space::x,part+0x21,get(a::Space::y,unsigned(std::min<a::I>(a::I(0x46aec)+index,0x46aef))));
            if(callback==0x4ff5c&&test%3==0)put(a::Space::x,part+0x20,get(a::Space::y,0x46ad0+((unsigned(input.y0)>>16)&3u)));
        }
        if(callback==0x4fed3||callback==0x4fed9){
            const unsigned count=test%56;put(a::Space::x,0x49236,int(count));put(a::Space::x,part-8,word());put(a::Space::x,0x55fe4,word());
            remember(a::Space::x,0x55fe4);remember(a::Space::x,0x49236);
            for(unsigned row=0;row<2*count;++row){
                put(a::Space::x,0x7c+50*row,row%3?int(part+0x500):int(part));put(a::Space::x,0x7e +50*row,word());
                for(unsigned offset:{0x12u,0x14u}){put(a::Space::y,0x45c80+0x3b*row+offset,word());remember(a::Space::y,0x45c80+0x3b*row+offset);}
            }
        }
        put(a::Space::x,0x48298,input.y0);remember(a::Space::x,0x48298);
        put(a::Space::x,input.valueAddress,word());put(a::Space::x,0x46ead,word());
        for(unsigned offset=0;offset<0x130;++offset){remember(a::Space::x,part+offset);remember(a::Space::y,input.partY+offset);}
        remember(a::Space::x,input.valueAddress);remember(a::Space::x,0x46ead);
        remember(a::Space::x,0x482c6);remember(a::Space::y,0x46a75);remember(a::Space::y,0x4847a);
        a::Journal journal;
        if(a::process(input,read,journal)!=a::Status::applied)throw std::runtime_error("native callback rejected");
        for(std::size_t i=0;i<journal.size();++i){const auto& entry=*journal.at(i);expected[entry.address]=entry.value;}
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R1,part);wr(Reg_R4,input.partY);wr(Reg_R2,input.valueAddress);wr(Reg_Y0,unsigned(input.y0));
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(std::int64_t(input.accumulator)*0x1000000)&0xffffffffffffffu));
        dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,callback);dsp.setPC(0x1ef0);
        unsigned instructions=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&instructions++<16384)dsp.execInterpreter();
        if(unsigned(dsp.getPC().var)!=0x1ef2){std::cerr<<"watchdog callback="<<std::hex<<callback<<" test="<<std::dec<<test<<" pc="<<std::hex<<unsigned(dsp.getPC().var)<<'\n';throw std::runtime_error("original watchdog");}
        for(const auto& entry:expected){const auto s=entry.first>>24?a::Space::y:a::Space::x;const auto address=entry.first&0xffffffu;const auto actual=get(s,address);++checks;
            if(actual!=entry.second){std::cerr<<"callback="<<std::hex<<callback<<" test="<<std::dec<<test<<" address="<<std::hex<<entry.first<<" native="<<entry.second<<" original="<<actual<<'\n';throw std::runtime_error("callback mismatch");}}
        ++scenarios;
    }
    std::cout<<"PASS bare auxiliary callbacks: on-chip/external prototype, independent A/Y0, endpoint and fractional controls scenarios="<<scenarios<<" exact_checks="<<checks<<" max_error=0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
