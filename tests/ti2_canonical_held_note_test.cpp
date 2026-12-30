#include "virion/ti2_canonical_held_note.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace h=virion::ti2::held_note;
int main(){h::Registers r;r.m.fill(0xffffff);r.y1=0x3c0000;r.x1=0x12345;h::Journal journal;
 const auto read=[](h::Space,unsigned at)->std::optional<h::Word>{return at==0x48355?0x10000:0;};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=h::process(false,r,read,journal);allocation_probe::trackAllocations=false;
 assert(status==h::Status::applied&&!allocation_probe::allocations&&r.y1==0x3d0000&&r.r[2]==0x49a33&&r.n[2]==3&&journal.latest(0x49a31)==0x3c0000&&journal.latest(0x49a32)==0x12345&&journal.latest(0x49a33)==0x10000);
 const auto forwarded=[&](h::Space s,unsigned at)->std::optional<h::Word>{auto v=journal.latest(at);return v?v:read(s,at);};r.y1=0x3c0000;r.x1=7;assert(h::process(true,r,forwarded,journal)==h::Status::applied&&r.y1==0x3d0000&&r.x1==0x12345&&journal.latest(0x49a31)==0);
 h::Registers original=r;h::Journal failed;assert(failed.stage(7,9));const auto missing=[](h::Space,unsigned)->std::optional<h::Word>{return {};};assert(h::process(false,r,missing,failed)==h::Status::missingWord&&failed.size()==1&&r.y1==original.y1&&r.r==original.r);
 r.m[2]=0x1000000;assert(h::process(false,r,read,failed)==h::Status::invalidInput&&failed.size()==1);r=original;
 while(failed.size()<failed.capacity())assert(failed.stage(7,9));assert(h::process(false,r,read,failed)==h::Status::capacity&&r.r==original.r);
 std::cout<<"PASS canonical held-note insert/remove, canonical forwarding, missing/capacity atomicity, invalid words and zero allocations\n";}
