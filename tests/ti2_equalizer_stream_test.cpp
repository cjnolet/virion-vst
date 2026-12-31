#include "virion/ti2_equalizer_stream.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

namespace e=virion::ti2::equalizer;
namespace c=virion::ti2::classic_eq_phaser;
static e::Resources synthetic(){
    e::Resources r;
    for(unsigned i=0;i<32;++i){r.curve[0x46cc1-r.base+2*i]=0x200000;r.curve[0x46cc2-r.base+2*i]=0x100000;}
    for(unsigned i=0;i<17;++i){
        r.curve[0x46d44-r.base+i]=(int(i)-8)*0x40000;
        r.curve[0x46d55-r.base+i]=0x400000;
        r.curve[0x46d66-r.base+i]=0x100000;
    }
    return r;
}
static bool same(const e::Scratch& a,const e::Scratch& b){
    return a.frequency46AC9==b.frequency46AC9&&a.shape46ACB==b.shape46ACB&&a.gain46ACD==b.gain46ACD&&
        a.width46ACE==b.width46ACE&&a.callback46ACF==b.callback46ACF&&a.gainXF==b.gainXF&&
        a.coefficientsX==b.coefficientsX&&a.coefficientsY==b.coefficientsY&&a.historyX==b.historyX&&
        a.historyY==b.historyY&&a.phaserYC00==b.phaserYC00&&a.phaserTerminalB48==b.phaserTerminalB48&&
        a.phaserJump50AAF==b.phaserJump50AAF&&a.phaserJump50AE4==b.phaserJump50AE4;
}
int main(int argc,char** argv){
    auto r=synthetic();int rateOffset=0;
    assert(argc==1||argc==3);
    if(argc==3){
        std::ifstream file(argv[1],std::ios::binary);
        std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});
        const auto resource=e::Resources::parse(bytes.data(),bytes.size());assert(resource);r=*resource;
        rateOffset=std::stoi(argv[2]);
    }
    e::State state;state.X(0x37)=state.Y(0x37)=state.Y(0x3d)=0x400000;
    assert(c::constructEqualizer(state));
    c::WriteJournal writes;
    constexpr std::array<unsigned,7> ordinals{{223,173,220,221,222,224,174}};
    for(auto ordinal:ordinals)assert(c::receive(state,r,ordinal,64*65536,writes)==c::Status::applied);
    c::Context ctx;ctx.rate484B7=rateOffset;ctx.enabled48085=1;
    std::uint32_t seed=0x100071;
    unsigned vectors=0;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned scenario=0;scenario<1024;++scenario){
        // Sweep every input coordinate, retaining the actual histories across
        // successive edits. The final128 vectors include fractional Q16 edits.
        const auto ordinal=ordinals[scenario/128%7];
        const auto raw=int((scenario%128)*65536+(scenario>=896?scenario&65535u:0));
        assert(c::receive(state,r,ordinal,raw,writes)==c::Status::applied);
        if(scenario%9==0)ctx.enabled48085=!ctx.enabled48085;
        c::Stereo source{};
        for(auto& row:source)for(auto& sample:row){seed=1664525u*seed+1013904223u;sample=int(seed%0x800001u)-0x400000;}
        auto expected=source;auto original=state;auto context=ctx;
        assert(c::equalize(original,r,context,expected));
        const auto plan=e::prepare(state,r,rateOffset,ctx.enabled48085!=0,ctx.scratch);assert(plan);
        c::Stereo actual{};
        for(unsigned i=0;i<64;++i){const auto value=e::step(state,*plan,{source[0][i],source[1][i]});actual[0][i]=value[0];actual[1][i]=value[1];}
        ctx.scratch=e::finish(state,*plan);
        assert(actual==expected && state.x==original.x && state.y==original.y && same(ctx.scratch,context.scratch));
        ++vectors;
    }
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    auto bad=state;bad.X(0x38)=8388608;assert(!e::prepare(bad,r,rateOffset,true));
    assert(!e::prepare(state,r,8388608,true));
    std::cout<<"PASS original EQ streaming cascade: "<<vectors<<" retained-state vectors, all seven raw axes, enable transitions, fractional edits, exact audio/PART/scratch and zero processing allocations\n";
}
