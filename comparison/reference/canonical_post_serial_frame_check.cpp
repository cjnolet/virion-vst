#include <virion/ti2_canonical_post_serial_frame.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include "dsp56kEmu/dsp.h"

#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>

using namespace dsp56k;
namespace frame=virion::ti2::canonical_post_serial_frame;
namespace serial=virion::ti2::canonical_serial_sync;
namespace mem=virion::ti2::canonical_memory;
namespace bus=virion::ti2::canonical_bus;
namespace startup=virion::ti2::canonical_startup;

static_assert(!g_useJIT,"Matching interpreter reference required");

int main(int argc,char** argv){
    try{
        if(argc!=2)return 2;
        DefaultMemoryValidator validator;
        Peripherals56367 py;
        Peripherals56362 px(&py);
        Memory original(validator,0x100000,0x100000,0x20000);
        auto cpu=std::make_unique<DSP>(original,&px,&py);
        auto& dsp=*cpu;
        const auto bank=[](unsigned area){return area==0?mem::Area::p:area==1?mem::Area::x:mem::Area::y;};
        const auto word=[](unsigned raw){return startup::rc::pointer(raw&0xffffffu);};
        mem::Owner native;
        {
            startup::Owner seedOwner;
            if(seedOwner.freshOsTirusAllocation()!=startup::Status::applied)return 2;
            std::vector<mem::Seed> seeds;
            std::ifstream input(argv[1]);
            unsigned area,address,value;
            while(input>>std::hex>>area>>address>>value){
                original.set(EMemArea(area),address,value);
                seeds.push_back({bank(area),address,word(value)});
            }
            if(!input.eof()||seedOwner.load(seeds.data(),seeds.size())!=startup::Status::applied)return 2;
            native=seedOwner.memory();
        }
        const auto fixture=[&](mem::Area area,unsigned address,int value){
            original.set(area==mem::Area::x?MemArea_X:MemArea_Y,address,unsigned(value)&0xffffffu);
            if(native.write(area,address,value)!=mem::Status::applied)throw std::runtime_error("fixture");
        };
        const auto x=[&](unsigned at,int value){fixture(mem::Area::x,at,value);};
        const auto y=[&](unsigned at,int value){fixture(mem::Area::y,at,value);};
        const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
        const auto reg=[&](EReg which){TReg24 value;dsp.readReg(which,value);return unsigned(value.var);};
        const auto acc=[&](EReg which){TReg56 value;dsp.readReg(which,value);return dsp_lab::sign_extend(std::uint64_t(value.var)&0xffffffffffffffULL,56);};
        const auto restore=[&](const frame::Registers& state){
            wr(Reg_OMR,0x204080);wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_LA,0x103);wr(Reg_LC,0);
            if(!dsp.writeReg(Reg_SC,TReg5(0)))throw std::runtime_error("stack reset");
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),state.r[i]);wr(EReg(Reg_M0+i),state.m[i]);wr(EReg(Reg_N0+i),state.n[i]);}
            wr(Reg_X0,unsigned(state.x0));wr(Reg_X1,unsigned(state.x1));wr(Reg_Y0,unsigned(state.y0));wr(Reg_Y1,unsigned(state.y1));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(state.a)&0xffffffffffffffULL));
            dsp.writeReg(Reg_B,TReg56(std::uint64_t(state.b)&0xffffffffffffffULL));
        };
        auto journal=std::make_unique<frame::Journal>();
        auto session=std::make_unique<serial::Session<frame::Journal>>();
        bus::Peripherals peripherals;
        const bus::ReadView read{&native,&peripherals};
        constexpr std::array<unsigned,7> entries{{0x5ce77,0x54ba5,0x55a4d,0x548ea,0x54149,0x54ae2,0x519b2}};
        std::array<unsigned,7> hits{};
        std::mt19937 random(5384);
        std::uint64_t checks=0;
        unsigned visits=0,serialStores=0,bridgeStores=0,settled=0,loadDelays=0,grown=0;
        for(unsigned scene=0;scene<96;++scene){
            // The actual serial call traverses its MIDI, expired-count and
            // positive-count return paths in the original. No IRQ or PLL
            // change is needed for these declared original serial contexts.
            x(0x482be,scene%3==0?1:0);x(0x482bf,0);
            y(0x52059,scene%3==1?-1:7+int(scene%9));
            x(0x1fae,int(scene%6)*48);x(0x1fab,scene%2?1:0);
            x(0x1fac,0x12000+int(scene%4));x(0x5ce76,scene%5?0x12000+int(scene%4):0);
            y(0x5ce75,int(scene%26));

            x(0x559fa,0);x(0x54131,scene&2?0x79000:0);x(0x54133,0);
            x(0x79001,0);x(0x7902a,0x79800);x(0x79800,0x79800);
            x(0x79802,0x30);x(0x79803,0x79000);x(0x79804,0x70000);x(0x79805,0x75000);
            x(0x79806,0x2400);x(0x79807,int(scene%17));x(0x79808,0x519b2);x(0x79030,0);

            const int measured=std::array<int,8>{{0,1,0x200000,0x2fffff,0x300000,0x400000,0x700000,0x7fffff}}[scene%8];
            x(0x55248,measured);x(0x545fc,scene%3?0:measured/2);
            for(unsigned at:{0x548ceu,0x548cfu,0x548d0u,0x548d1u,0x548d2u,0x548d3u,0x548d4u,
                             0x548d5u,0x548d6u,0x548d8u,0x548d9u,0x548dau,0x548dbu,0x545fbu,
                             0x54134u,0x5412eu,0x49236u})x(at,0);
            x(0x548cf,int(random()%0x600001));x(0x548d0,int(random()%0x480001));
            x(0x548d1,int(random()%0x200001));x(0x548d2,int(random()%0x400001));
            x(0x548d4,scene%2?0x300000:0x100000);x(0x548d8,scene%3?0:0x10000);
            x(0x548df,int(random()%0x800000));x(0x548e0,int(random()%0x800000));
            x(0x5413c,word(random()));x(0x54144,std::array<int,4>{{0,1,-0x10000,3}}[scene%4]);
            x(0x54143,0);x(0x54ab3,0);x(0x54ab4,2);x(0x54ab5,0);
            x(0x54a2f,0);x(0x54a2c,-1);x(0x54a2d,-1);x(0x545fd,0);
            y(0x28,64);y(0x29,6);y(0x2a,64);y(0x2b,6);y(0x16,1);y(0x17,0x7fffff);y(0x4a,word(random()));
            x(0x5524a,0);y(0x55247,0x4a000);x(0x55249,int(scene%4)*0x100000);
            frame::Registers state;
            state.m.fill(0xffffff);
            for(unsigned i=0;i<8;++i){state.r[i]=random()&0xffffffu;state.n[i]=random()&0xffffffu;}
            state.r[7]=0x4a800+scene;
            state.x0=word(random());state.x1=word(random());state.y0=word(random());state.y1=word(random());

            for(unsigned visit=0;visit<3;++visit){
                const auto compareRegisters=[&](const frame::Registers& expected,const char* boundary){
                    const auto require=[&](const char* name,unsigned index,auto actual,auto wanted){
                        if(actual!=wanted){
                            std::cerr<<"scene="<<scene<<" visit="<<visit<<" boundary="<<boundary<<" register "
                                     <<name<<index<<" original="<<std::hex<<actual<<" native="<<wanted<<std::dec<<'\n';
                            throw std::runtime_error("register mismatch");
                        }
                        ++checks;
                    };
                    for(unsigned i=0;i<8;++i){require("R",i,reg(EReg(Reg_R0+i)),expected.r[i]);
                        require("M",i,reg(EReg(Reg_M0+i)),expected.m[i]);require("N",i,reg(EReg(Reg_N0+i)),expected.n[i]);}
                    require("X",0,word(reg(Reg_X0)),expected.x0);require("X",1,word(reg(Reg_X1)),expected.x1);
                    require("Y",0,word(reg(Reg_Y0)),expected.y0);require("Y",1,word(reg(Reg_Y1)),expected.y1);
                    require("A",0,acc(Reg_A),expected.a);require("B",0,acc(Reg_B),expected.b);
                };

                restore(state);
                dsp.setPC(0x5384b);
                dsp.execInterpreter();
                if(unsigned(dsp.getPC().var)!=0x5630a||reg(Reg_SP)!=1||reg(Reg_SSH)!=0x5384d)
                    throw std::runtime_error("original global caller frame");
                // Supply pre-serial RAM from the same fixture to each side.
                // The previously qualified P5630A prefix is outside this test.
                dsp.setPC(0x5633f);
                unsigned steps=0;
                while(unsigned(dsp.getPC().var)!=0x5384d&&steps++<64)dsp.execInterpreter();
                TReg5 sc;dsp.readReg(Reg_SC,sc);
                if(unsigned(dsp.getPC().var)!=0x5384d||reg(Reg_SP)||sc.var||dsp.hasPendingInterrupts())
                    throw std::runtime_error("original serial return");

                journal->clear();
                if(session->begin(0x5206d,state,*journal,{})!=serial::Status::ready||!session->certifyThrough(32)||
                   session->resume(state,*journal,read,32)!=serial::Status::applied)
                    throw std::runtime_error("native serial return");
                compareRegisters(state,"serial");
                serialStores+=journal->size()!=0;
                const unsigned oldSize=journal->size();
                const auto result=frame::prepare(*session,state,read,*journal);
                if(!result){
                    std::cerr<<"scene="<<scene<<" visit="<<visit<<" endpoint="<<std::hex<<result.endpoint
                             <<" dependency="<<result.dependencyStatus<<std::dec<<'\n';
                    return 1;
                }
                if(result.continuation!=0xde0||bus::publish(native,peripherals,*journal)!=bus::Status::applied)return 2;
                bridgeStores=std::max(bridgeStores,unsigned(journal->size())-oldSize);
                settled+=journal->latest(0x79030).has_value();
                grown+=journal->latest(*bus::key(frame::Space::y,0x2b)).has_value();

                steps=0;unsigned actualDelay=0;
                while(unsigned(dsp.getPC().var)!=result.continuation&&steps++<10000){
                    const unsigned pc=unsigned(dsp.getPC().var);
                    for(unsigned i=0;i<entries.size();++i)hits[i]+=pc==entries[i];
                    const auto before=dsp.getInstructionCounter();
                    dsp.execInterpreter();
                    if(pc==0x548f7)actualDelay+=unsigned(dsp.getInstructionCounter()-before-1);
                }
                dsp.readReg(Reg_SC,sc);
                if(unsigned(dsp.getPC().var)!=result.continuation||reg(Reg_SP)||sc.var||reg(Reg_LA)!=0x103||
                   reg(Reg_LC)||dsp.hasPendingInterrupts())throw std::runtime_error("original voice entry context");
                if(result.load.delayNops!=actualDelay)throw std::runtime_error("original governor delay");
                loadDelays+=actualDelay!=0;
                compareRegisters(state,"voice");
                for(unsigned area=0;area<3;++area)for(unsigned at=0;at<(area==1?mem::Owner::end:mem::Owner::externalBegin);++at){
                    const auto actual=word(original.get(EMemArea(area),at));
                    const auto expected=native.read(bank(area),at);
                    if(expected!=actual){
                        std::cerr<<"scene="<<scene<<" visit="<<visit<<" area="<<area<<" at="<<std::hex<<at
                                 <<" native="<<expected.value_or(-1)<<" original="<<actual<<std::dec<<'\n';
                        return 1;
                    }
                    ++checks;
                }
                ++visits;
            }
        }
        for(unsigned i=0;i<6;++i)if(hits[i]!=visits)throw std::runtime_error("direct call coverage");
        if(!hits[6]||!settled||!grown||!loadDelays||!serialStores)throw std::runtime_error("inactive branch coverage");
        std::cout<<"PASS original P5384D to P0DE0 after genuine P5206D serial return; visits="<<visits
                 <<" serial_store_visits="<<serialStores<<" smoothing_visits="<<settled<<" growth_visits="<<grown
                 <<" governor_delay_visits="<<loadDelays<<" max_bridge_stores="<<bridgeStores
                 <<" exact_checks="<<checks<<" max_error=0\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
