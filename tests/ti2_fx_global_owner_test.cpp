#include "virion/ti2_fx_global_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace g=virion::ti2::fx_global;
int main(int argc,char** argv) {
    g::Resources resources{{65536,13,-27},512};
    if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});
        const auto r=g::Resources::parse(bytes.data(),bytes.size());assert(r);resources=*r;
        assert(!g::Resources::parse(bytes.data(),bytes.size()-1));bytes.push_back(0);assert(!g::Resources::parse(bytes.data(),bytes.size()));bytes.pop_back();bytes[0]^=1;assert(!g::Resources::parse(bytes.data(),bytes.size()));}
    g::Owner owner;g::Vector vector{};vector.fill(123);const auto saved=vector;
    virion::ti2::fx_oscillator::Phase phase;virion::ti2::fx_oscillator::Vector output{};
    assert(!owner.snapshot()&&!owner.serviceGlobal()&&!owner.randomVector(64,0,vector)&&vector==saved);
    assert(!owner.phase(phase,1,64,output));assert(owner.initialize(resources));
    auto state=*owner.snapshot();const auto zeroContext=state;
    assert(owner.phase(phase,0,64,output));assert(owner.snapshot()->randomY4A==zeroContext.randomY4A&&owner.snapshot()->randomY4B==zeroContext.randomY4B);
    assert(owner.restoreActual({65536,8388607,1}));const auto draw=owner.serviceGlobal();assert(draw);
    assert(draw->accumulatorA==8388608LL*16777216&&draw->accumulatorB==8388608LL*16777216+8388608);
    assert(owner.snapshot()->randomY4A==-8388608&&owner.snapshot()->randomY4B==-8388608);
    assert(owner.restoreActual({65536,1,3}));assert(owner.randomVector(4,2,vector));
    assert(vector[0]==123&&vector[1]==123&&vector[2]==1&&vector[3]==3&&vector[4]==4&&vector[5]==5&&vector[6]==123);
    assert(owner.snapshot()->randomY4A==9&&owner.snapshot()->randomY4B==12);
    state=*owner.snapshot();const auto beforeVector=vector;
    assert(!owner.randomVector(3,0,vector)&&!owner.randomVector(514,0,vector)&&!owner.randomVector(512,1,vector));
    assert(vector==beforeVector&&owner.snapshot()->randomY4A==state.randomY4A&&owner.snapshot()->randomY4B==state.randomY4B);
    auto invalid=state;invalid.randomY4A=8388608;assert(!owner.restoreActual(invalid));
    auto otherStamp=state;otherStamp.stamp54146=65537;assert(!owner.publish(otherStamp));
    assert(owner.publish(state));auto copy=owner;assert(copy.serviceGlobal());
    assert(owner.snapshot()->randomY4A==state.randomY4A&&owner.snapshot()->randomY4B==state.randomY4B);
    const auto oldPhase=phase;phase.phase=8388608;assert(!owner.phase(phase,1,64,output));phase=oldPhase;
    auto invalidResource=resources;invalidResource.zeroDecay=-1;assert(!owner.initialize(invalidResource));
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<4096;++i){assert(owner.serviceGlobal());assert(owner.randomVector(2u<<(i%9),0,vector));
        if(i%17==0)phase={};assert(owner.phase(phase,i%3?137:0,64,output));}
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    std::cout<<"PASS canonical FX global bootstrap, raw accumulator/fraction preservation, shared phase, copy/rollback and zero allocations\n";
}
