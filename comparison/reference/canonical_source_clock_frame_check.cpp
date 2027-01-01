#include <virion/ti2_canonical_source_clock_frame.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include "dsp56kEmu/dsp.h"

#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <utility>
#include <vector>

using namespace dsp56k;
namespace clock_frame=virion::ti2::canonical_source_clock_frame;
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
        mem::Owner native;
        const auto bank=[](unsigned area){return area==0?mem::Area::p:area==1?mem::Area::x:mem::Area::y;};
        const auto word=[](unsigned raw){return startup::rc::pointer(raw&0xffffffu);};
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
            original.set(area==mem::Area::x?MemArea_X:area==mem::Area::y?MemArea_Y:MemArea_P,
                         address,unsigned(value)&0xffffffu);
            if(native.write(area,address,value)!=mem::Status::applied)throw std::runtime_error("fixture");
        };
        const auto x=[&](unsigned at,int value){fixture(mem::Area::x,at,value);};
        const auto y=[&](unsigned at,int value){fixture(mem::Area::y,at,value);};
        const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
        const auto reg=[&](EReg which){TReg24 value;dsp.readReg(which,value);return unsigned(value.var);};
        const auto acc=[&](EReg which){TReg56 value;dsp.readReg(which,value);return dsp_lab::sign_extend(std::uint64_t(value.var)&0xffffffffffffffULL,56);};
        auto journal=std::make_unique<clock_frame::Journal>();
        bus::Peripherals peripherals;
        constexpr std::array<unsigned,6> entries{{0x5f236,0x53105,0x53c6f,0x5586e,0x529fd,0xd8f}};
        std::array<unsigned,6> hits{};
        std::mt19937 random(53840);
        std::uint64_t checks=0,draws=0;
        unsigned visits=0,received=0,transmitted=0,largestJournal=0;

        // Observe the active instructions from the untouched loader image.
        // The caller stub establishes a real older return word for depth one.
        if(native.read(mem::Area::p,0x5f54d)!=0xc||native.read(mem::Area::p,0x101)!=0xc||
           peripherals.prepareActual(nullptr,0)!=bus::Status::applied)
            throw std::runtime_error("quiet input callback or shared return differs from the original RTS");
        fixture(mem::Area::p,0x1ef0,word(0xbf080));
        fixture(mem::Area::p,0x1ef1,0x53840);
        x(0x5f158,0);
        const bus::ReadView inputRead{&native,&peripherals};
        constexpr std::array<std::pair<unsigned,unsigned>,13> inputSteps{{
            {0x53840,4},{0x5f236,3},{0x5f238,3},{0x5f23a,1},{0x5f23b,1},
            {0x5f23c,1},{0x5f23d,3},{0x5f23f,4},{0x5f54d,3},{0x5f241,3},
            {0x5f243,1},{0x5f244,4},{0x101,3}}};
        unsigned timedInputs=0;
        std::uint64_t inputChecks=0;
        for(const unsigned depth:{0u,1u})for(const unsigned flags:{0u,0x47u,0xcfu})
        for(const int countdown:{-0x800000,-1,0,0x260,0x261,0x262,0x500,0x7fffff}){
            x(0x5f22f,countdown);
            const unsigned status=flags|(depth?0u:0x300u);
            wr(Reg_OMR,0x204080);wr(Reg_SR,status);wr(Reg_SP,0);
            if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            wr(Reg_LA,0x103);wr(Reg_LC,7);
            clock_frame::Registers state;
            for(unsigned i=0;i<8;++i){
                state.r[i]=0x4000+i*17;state.m[i]=0xffffff;state.n[i]=i+3;
                wr(EReg(Reg_R0+i),state.r[i]);wr(EReg(Reg_M0+i),state.m[i]);wr(EReg(Reg_N0+i),state.n[i]);
            }
            state.x0=0x238;state.x1=-0x652;state.y0=-0x579;state.y1=0x904;
            state.a=-0x123456;state.b=0x16384;
            wr(Reg_X0,unsigned(state.x0));wr(Reg_X1,unsigned(state.x1));
            wr(Reg_Y0,unsigned(state.y0));wr(Reg_Y1,unsigned(state.y1));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(state.a)&0xffffffffffffffULL));
            dsp.writeReg(Reg_B,TReg56(std::uint64_t(state.b)&0xffffffffffffffULL));
            dsp.setPC(depth?0x1ef0:0x53840);
            if(depth)dsp.execInterpreter();
            const unsigned savedTop=reg(Reg_SSH);
            const auto started=dsp.getInstructionCounter(),cycles=dsp.getCycles();
            px.resetDelayCycles(started,inputSteps.size());
            if(reg(Reg_SR)!=status||static_cast<unsigned>(dsp.getPC().var)!=0x53840||dsp.hasPendingInterrupts())
                throw std::runtime_error("original quiet input caller");
            journal->clear();
            const auto result=clock_frame::stepQuietInput(state,inputRead,*journal,{status,depth,true},
                {px.getTargetClock()-started,true,false});
            if(!result||journal->size()!=1||bus::publish(native,peripherals,*journal)!=bus::Status::applied)
                throw std::runtime_error("native quiet input rejected the supported call");
            for(const auto& instruction:inputSteps){
                const auto beforeInstruction=dsp.getInstructionCounter(),beforeCycle=dsp.getCycles();
                if(unsigned(dsp.getPC().var)!=instruction.first||dsp.hasPendingInterrupts()||
                   px.getTargetClock()!=started+inputSteps.size()||beforeInstruction>=px.getTargetClock())
                    throw std::runtime_error("original quiet input instruction boundary");
                dsp.execInterpreter();
                if(dsp.getInstructionCounter()!=beforeInstruction+1||dsp.getCycles()!=beforeCycle+instruction.second)
                    throw std::runtime_error("original quiet input instruction timing");
            }
            TReg5 actualDepth;
            if(!dsp.readReg(Reg_SC,actualDepth)||unsigned(actualDepth.var)!=depth||reg(Reg_SP)!=depth||
               reg(Reg_SSH)!=savedTop||reg(Reg_LA)!=0x103||reg(Reg_LC)!=7||reg(Reg_SR)!=result.status||
               unsigned(dsp.getPC().var)!=result.timing.continuation||
               dsp.getInstructionCounter()-started!=result.timing.instructions||dsp.getCycles()-cycles!=result.timing.cycles){
                std::cerr<<"quiet input countdown="<<countdown<<" original SR="<<std::hex<<reg(Reg_SR)
                         <<" native SR="<<result.status<<std::dec<<'\n';
                throw std::runtime_error("quiet input return context differs");
            }
            for(unsigned i=0;i<8;++i){
                if(reg(EReg(Reg_R0+i))!=state.r[i]||reg(EReg(Reg_N0+i))!=state.n[i]||reg(EReg(Reg_M0+i))!=state.m[i])
                    throw std::runtime_error("quiet input address registers differ");
            }
            if(word(reg(Reg_X0))!=state.x0||word(reg(Reg_X1))!=state.x1||word(reg(Reg_Y0))!=state.y0||
               word(reg(Reg_Y1))!=state.y1||acc(Reg_A)!=state.a||acc(Reg_B)!=state.b)
                throw std::runtime_error("quiet input data registers differ");
            for(unsigned area=0;area<3;++area)for(unsigned at=0;at<mem::Owner::end;++at){
                if(area!=1&&at>=mem::Owner::externalBegin)continue;
                if(native.read(bank(area),at)!=word(original.get(EMemArea(area),at)))
                    throw std::runtime_error("quiet input physical memory differs");
                ++inputChecks;
            }
            ++timedInputs;
        }
        px.resetDelayCycles(dsp.getInstructionCounter(),0);
        std::cout<<"PASS original quiet input through P53842 cases="<<timedInputs
                 <<" instructions_per_call=13 model_cycles_per_call=34 exact_image_words="<<inputChecks<<'\n';

        for(unsigned fixtureIndex=0;fixtureIndex<96;++fixtureIndex){
            // Cold/default and edge shared pairs. The next three visits use
            // each side's own retained state and original clock service.
            y(0x4a,fixtureIndex==0?0x400000:word(random()));
            y(0x4b,fixtureIndex==0?0x400000:word(random()));
            y(0x16,1);
            for(unsigned at:{0x53eb7u,0x53eb8u,0x53eb5u,0x53eb6u,0x48574u,0x48573u,0xb57u})y(at,0);
            x(0xb57,0);x(0x53eba,0);
            y(0x53ebf,0x30000+int(fixtureIndex%11)*0x1000);
            y(0x53ebb,int(fixtureIndex%17));
            y(0x53ecc,fixtureIndex%4?0x101:0x53f00);
            y(0x53ec1,0);y(0x53ec2,0);y(0x53ec3,0);y(0x53ebd,0x12345);
            y(0x53eba,0);y(0x53eb2,1);y(0x53ec4,0);
            x(0x48572,fixtureIndex%2?0:0x140000);
            x(0x29,0x4cc00);x(0x480c9,0);

            x(0x5f158,0);x(0x5f22f,int(fixtureIndex%6)*0x100);
            x(0x48293,0);y(0x4a00b,fixtureIndex%4?0:word(0xedc987));
            x(0x53c5c,0);x(0x53c5d,0);x(0x55247,0x4a000);
            y(0x4a01b,0);

            x(0x5413b,0x1c0+int(fixtureIndex%18)*0x040);y(0x2a,0x200);
            x(0x5586b,0x300+int(fixtureIndex%11));x(0x5595e,0x101);x(0x5412e,fixtureIndex%3);
            x(0x55865,0x10000+int(fixtureIndex%16)*1024);
            x(0x55867,0);x(0x55868,int(fixtureIndex%2)*0x7fff);
            x(0x483d7,0);

            x(0x48157,0);x(0x55866,0);x(0x5586a,0);
            x(0x482be,0);x(0x482bf,0);x(0x482c0,0x101);x(0x482c2,0x522be);
            x(0x482c8,0);x(0x482c9,0);x(0x482e2,0);
            x(0x25,fixtureIndex%3?0x4ca80:0x4ca81);x(0x26,0x4ca80);
            x(0x4ca80,word(0xfe0000));
            x(0x27,0x4c400);x(0x28,0x4c400);

            px.write(0xffffc2,0x40);
            const bus::Seed peripheral{clock_frame::Space::x,0xffffc2,word(px.read(0xffffc2,Instruction(0)))};
            if(peripherals.prepareActual(&peripheral,1)!=bus::Status::applied)return 2;
            const bus::ReadView read{&native,&peripherals};

            clock_frame::Registers state;
            state.m.fill(0xffffff);
            state.r[7]=0x4a800;
            for(unsigned visit=0;visit<3;++visit){
                const auto start=state;
                const int oldA=*read(clock_frame::Space::y,0x4a);
                const int oldB=*read(clock_frame::Space::y,0x4b);
                const auto oldRx=read(clock_frame::Space::x,0x26),oldTx=read(clock_frame::Space::x,0x29);
                journal->clear();
                const auto result=clock_frame::prepare(state,read,*journal);
                if(!result){
                    std::cerr<<"native fixture="<<fixtureIndex<<" visit="<<visit<<" endpoint="
                             <<std::hex<<result.endpoint<<" dependency="<<result.dependencyStatus<<std::dec<<"\n";
                    return 1;
                }
                if(result.continuation!=0x5630a||bus::publish(native,peripherals,*journal)!=bus::Status::applied)return 2;
                largestJournal=std::max(largestJournal,unsigned(journal->size()));
                const auto newA=read(clock_frame::Space::y,0x4a),newB=read(clock_frame::Space::y,0x4b);
                if(!newA||!newB||(*newA==oldA&&*newB==oldB))throw std::runtime_error("random pair did not advance");
                if(read(clock_frame::Space::x,0x26)!=oldRx)++received;
                if(read(clock_frame::Space::x,0x29)!=oldTx)++transmitted;

                wr(Reg_OMR,0x204080);wr(Reg_SR,0x300);wr(Reg_SP,0);
                if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
                wr(Reg_LA,0x103);wr(Reg_LC,0);
                for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),start.r[i]);wr(EReg(Reg_M0+i),start.m[i]);wr(EReg(Reg_N0+i),start.n[i]);}
                wr(Reg_X0,unsigned(start.x0));wr(Reg_X1,unsigned(start.x1));wr(Reg_Y0,unsigned(start.y0));wr(Reg_Y1,unsigned(start.y1));
                dsp.writeReg(Reg_A,TReg56(std::uint64_t(start.a)&0xffffffffffffffULL));
                dsp.writeReg(Reg_B,TReg56(std::uint64_t(start.b)&0xffffffffffffffULL));
                dsp.setPC(0x53840);
                unsigned steps=0,randomCalls=0;
                constexpr unsigned beforeGlobalCall=0x5384b;
                while(unsigned(dsp.getPC().var)!=beforeGlobalCall&&steps++<10000){
                    const unsigned pc=unsigned(dsp.getPC().var);
                    for(unsigned i=0;i<entries.size();++i)hits[i]+=pc==entries[i];
                    if(pc==0x53111)++randomCalls;
                    if(pc==0x53844){
                        const auto atClockA=word(original.get(MemArea_Y,0x4a));
                        const auto atClockB=word(original.get(MemArea_Y,0x4b));
                        if(atClockA!=*newA||atClockB!=*newB)throw std::runtime_error("random pair before global controls differs");
                    }
                    dsp.execInterpreter();
                }
                if(unsigned(dsp.getPC().var)!=beforeGlobalCall){
                    std::cerr<<"original watchdog fixture="<<fixtureIndex<<" PC="<<std::hex<<dsp.getPC().var<<"\n";
                    return 1;
                }
                TReg5 sc;dsp.readReg(Reg_SC,sc);
                if(reg(Reg_SP)||sc.var||reg(Reg_LA)!=0x103||reg(Reg_LC)||randomCalls!=1){
                    std::cerr<<"fixture="<<fixtureIndex<<" visit="<<visit<<" SP="<<reg(Reg_SP)<<" SC="<<unsigned(sc.var)
                             <<" LA="<<std::hex<<reg(Reg_LA)<<" LC="<<reg(Reg_LC)<<std::dec<<" draws="<<randomCalls<<"\n";
                    throw std::runtime_error("original call/loop/random frontier");
                }
                draws+=randomCalls;
                for(unsigned area=0;area<3;++area)for(unsigned at=0;at<mem::Owner::end;++at){
                    if(area!=1&&at>=mem::Owner::externalBegin)continue;
                    const auto actual=word(original.get(EMemArea(area),at));
                    if(native.read(bank(area),at)!=actual){
                        std::cerr<<"fixture="<<fixtureIndex<<" visit="<<visit<<" area="<<area<<" at="<<std::hex<<at
                                 <<" native="<<native.read(bank(area),at).value_or(-1)<<" original="<<actual<<std::dec<<"\n";
                        return 1;
                    }
                    ++checks;
                }
                const auto require=[&](const char* name,unsigned index,auto actual,auto wanted){
                    if(actual!=wanted){
                        std::cerr<<"fixture="<<fixtureIndex<<" visit="<<visit<<" register "<<name<<index
                                 <<" original="<<std::hex<<actual<<" native="<<wanted<<std::dec<<"\n";
                        throw std::runtime_error("register mismatch");
                    }
                    ++checks;
                };
                for(unsigned i=0;i<8;++i){
                    require("R",i,reg(EReg(Reg_R0+i)),state.r[i]);
                    require("M",i,reg(EReg(Reg_M0+i)),state.m[i]);
                    require("N",i,reg(EReg(Reg_N0+i)),state.n[i]);
                }
                require("X",0,word(reg(Reg_X0)),state.x0);require("X",1,word(reg(Reg_X1)),state.x1);
                require("Y",0,word(reg(Reg_Y0)),state.y0);require("Y",1,word(reg(Reg_Y1)),state.y1);
                require("A",0,acc(Reg_A),state.a);require("B",0,acc(Reg_B),state.b);
                require("TX",0,word(px.read(0xffffc2,Instruction(0))),*read(clock_frame::Space::x,0xffffc2));
                ++visits;
            }
        }
        for(auto hit:hits)if(hit!=visits)throw std::runtime_error("direct call coverage");
        if(!received||!transmitted||draws!=visits)throw std::runtime_error("unexercised clock/queue state");
        std::cout<<"PASS original P53840 to pre-global P5384B with retained phase pair; visits="
                 <<visits<<" random_draws="<<draws<<" receive_visits="<<received
                 <<" transmit_visits="<<transmitted<<" max_stores="<<largestJournal
                 <<" exact_checks="<<checks<<" max_error=0\n";
        return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<"\n";return 1;}
}
