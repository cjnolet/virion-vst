#include <virion/ti2_canonical_tempo_frame.hpp>
#include "dsp56kEmu/dsp.h"

#include <array>
#include <fstream>
#include <iostream>
#include <map>
#include <memory>
#include <random>
#include <stdexcept>

using namespace dsp56k;
namespace tempo=virion::ti2::canonical_tempo_frame;
static_assert(!g_useJIT,"Use matching FORCE_INTERPRETER archives");

int main(int argc,char** argv){
    try{
        if(argc!=2)return 2;
        DefaultMemoryValidator validator;
        PeripheralsNop px,py;
        Memory memory(validator,0x100000,0x100000,0x20000);
        auto cpu=std::make_unique<DSP>(memory,&px,&py);
        auto& original=*cpu;
        std::ifstream input(argv[1]);
        unsigned area,address,value;
        while(input>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
        if(!input.eof()||!memory.get(MemArea_P,tempo::entry))return 2;

        const auto wr=[&](EReg which,unsigned word){
            if(!original.writeReg(which,TReg24(word&0xffffffu)))throw std::runtime_error("register write");
        };
        const auto reg=[&](EReg which){
            TReg24 word;
            if(!original.readReg(which,word))throw std::runtime_error("register read");
            return unsigned(word.var);
        };
        const auto acc=[&](EReg which){
            TReg56 word;
            if(!original.readReg(which,word))throw std::runtime_error("accumulator read");
            return dsp_lab::sign_extend(std::uint64_t(word.var)&0xffffffffffffffULL,56);
        };
        std::mt19937 rng(0x53ed0);
        std::array<unsigned,4> paths{};
        unsigned compares=0,limited=0,pulses=0,quiet=0;
        for(unsigned scene=0;scene<448;++scene){
            const unsigned family=scene%4;
            const bool extreme=scene>=384;
            const int nominal=extreme?0x700000:0x10000+int(rng()%0x50000);
            std::map<unsigned,int> words{{0x53ec1,family==1?nominal+0x20000:nominal-int(rng()%0x10000)},
                {0x53ec2,int(rng()%0x10000)},{0x53ec3,nominal-0x8000},{0x53ebd,int(rng()%0x200)},
                {0x53ebf,nominal},{0x53ecc,family==0?0x101:family==3?0x53f1a:0x53f00},
                {0x53eb5,int(rng()%0x80)},{0x53eb7,int(rng()%0x80)},
                {0x53eb6,int(rng()%0x200000)-0x100000},{0x53eb8,int(rng()%0x200000)-0x100000},
                {0x53ebb,scene&1?0x7fffff:int(rng()%0x10000)},{0x16,1},
                {0x5586b,0x200+int(rng()%0x200)},{0x48574,scene&1?-128:0x100}};
            for(const auto& word:words)memory.set(MemArea_Y,word.first,unsigned(word.second)&0xffffffu);
            const auto read=[&](tempo::Space space,unsigned at)->std::optional<int>{
                const auto it=words.find(at);
                return space==tempo::Space::y&&it!=words.end()?std::optional<int>{it->second}:std::nullopt;
            };
            dsp_lab::runtime::FixedWriteJournal<int,unsigned,32> writes;
            tempo::Cursor cursor;
            auto& r=cursor.registers;
            r.m.fill(0xffffffu);
            for(unsigned i=0;i<8;++i){
                r.r[i]=rng()&0xffffffu;
                r.n[i]=rng()&0xffffffu;
                wr(EReg(Reg_R0+i),r.r[i]);wr(EReg(Reg_M0+i),r.m[i]);wr(EReg(Reg_N0+i),r.n[i]);
            }
            r.a=0;r.b=0;r.x0=0;r.x1=0;r.y0=0;r.y1=0;
            for(const auto which:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1})wr(which,0);
            original.writeReg(Reg_A,TReg56(0));original.writeReg(Reg_B,TReg56(0));
            cursor.status=0x300u|(scene&0xffu);
            wr(Reg_SR,cursor.status);wr(Reg_SP,0);wr(Reg_LA,0x103);wr(Reg_LC,0);
            original.writeReg(Reg_SC,TReg5(0));
            original.setPC(tempo::entry);
            cursor.counters={original.getInstructionCounter(),original.getCycles(),true,false};
            bool repeat=false,reset=false,noClock=false;
            const auto compareSpan=[&](unsigned terminal){
                for(unsigned step=0;cursor.pc!=terminal&&step<100;++step){
                    const auto pc=cursor.pc;
                    const auto require=[&](const char* label,auto actual,auto expected){
                        if(actual!=expected){
                            std::cerr<<"scene="<<scene<<" pc="<<std::hex<<pc<<' '<<label
                                     <<" native="<<actual<<" original="<<expected<<std::dec<<'\n';
                            throw std::runtime_error("tempo comparison mismatch");
                        }
                        ++compares;
                    };
                    repeat|=pc==0x53f32; reset|=pc==0x53f0b; noClock|=pc==0x101;
                    const auto before=writes.size();
                    // Clear L immediately before a directed high-rate transfer,
                    // so this case measures its own limiting instead of an older flag.
                    if(extreme&&pc==0x53ee0){
                        cursor.status&=~0x40u;
                        wr(Reg_SR,cursor.status);
                    }
                    const auto admission=tempo::step(cursor,read,writes,true);
                    if(admission!=tempo::Status::applied&&admission!=tempo::Status::complete)
                        throw std::runtime_error("native tempo step rejected");
                    original.execInterpreter();
                    require("PC",cursor.pc,unsigned(original.getPC().var));
                    require("SR",cursor.status,reg(Reg_SR));
                    require("SP",cursor.returns.size,reg(Reg_SP));
                    require("SSH",cursor.returns.top[0],reg(Reg_SSH));
                    require("SSL",cursor.tempoStatus.value_or(cursor.outerStatus.value_or(0)),reg(Reg_SSL));
                    require("retired",cursor.counters.instructions,original.getInstructionCounter());
                    require("cycles",cursor.counters.cycles,original.getCycles());
                    require("X0",unsigned(r.x0)&0xffffff,reg(Reg_X0));require("X1",unsigned(r.x1)&0xffffff,reg(Reg_X1));
                    require("Y0",unsigned(r.y0)&0xffffff,reg(Reg_Y0));require("Y1",unsigned(r.y1)&0xffffff,reg(Reg_Y1));
                    require("A",r.a,acc(Reg_A));require("B",r.b,acc(Reg_B));
                    if(extreme&&pc==0x53ee0&&(cursor.status&0x40u))++limited;
                    for(unsigned i=0;i<8;++i){
                        require("R",r.r[i],reg(EReg(Reg_R0+i)));require("N",r.n[i],reg(EReg(Reg_N0+i)));
                        require("M",r.m[i],reg(EReg(Reg_M0+i)));
                    }
                    for(unsigned i=before;i<writes.size();++i){
                        const auto& word=*writes.at(i);
                        const auto writeArea=word.address==0xb54?MemArea_X:MemArea_Y;
                        require("RAM",unsigned(word.value)&0xffffff,memory.get(writeArea,word.address&0xffffff));
                    }
                }
                return cursor.pc==terminal&&!original.hasPendingInterrupts();
            };
            if(!compareSpan(tempo::terminal)||noClock!=(family==0)||reset!=(family==1)||repeat!=(family>=2))return 2;
            ++paths[family];
            // Alternate the retained running tempo with a stationary pulse
            // control at the same history coordinate. The pulse owns these
            // RAM inputs independently of P5311C's data-register clobbers.
            if(!(scene&1))for(const auto at:{0x53eb7u,0x53eb8u,0x53ec0u,0x48574u}){
                memory.set(MemArea_Y,at,0);
                if(!writes.stage(virion::ti2::wave_cache::key(tempo::Space::y,at),0))return 2;
            }
            original.setPC(tempo::pulseEntry);
            cursor.pc=tempo::pulseEntry;
            if(!compareSpan(tempo::pulseTerminal))return 2;
            const auto output=writes.latest(0xb54);
            if(output==1)++pulses;
            else if(output==0)++quiet;
            else{
                std::cerr<<"missing or invalid pulse output in scene "<<scene<<'\n';
                return 2;
            }
        }
        if(!limited||!pulses||!quiet){
            std::cerr<<"tempo control coverage limited="<<limited<<" pulses="<<pulses<<" quiet="<<quiet<<'\n';
            return 2;
        }
        std::cout<<"PASS tempo selector retirements; literal_return="<<paths[0]
                 <<" reset="<<paths[1]<<" first_smooth="<<paths[2]<<" continued_smooth="<<paths[3]
                 <<" limited_transfers="<<limited<<" pulses="<<pulses<<" quiet="<<quiet
                 <<" exact_checks="<<compares<<'\n';
        return 0;
    }catch(const std::exception& error){
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
