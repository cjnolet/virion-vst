#include "virion/ti2_chorus_multirate.hpp"
#include "allocation_probe.hpp"
#include <algorithm>
#include <cassert>
#include <iostream>
namespace n=virion::ti2::chorus_multirate;
static bool same(const n::State& a,const n::State& b){
    return a.unitY16==b.unitY16&&a.geometry==b.geometry&&a.prefixY27==b.prefixY27&&
        a.exponentY2D==b.exponentY2D&&a.framesY2E==b.framesY2E&&a.rateY43==b.rateY43&&
        a.periodY44==b.periodY44&&a.inverseY45==b.inverseY45&&a.saved==b.saved;
}
int main(){
    const n::Addressing linear{0xffffff,0xffffff,0xffffff};
    // Synthetic rows carry unique extra fields: no frame-policy substitution
    // can supply the complete seven-word geometry contract.
    const auto lookup=[](unsigned at)->std::optional<std::array<int,7>>{
        if(at<0x4f000||at>0x4f048||(at-0x4f000)%8)return {};
        const int e=int((at-0x4f000)/8),shift=std::max(1,e),frames=1<<shift;
        return std::array<int,7>{{shift,100+e,frames,200+e,300+e,frames/2,frames/2-1}};
    };
    n::State state;state.unitY16=1;state.geometry=*lookup(0x4f030);
    state.periodY44=100;state.inverseY45=102;state.rateY43=77;state.prefixY27=-3;state.saved.fill(913);
    const auto initial=state;
    assert(n::setup(state,1,linear,lookup)==n::Status::applied);
    assert(state.geometry==*lookup(0x4f028)&&state.framesY2E==32&&state.exponentY2D==5);
    assert(state.periodY44==200&&state.inverseY45==51&&state.rateY43==77+0xc0000);
    assert(state.saved[0]==1&&state.saved[1]==2&&state.saved[2]==32&&state.saved[3]==-3&&state.saved[4]==64&&state.saved[5]==-3&&state.saved[6]==6&&state.saved[7]==913&&state.saved[8]==77);
    assert(n::restore(state,linear,lookup)==n::Status::applied);
    assert(state.geometry==initial.geometry&&state.periodY44==100&&state.inverseY45==102&&state.rateY43==77&&state.framesY2E==64);
    auto fractional=initial;assert(n::setup(fractional,0x1ffff,linear,lookup)==n::Status::applied&&fractional.saved[0]==1);
    const auto before=state;
    const auto absent=[](unsigned)->std::optional<std::array<int,7>>{return {};};
    assert(n::setup(state,1,linear,absent)==n::Status::missingGeometry&&same(state,before));
    assert(n::setup(state,0xffff,linear,lookup)==n::Status::invalidInput&&same(state,before));
    assert(n::setup(state,1,{},lookup)==n::Status::unsupportedAddressing&&same(state,before));
    std::array<int,4096> memory{};const unsigned base=0x70000,port=base+32;
    const auto read=[&](unsigned at)->std::optional<int>{if(at<base||at>=base+memory.size())return {};return memory[at-base];};
    const auto writable=[&](unsigned at){return at>=base&&at<base+memory.size();};
    n::State sampleState;sampleState.saved[0]=1;sampleState.saved[1]=2;sampleState.saved[2]=4;sampleState.saved[4]=8;
    memory[32]=0;memory[33]=2;memory[34]=4;memory[35]=6;
    const auto original=memory;n::SamplerResult pending;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(n::sample(sampleState,{},port,port,linear,read,writable,pending)==n::Status::applied&&memory==original);
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&pending.writes.size()==8);
    for(std::size_t i=0;i<pending.writes.size();++i){const auto* w=pending.writes.at(i);memory[w->address-base]=w->value;}
    const std::array<int,8> expected{{0,0,1,2,4,4,5,6}};
    for(unsigned i=0;i<expected.size();++i)assert(memory[32+i]==expected[i]);
    assert(pending.history.previousRaw==6&&pending.history.previousFiltered==5&&pending.r1==port+9&&pending.r2==port+8);
    n::JoinResult joined;assert(n::join(sampleState,port,port,linear,read,writable,joined)==n::Status::applied);
    for(std::size_t i=0;i<joined.writes.size();++i){const auto* w=joined.writes.at(i);memory[w->address-base]=w->value;}
    for(unsigned i=0;i<4;++i)assert(memory[32+i]==int(i)*2);
    auto direct=sampleState;direct.saved[0]=0;direct.saved[2]=direct.saved[4]=4;
    const auto bounded=[&](unsigned at)->std::optional<int>{if(at<port||at>=port+4)return {};return memory[at-base];};
    const auto saved=pending;
    assert(n::sample(direct,{17,19},port,base+128,linear,bounded,writable,pending)==n::Status::missingBuffer);
    assert(pending.history.previousRaw==saved.history.previousRaw&&pending.history.previousFiltered==saved.history.previousFiltered&&pending.writes.size()==saved.writes.size()&&pending.r1==saved.r1&&pending.r2==saved.r2);
    for(std::size_t i=0;i<saved.writes.size();++i)assert(pending.writes.at(i)->address==saved.writes.at(i)->address&&pending.writes.at(i)->value==saved.writes.at(i)->value);
    assert(n::sample(direct,{17,19},port,base+128,linear,read,writable,pending)==n::Status::applied&&pending.history.previousRaw==17&&pending.history.previousFiltered==19);
    for(unsigned i=0;i<4;++i){const auto* w=pending.writes.at(i);assert(w->address==base+131+i&&w->value==memory[35+i]);}
    assert(n::sampleArguments(7,9)==(std::array<int,4>{{7,9,0,0}}));
    assert(n::setupArguments(-1)==(std::array<int,1>{{-1}}));
    assert(n::joinArguments(7,9)==(std::array<int,2>{{7,9}}));
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<32;++i){
        auto globals=initial;
        assert(n::setup(globals,1,linear,lookup)==n::Status::applied);
        assert(n::restore(globals,linear,lookup)==n::Status::applied);
        assert(n::sample(sampleState,{},port,port,linear,read,writable,pending)==n::Status::applied);
        assert(n::join(sampleState,port,port,linear,read,writable,joined)==n::Status::applied);
    }
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    std::cout<<"PASS synthetic Rotary multirate contract: actual rows, signed prefixes, ties-even feedback, in-place journals, explicit tails, rollback and zero allocations\n";
}
