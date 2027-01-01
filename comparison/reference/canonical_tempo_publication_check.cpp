#include <virion/ti2_canonical_tempo_publication.hpp>
#include "dsp56kEmu/dsp.h"

#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>

using namespace dsp56k;
namespace ti2=virion::ti2;
namespace publication=ti2::canonical_tempo_publication;

static_assert(!g_useJIT,"Matching interpreter reference required");

namespace {
using Word=ti2::canonical_clock::Word;
using Space=publication::Space;
using Journal=dsp_lab::runtime::FixedWriteJournal<Word,unsigned,8>;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

Word signedWord(unsigned raw) {
    return Word(dsp_lab::sign_extend(raw&0xffffffu,24));
}

unsigned stored(Word value) {return unsigned(value)&0xffffffu;}

constexpr std::array<std::pair<Space,unsigned>,5> outputs{{
    {Space::x,0xb56},{Space::y,0xb56},{Space::y,0xb54},{Space::x,0xb58},{Space::x,0x46d94}
}};

EMemArea bank(Space space) {return space==Space::x?MemArea_X:MemArea_Y;}

bool same(const publication::Registers& a,const publication::Registers& b) {
    return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&
           a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;
}
}

int main(int argc,char** argv) {
    try {
        if(argc!=2)return 2;
        DefaultMemoryValidator validator;
        Peripherals56367 peripheralY;
        Peripherals56362 peripheralX(&peripheralY);
        Memory memory(validator,0x100000,0x100000,0x20000);
        auto cpu=std::make_unique<DSP>(memory,&peripheralX,&peripheralY);
        auto& dsp=*cpu;
        std::ifstream seed(argv[1]);
        unsigned address,word;
        while(seed>>std::hex>>address>>word)memory.set(MemArea_P,address,word);
        check(seed.eof()&&memory.get(MemArea_P,0x50eeb)==0xc,"Missing original code seed");

        // Synthetic older stack marker, then use the real P53842 JSR to
        // establish the enclosing return to P53844 before entering P53107.
        memory.set(MemArea_P,0x1ef0,0xbf080);
        memory.set(MemArea_P,0x1ef1,0x53842);
        const auto wr=[&](EReg reg,unsigned value){check(dsp.writeReg(reg,TReg24(value&0xffffffu)),"Register write");};
        const auto reg=[&](EReg id){TReg24 value;check(dsp.readReg(id,value),"Register read");return unsigned(value.var);};
        const auto acc=[&](EReg id){TReg56 value;check(dsp.readReg(id,value),"Accumulator read");
            return dsp_lab::sign_extend(std::uint64_t(value.var)&0xffffffffffffffULL,56);};
        const auto read=[&](Space space,unsigned at)->std::optional<Word>{return signedWord(memory.get(bank(space),at));};
        const auto code=[&](unsigned at)->std::optional<Word>{return signedWord(memory.get(MemArea_P,at));};
        const auto y=[&](unsigned at,Word value){memory.set(MemArea_Y,at,stored(value));};
        const auto r56=[](std::int64_t value){return TReg56(std::uint64_t(value)&0xffffffffffffffULL);};

        unsigned visits=0,limited=0;
        constexpr std::array<Word,9> rates{{-0x800000,-0x400001,-0x400000,-1,0,1,0x3fffff,0x400000,0x7fffff}};
        for(const unsigned depth:{1u,2u})for(const unsigned flags:{0u,0x47u,0xcfu,0x354u})
        for(const Word rate:rates)for(const Word smooth:rates) {
            y(0x53eb7,rate);y(0x53eb8,smooth);y(0x53ec0,rate);y(0x53ec1,smooth);y(0x53eba,rate^smooth);
            for(const auto& [space,at]:outputs)memory.set(bank(space),at,0x2468ac);
            wr(Reg_OMR,0x204080);wr(Reg_SR,flags);wr(Reg_SP,0);
            check(dsp.writeReg(Reg_SC,TReg5(0)),"Stack reset");
            wr(Reg_LA,0x103);wr(Reg_LC,7);

            publication::Cursor cursor;
            auto& state=cursor.registers;
            for(unsigned i=0;i<8;++i){
                state.r[i]=0x4000+i*17;state.m[i]=0xffffff;state.n[i]=i+3;
                wr(EReg(Reg_R0+i),state.r[i]);wr(EReg(Reg_M0+i),state.m[i]);wr(EReg(Reg_N0+i),state.n[i]);
            }
            state.x0=0x238;state.x1=-0x652;state.y0=-0x579;state.y1=0x904;
            state.a=-0x123456;state.b=0x16384;
            wr(Reg_X0,stored(state.x0));wr(Reg_X1,stored(state.x1));
            wr(Reg_Y0,stored(state.y0));wr(Reg_Y1,stored(state.y1));
            check(dsp.writeReg(Reg_A,r56(state.a))&&dsp.writeReg(Reg_B,r56(state.b)),"Accumulator setup");

            dsp.setPC(depth==1?0x53842:0x1ef0);
            if(depth==2)dsp.execInterpreter();
            dsp.execInterpreter();
            check(unsigned(dsp.getPC().var)==0x53105&&reg(Reg_SSH)==0x53844,"Original enclosing JSR");
            dsp.setPC(publication::entry);
            cursor.status=reg(Reg_SR);cursor.returns.size=depth;cursor.returns.top[0]=reg(Reg_SSH);
            if(depth==2)cursor.returns.top[1]=0x1ef2;
            cursor.knownOriginalBody=true;
            const auto initial=cursor;
            const auto stackedStatus=reg(Reg_SSL);
            const auto start=dsp.getInstructionCounter(),cyclesBefore=dsp.getCycles();
            peripheralX.resetDelayCycles(start,128);

            Journal writes;
            const auto quiet=publication::BridgeInterval{publication::retiredInstructions,true,false};
            if(!visits){
                const auto reject=[&](publication::BridgeResult result,publication::BridgeStatus expected){
                    check(result.status==expected&&same(state,initial.registers)&&cursor.status==initial.status&&
                          cursor.pc==initial.pc&&cursor.returns.top==initial.returns.top&&
                          cursor.returns.size==initial.returns.size&&writes.size()==0,"Rejected call changed state");
                };
                reject(publication::stepQuiet(cursor,read,code,writes,{20,true,false}),publication::BridgeStatus::eventBoundary);
                reject(publication::stepQuiet(cursor,read,code,writes,{21,true,true}),publication::BridgeStatus::eventBoundary);
                reject(publication::stepQuiet(cursor,read,code,writes,{21,false,false}),publication::BridgeStatus::eventBoundary);
                const auto missingRts=[](unsigned)->std::optional<Word>{return {};};
                reject(publication::stepQuiet(cursor,read,missingRts,writes,quiet),publication::BridgeStatus::unknownTiming);
                const auto missingPhase=[&](Space s,unsigned at)->std::optional<Word>{
                    return s==Space::y&&at==0x53eb8 ? std::nullopt : read(s,at);
                };
                reject(publication::stepQuiet(cursor,missingPhase,code,writes,quiet),publication::BridgeStatus::body);
                dsp_lab::runtime::FixedWriteJournal<Word,unsigned,4> shortJournal;
                reject(publication::stepQuiet(cursor,read,code,shortJournal,quiet),publication::BridgeStatus::body);
                check(shortJournal.size()==0,"Write capacity did not roll back");
            }
            const auto result=publication::stepQuiet(cursor,read,code,writes,quiet);
            check(bool(result)&&writes.size()==outputs.size(),"Native publication rejected original context");
            for(unsigned step=0;unsigned(dsp.getPC().var)!=publication::continuation;++step){
                check(step<32&&!dsp.hasPendingInterrupts(),"Original publication control flow");
                dsp.execInterpreter();
            }
            if(dsp.getInstructionCounter()-start!=result.instructions||dsp.getCycles()-cyclesBefore!=result.cycles){
                std::cerr<<"Original instruction/cycle count "<<dsp.getInstructionCounter()-start<<' '
                         <<dsp.getCycles()-cyclesBefore<<" vs native "<<result.instructions<<' '<<result.cycles<<'\n';
                throw std::runtime_error("Publication timing");
            }
            TReg5 actualDepth;
            check(dsp.readReg(Reg_SC,actualDepth)&&unsigned(actualDepth.var)==depth&&reg(Reg_SP)==depth&&
                  reg(Reg_SSH)==cursor.returns.top[0]&&reg(Reg_SSL)==stackedStatus&&reg(Reg_LA)==0x103&&
                  reg(Reg_LC)==7&&cursor.returns.top==initial.returns.top&&cursor.returns.size==depth,
                  "Publication changed enclosing stack/loop");
            const auto originalStatus=reg(Reg_SR);
            if(originalStatus!=cursor.status){
                std::cerr<<"Publication CCR input="<<std::hex<<flags<<" rate="<<stored(rate)
                         <<" smooth="<<stored(smooth)<<" native="<<cursor.status<<" original="<<originalStatus<<'\n';
                throw std::runtime_error("Publication CCR");
            }
            check(cursor.pc==result.continuation&&cursor.pc==unsigned(dsp.getPC().var),"Publication continuation");
            for(unsigned i=0;i<8;++i)
                check(reg(EReg(Reg_R0+i))==state.r[i]&&reg(EReg(Reg_N0+i))==state.n[i]&&reg(EReg(Reg_M0+i))==state.m[i],
                      "Publication address registers");
            check(signedWord(reg(Reg_X0))==state.x0&&signedWord(reg(Reg_X1))==state.x1&&
                  signedWord(reg(Reg_Y0))==state.y0&&signedWord(reg(Reg_Y1))==state.y1&&
                  acc(Reg_A)==state.a&&acc(Reg_B)==state.b,"Publication data registers");
            for(unsigned i=0;i<outputs.size();++i){
                const auto [space,at]=outputs[i];
                const auto& actual=*writes.at(i);
                check(actual.address==ti2::canonical_bus::key(space,at)&&actual.value==*read(space,at),
                      "Publication write word/order");
            }
            if(!(flags&0x40)&&bool(cursor.status&0x40))++limited;
            ++visits;
        }
        check(visits==648&&limited>0,"Empty timing/limit cohort");
        std::cout<<"PASS original tempo publication: "<<visits<<" visits, "<<limited<<" new L latches, "
                 <<publication::retiredInstructions<<" instructions and "<<publication::modelCycles<<" cycles per visit\n";
        return 0;
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
