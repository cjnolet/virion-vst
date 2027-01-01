#include <virion/ti2_canonical_selected_lfo_timing.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_selected_lfo_timing;
namespace bus=virion::ti2::canonical_bus;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
static_assert(!g_useJIT,"Matching interpreter reference required");
int main(int argc,char** argv){try {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);
    Memory original(validator,0x100000,0x100000,0x20000);
    auto dspOwner=std::make_unique<DSP>(original,&px,&py);auto& dsp=*dspOwner;
    cm::Owner native;
    {
        s::Owner initial;if(initial.freshOsTirusAllocation()!=s::Status::applied)return 2;
        std::vector<cm::Seed> seeds;std::ifstream input(argv[1]);unsigned area,address,value;
        while(input>>std::hex>>area>>address>>value) {
            original.set(EMemArea(area),address,value);
            seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,address,s::rc::pointer(value)});
        }
        if(!input.eof()||initial.load(seeds.data(),seeds.size())!=s::Status::applied)return 2;
        native=initial.memory();
    }
    const auto fixture=[&](cm::Area area,unsigned address,int value){
        original.set(area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P,address,unsigned(value)&0xffffffu);
        if(native.write(area,address,value)!=cm::Status::applied)throw std::runtime_error("fixture");
    };
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
    const auto reg=[&](EReg which){TReg24 value;dsp.readReg(which,value);return unsigned(value.var);};
    const auto acc=[&](EReg which){TReg56 value;dsp.readReg(which,value);return dsp_lab::sign_extend(std::uint64_t(value.var)&0xffffffffffffffULL,56);};
    std::mt19937 random(42516517);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,vectorWrites=0,controlWrites=0,unchanged=0,transportVisits=0;
    bus::Peripherals peripherals;
    for(unsigned scene=0;scene<1008;++scene){
        const auto entry=std::array<c::Entry,21>{{c::Entry::indirect25D,c::Entry::selected4F1DC,c::Entry::first4F13B,c::Entry::second4F154,c::Entry::third4F165,c::Entry::enable4F16D,c::Entry::transport4F17C,c::Entry::gated4F1C4,c::Entry::input4F233,c::Entry::ring4F23B,c::Entry::ring4F248,c::Entry::ring4F255,c::Entry::patched4F262,c::Entry::patched4F26A,c::Entry::levels4F272,c::Entry::phase4F2C8,c::Entry::external4F2EF,c::Entry::decay4F2FE,c::Entry::load4F319,c::Entry::select4F33B,c::Entry::pulse531E9}}[scene%21];
        const unsigned part=scene&8?0x3000:0x74040,partY=part<0x4000?part:part+0x169;
        fixture(cm::Area::y,0x48468,int(part));fixture(cm::Area::y,0xb11,entry==c::Entry::load4F319?0x4f319:int(std::array<unsigned,11>{{0x4f1dc,0x4f233,0x4f1c4,0x4f23b,0x4f248,0x4f255,0x531e9,0x531e9,0x531e9,0x4f262,0x4f26a}}[scene/21%11]));
        for(unsigned at=0x4a000;at<0x4e000;++at)fixture(cm::Area::x,at,scene&64?word():int(scene%32)*0x10000);
        fixture(cm::Area::p,0x4f265,0x4a100+int(scene%16));fixture(cm::Area::p,0x4f267,0x4a140+int(scene%16));fixture(cm::Area::p,0x4f26d,0x4a200+int(scene%16));fixture(cm::Area::p,0x4f26f,0x4a240+int(scene%16));
        fixture(cm::Area::x,part+0x111,scene/21%3==1?1:0);fixture(cm::Area::x,part+0x93,0);fixture(cm::Area::y,partY+0x32,0);fixture(cm::Area::y,partY+9,0);fixture(cm::Area::x,part+0x32,0);
        fixture(cm::Area::x,0x5f158,scene/21%3==2?1:0);fixture(cm::Area::y,0x5f158,int(scene/21%2));fixture(cm::Area::x,0x5f162,word());
        fixture(cm::Area::x,0x4829a,std::array<int,7>{{-1,0,1,64,0x3ff,0xc00,0x9600}}[scene/21%7]);fixture(cm::Area::x,0x4829b,std::array<int,7>{{-1,0,1,64,0x3ff,0xc00,0x9600}}[scene/63%7]);
        fixture(cm::Area::y,0x53eba,std::array<int,3>{{-1,0,1}}[scene/21%3]);fixture(cm::Area::y,0x53ebe,word());
        fixture(cm::Area::y,0x55247,0x4a000+int(scene%64)*32);fixture(cm::Area::x,0x5524a,int(scene/21%2));fixture(cm::Area::x,0x55249,0);
        for(unsigned i=0;i<3;++i){const int offset=std::array<int,3>{{-0x26,-0x1e,-0x16}}[i];fixture(cm::Area::x,part+offset,std::array<int,4>{{0x334,0x4f525,0x4f549,0x4f579}}[(scene/7+i)%4]);fixture(cm::Area::y,partY+offset,scene&(1u<<i)?0x20000:0);}
        fixture(cm::Area::x,0xb0e,word());fixture(cm::Area::y,0xb0e,word());fixture(cm::Area::x,0xb0f,word());
        fixture(cm::Area::x,0xb10,std::array<int,3>{{-1,0,1}}[scene/7%3]);fixture(cm::Area::y,0xb10,std::array<int,3>{{-1,0,1}}[scene/21%3]);
        fixture(cm::Area::y,0x48293,std::array<int,3>{{0,1,-1}}[scene/7%3]);fixture(cm::Area::x,0x4806d,std::array<int,3>{{0,1,-1}}[scene/21%3]);
        fixture(cm::Area::x,0x480b7,std::array<int,6>{{0,1,0x10000,0x400000,0x7fffff,-8388608}}[scene/9%6]);
        fixture(cm::Area::y,0x53eb7,word());fixture(cm::Area::x,0x480bb,word());fixture(cm::Area::x,0x5f22f,word());
        px.write(0xffff8f,0x2800+(scene&1));const auto actualControl=s::rc::pointer(px.read(0xffff8f,Instruction(0)));const bus::Seed seed{c::Space::x,0xffff8f,actualControl};if(peripherals.prepareActual(&seed,1)!=bus::Status::applied)return 2;
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.r[0]=0x4c000;initial.r[1]=part;initial.r[2]=0x4c200;initial.r[4]=0x4c240;initial.n[0]=1;initial.r[7]=0x4a000+(scene/21%2)*0x2000+(0x800+(scene%64)*32)%0x2000;
        initial.x0=word();initial.x1=word();initial.y0=entry==c::Entry::select4F33B?int(scene/21%13)*0x10000:word();initial.y1=word();
        initial.a=c::I(std::array<int,8>{{-8388608,-0x400000,-1,0,1,0x3fffff,0x400000,0x7fffff}}[scene/7%8])*0x1000000;initial.b=dsp_lab::sign_extend((std::uint64_t(random())<<24)^random(),56);
        for(unsigned tick=0;tick<3;++tick){

            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000){transportVisits+=unsigned(dsp.getPC().var)==0x4f17c;dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();const bus::ReadView read{&native,&peripherals};const auto program=[&](unsigned at){return native.read(cm::Area::p,at);};
            const auto status=c::process(entry,result,read,program,*writes);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));vectorWrites+=writes->latest(*cm::Owner::key(cm::Area::p,0x56)).has_value()+writes->latest(*cm::Owner::key(cm::Area::p,0x5a)).has_value()+writes->latest(*cm::Owner::key(cm::Area::p,0x5e)).has_value();controlWrites+=writes->latest(*bus::key(c::Space::x,0xffff8f)).has_value();unchanged+=writes->size()==1;
        if(bus::publish(native,peripherals,*writes)!=bus::Status::applied)throw std::runtime_error("publication");
        for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){
            const auto expected=bank==0?result.r[i]:bank==1?result.m[i]:result.n[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checked;
            if(expected!=actual){std::cerr<<"register scene="<<scene<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}
        }
        for(unsigned i=0;i<4;++i){const auto expected=std::array<int,4>{{result.x0,result.x1,result.y0,result.y1}}[i],actual=s::rc::pointer(reg(EReg(Reg_X0+i)));++checked;if(expected!=actual){std::cerr<<"data scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(unsigned i=0;i<2;++i){const auto expected=i?result.b:result.a,actual=acc(i?Reg_B:Reg_A);++checked;if(expected!=actual){std::cerr<<"accumulator scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(auto area:{cm::Area::x,cm::Area::y,cm::Area::p})for(unsigned at=0;at<(area==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++at){
            if(area==cm::Area::p&&at>=0x1ef0&&at<=0x1ef2)continue;
            const auto expected=native.read(area,at);const auto actual=s::rc::pointer(original.get(area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P,at));++checked;
            if(!expected||*expected!=actual){std::cerr<<"memory scene="<<scene<<" area="<<unsigned(area)<<" address="<<std::hex<<at<<" native="<<(expected?*expected:0)<<" original="<<actual<<'\n';return 1;}
        }
        if(peripherals.read(c::Space::x,0xffff8f)!=s::rc::pointer(px.read(0xffff8f,Instruction(0)))){std::cerr<<"peripheral scene="<<scene<<" tick="<<tick<<" entry="<<std::hex<<unsigned(entry)<<" native="<<*peripherals.read(c::Space::x,0xffff8f)<<" original="<<s::rc::pointer(px.read(0xffff8f,Instruction(0)))<<" stores="<<std::dec<<writes->size()<<"\n";throw std::runtime_error("peripheral mismatch");}++checked;
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);
        if(reg(Reg_SP)!=(0u)||unsigned(stackCount.var)!=(0u)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    if(!vectorWrites||!controlWrites||!unchanged||!transportVisits)throw std::runtime_error("missing timing controls");
    std::cout<<"PASS native selected LFO timing scenes=1008 retainedVisits="<<visits<<" vectorWrites="<<vectorWrites<<" controlWrites="<<controlWrites<<" unchanged="<<unchanged<<" transportVisits="<<transportVisits<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independently retained physical RAM/I-O and complete State, live code patching, actual curves and transport/nontransport paths; no ordinary playback or timing claim\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}return 0;}
