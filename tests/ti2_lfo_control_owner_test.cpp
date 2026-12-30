#include "virion/ti2_lfo_control_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace lc=virion::ti2::lfo_control;
static auto metadata(){using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize>b{};const auto put=[&](unsigned i,unsigned v){for(unsigned j=0;j<4;++j)b[4*i+j]=std::uint8_t(v>>(8*j));};for(unsigned i=0;i<8;++i)put(i,M::header[i]);for(unsigned i=0;i<512;++i){put(8+2*i,0x101);put(9+2*i,1);}put(8+2*153,0x51afb);put(9+2*153,0);for(auto r:lc::receivers)put(8+2*r.ordinal,r.callback);return *M::parse(b.data(),b.size());}
int main(){lc::Resources r;r.exponential.fill(0x1000);r.waves.fill(0x334);r.clocks.fill(3);r.ratios[0]={3,0x555555,0x555555};lc::Owner owner;assert(owner.initialize(r));auto m=metadata();lc::pc::PartSnapshot p;p.originalR1=0x74040;lc::Globals g;g.rate484B5=0x3e8000;g.tempoHi53EB7=0x10000;g.tempoLo53EB8=0x123456;lc::pc::Voices v;std::array<virion::ti2::source_owner::State,55>s{};for(unsigned i=0;i<55;++i){v.state[i]=&s[i];v.part[i]=p.originalR1;}
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<100;++i){assert(owner.receive(67,0x400000,m,p,g,v)==lc::Status::applied);assert(owner.receive(71,0x7f0000,m,p,g,v)==lc::Status::applied);assert(p.readY(-0x27)==0x7fffff);assert(owner.receive(507,0x400000,m,p,g,v)==lc::Status::applied);assert(p.readY(-0x28)==0);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 allocation_probe::trackAllocations=true;for(auto receiver:lc::receivers){p.y[0x40-0x26+8*receiver.lane]=0x20000;assert(owner.receive(receiver.ordinal,0,m,p,g,v)==lc::Status::applied);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);const auto old=p;assert(owner.receive(67,-1,m,p,g,v)==lc::Status::invalidInput);assert(p.x==old.x&&p.y==old.y);g.physicalCount=0;assert(owner.receive(67,0,m,p,g,v)==lc::Status::invalidInput);g.physicalCount=55;v.state[0]=nullptr;assert(owner.receive(68,0,m,p,g,v)==lc::Status::missingVoiceState);assert(p.x==old.x&&p.y==old.y);std::cout<<"PASS LFO descriptor validation atomicity and no allocation\n";
}
