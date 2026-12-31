#include "virion/ti2_canonical_receiver_services.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace s=virion::ti2::canonical_receiver_services;
using Space=virion::ti2::wave_cache::Space;
int main(){
 constexpr unsigned descriptor=0x47b52+2*132;
 s::Registers state;state.m.fill(0xffffff);state.r[1]=state.r[4]=0x1000;state.r[2]=descriptor;state.y0=0x400000;
 const auto initial=state;
 const auto read=[](Space area,unsigned at)->std::optional<int>{
  if(area==Space::x&&at==descriptor)return 0x51828;
  if(area==Space::x&&at==0x109a)return 3;
  if(area==Space::y&&at==0x1097)return 0x10a3;
  if(area==Space::y&&(at==0x10a1||at==0x10a3))return 1;
  return 0;
 };
 virion::ti2::program_context::Journal writes;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto result=s::receive(state,read,writes);
 allocation_probe::trackAllocations=false;
 assert(result==s::Status::applied&&!allocation_probe::allocations&&writes.latest(0x1001099)==0x400000&&writes.latest(0x109a)==1&&writes.latest(0x10010a1)==-65536&&writes.latest(0x10010a3)==-65536);
 const auto unknown=[&](Space area,unsigned at)->std::optional<int>{if(area==Space::x&&at==descriptor)return 0x123;return read(area,at);};
 state=initial;virion::ti2::program_context::Journal rejected;
 assert(s::receive(state,unknown,rejected)==s::Status::unsupportedCall&&!rejected.size()&&state.r==initial.r&&state.a==initial.a);
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> limited;
 assert(s::receive(state,read,limited)==s::Status::capacity&&!limited.size()&&state.r==initial.r);
 std::cout<<"PASS full-State CB4 concrete Hold release bank, unknown/capacity outer rollback and zero allocations\n";
}
