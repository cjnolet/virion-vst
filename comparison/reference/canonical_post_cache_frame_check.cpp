#include <virion/ti2_canonical_post_cache_frame.hpp>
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
namespace frame=virion::ti2::canonical_post_cache_frame;
namespace cache=virion::ti2::canonical_cache_service;
namespace supervisor=virion::ti2::canonical_program_supervisor;
namespace mem=virion::ti2::canonical_memory;
namespace bus=virion::ti2::canonical_bus;
namespace startup=virion::ti2::canonical_startup;
namespace resource=virion::ti2::resource_completion;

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
        auto scratch=std::make_unique<cache::Scratch>();
        auto stepResult=std::make_unique<cache::Result>();
        bus::Peripherals peripherals;
        const bus::ReadView read{&native,&peripherals};
        std::mt19937 random(53859);
        std::uint64_t checks=0;
        unsigned visits=0,swaps=0,extra=0,retained=0,maxStores=0;
        std::array<unsigned,3> exits{};
        for(unsigned scene=0;scene<96;++scene){
            resource::State manager;
            manager.configured=true;
            manager.heap={native.initializedSpan(mem::Area::x,0x90000,0x20000),0x90000,0x20000};
            manager.free.base=0x53983;manager.free.end=0x53985;manager.free.limit=0x53b03;
            manager.free.total=0x10000;manager.free.entries[0]={0xa0000,0x10000};
            journal->clear();
            if(!virion::ti2::canonical_resources::stageManager(manager,*journal))return 2;
            for(unsigned i=0;i<journal->size();++i)x(journal->at(i)->address,journal->at(i)->value);
            y(0x4d,0);y(0x4c,-1);
            x(0x5524a,0);y(0x55247,0x4a000);x(0x55249,scene%3==0?0x700001:0);
            y(0x5fbd1,scene%4?8:1);y(0x5fba8,0);y(0x5fba9,scene%3==2?0x5ff2e:0);
            for(unsigned i=0;i<=100;++i)x(0x5ff2c+2*i,0);

            constexpr unsigned old=0x70000,newer=0x70200,work=0x75000;
            for(unsigned at=0x1f38;at<0x1f8c;++at)x(at,0);
            const int state=std::array<int,4>{{0x20000,0x50000,0x60000,0x80000}}[scene%4];
            x(0x1f3b,state);x(0x1f39,0);x(0x1f6f,scene%5?0:1);
            x(0x1f45,work);x(0x1f64,0x71000);x(0x71000,0xe1e);x(0x1f6a,0x72000);x(0x72000,0xe85);
            x(0x1f67,0x73000);x(0x1f68,1);x(0x73000,0xf60);
            x(0x1f5b,scene%11?0x10000:0x400001);x(0x1f57,0);
            for(unsigned i=0;i<0x15;++i)x(work+i,0);
            x(work,old);x(work+7,0x20000);x(work+8,0x20000);x(work+0x11,0x73000);
            x(0x54131,old);x(0x54132,old);x(0x54133,old);
            for(unsigned i=0;i<0x3f;++i){const int value=*read(frame::Space::x,0x1f38+i);x(old+i,value);x(newer+i,value);}
            x(old+1,newer);x(0x1f39,newer);x(newer+1,0);
            x(6,0);x(old+6,2);x(0x1f3e,2);x(newer+6,20);
            x(0x1f50,0x1000);x(0x1f51,0x1600);x(newer+0x18,0x78000);x(newer+0x19,0x78600);
            x(0x5cc3e,scene&1?old:0);x(0x5cc40,0x77000);x(0x5cc41,0x77600);
            x(0x55248,scene&4?0x400000:0x3fffff);
            for(unsigned i=0;i<0xc04;++i)y(0x1000+i,word(random()));
            for(unsigned i=0;i<0x1c04;++i)x(0x77000+i,word(random()));
            x(0x545fb,std::array<int,5>{{-1,0,old,0x1f38,newer}}[scene%5]);x(0x545fc,word(random()));x(0x545fd,0);
            x(0x54147,1);x(0x5412d,17);x(0x5412e,0);x(0x54144,scene%7?0:1);x(0x548de,0);
            x(0x54a2f,0);x(0x54a2d,0);x(0x54ab3,0);x(0x54ab4,0);x(0x54ab5,1);
            x(0x548d4,0x100000);x(0x548d8,0);x(0x548d6,0x400000);
            x(0x5413a,0x100000);x(0x5413b,0x600);x(0x5413c,0x100000);x(0x54143,0);
            y(0x16,1);y(0x17,0x7fffff);y(0x28,64);y(0x29,6);y(0x2b,6);y(0x2a,64);y(0x53eba,0);
            x(0x49236,0);y(0x46a5d,1);y(0x46a5a,0);

            frame::Registers registers;
            registers.m.fill(0xffffff);
            for(unsigned i=0;i<8;++i){registers.r[i]=0x74000+(random()&255);registers.n[i]=random()&0xffffffu;}
            registers.r[7]=0x4a800;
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
                restore(registers);
                dsp.setPC(0x53859);
                const auto started=cache::begin(registers,0x300);
                if(!started)return 2;
                auto cursor=*started;
                for(unsigned n=0;cursor.phase!=cache::Phase::done;++n){
                    if(n>=128)return 2;
                    const auto step=cache::step(read,manager,cursor,registers.r[7],*scratch,*stepResult);
                    if(step!=cache::Status::applied){std::cerr<<"scene="<<scene<<" cache status="<<unsigned(step)<<'\n';return 1;}
                    if(stepResult->commands.size()||stepResult->plan.manager.dma.token()||
                       native.publish(stepResult->plan.writes)!=mem::Status::applied)return 2;
                    manager=stepResult->plan.manager;
                    cursor=stepResult->cursor;
                }
                unsigned steps=0,cacheExit=0;
                while(unsigned(dsp.getPC().var)!=0x5385b&&steps++<3000){
                    const unsigned prior=unsigned(dsp.getPC().var);
                    dsp.execInterpreter();
                    if(unsigned(dsp.getPC().var)==0x101)cacheExit=prior;
                }
                TReg5 sc;dsp.readReg(Reg_SC,sc);
                if(unsigned(dsp.getPC().var)!=0x5385b||reg(Reg_SP)||sc.var||dsp.hasPendingInterrupts())
                    throw std::runtime_error("actual cache return");
                if(cacheExit==0x5fbb0){
                    if(cursor.completion!=cache::Completion::budget)return 1;
                    ++exits[0];
                }else if(cacheExit==0x5fbb5||cacheExit==0x5fc32){
                    if(cursor.completion!=cache::Completion::idle)return 1;
                    ++exits[cacheExit==0x5fbb5?1:2];
                }else{
                    std::cerr<<"cache exit="<<std::hex<<cacheExit<<std::dec<<" scene="<<scene<<" visit="<<visit<<'\n';
                    return 1;
                }
                compareRegisters(cursor.registers,"cache");

                journal->clear();
                supervisor::Reject dependencies;
                const frame::ReturnStack stack;
                const auto result=frame::prepare(cursor,registers,read,*journal,dependencies,stack,0x103);
                if(!result){
                    std::cerr<<"scene="<<scene<<" visit="<<visit<<" endpoint="<<std::hex<<result.endpoint
                             <<" dependency="<<result.dependencyStatus<<std::dec<<'\n';
                    return 1;
                }
                if(result.continuation!=0x5385f||bus::publish(native,peripherals,*journal)!=bus::Status::applied)return 2;
                maxStores=std::max(maxStores,unsigned(journal->size()));
                const bool nativeSwap=journal->latest(0x5cc40).has_value();
                const bool nativeExtra=journal->latest(0x545fc).value_or(0)>0;
                steps=0;bool originalSwap=false,originalExtra=false,originalRetained=false;
                while(unsigned(dsp.getPC().var)!=result.continuation&&steps++<10000){
                    const unsigned pc=unsigned(dsp.getPC().var);
                    originalSwap|=pc==0x5cc92;originalExtra|=pc==0x5464c;originalRetained|=pc==0x54616;
                    dsp.execInterpreter();
                }
                dsp.readReg(Reg_SC,sc);
                if(unsigned(dsp.getPC().var)!=result.continuation||reg(Reg_SP)||sc.var||reg(Reg_LA)!=0x103||
                   reg(Reg_LC)||dsp.hasPendingInterrupts())throw std::runtime_error("original output entry context");
                if(originalSwap!=nativeSwap||originalExtra!=nativeExtra)throw std::runtime_error("work coverage mismatch");
                swaps+=originalSwap;extra+=originalExtra;retained+=originalRetained;
                compareRegisters(registers,"tail");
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
        for(const auto count:exits)if(!count)throw std::runtime_error("missing actual cache exit");
        if(!swaps||!extra||!retained)throw std::runtime_error("missing original retained work or swaps");
        std::cout<<"PASS genuine cache return and native P5385B to P5385F; visits="<<visits
                 <<" budget="<<exits[0]<<" idle="<<exits[1]<<" empty_scan="<<exits[2]
                 <<" buffer_swaps="<<swaps<<" retained="<<retained<<" extra="<<extra<<" max_stores="<<maxStores
                 <<" exact_checks="<<checks<<" max_error=0\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
