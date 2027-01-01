#include "virion/ti2_canonical_resource_dma_interrupt.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace h=virion::ti2::canonical_resource_dma;
int main(){
 h::Registers r;r.m.fill(0xffffff);r.r[6]=0x12345;r.m[6]=0x8007;r.a=-0x123456789LL;
 const auto read=[](h::Space,unsigned at)->std::optional<h::Word>{if(at==0x53b0c)return 0x82000;if(at==0x4c)return -1;if(at==0x82000)return 9;if(at==0x82001)return 0;return 0;};
 h::Journal journal;const auto before=r;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=h::interrupt0(r,read,journal);allocation_probe::trackAllocations=false;
 assert(status==h::Status::applied&&!allocation_probe::allocations&&r.r==before.r&&r.m==before.m&&r.a==before.a);
 assert(journal.latest(0x53b0b)==0x82000&&journal.latest(0xffffed)==6&&journal.latest(0xffffee)==0x82002);
 const auto late=[&](h::Space a,unsigned at)->std::optional<h::Word>{if(at==0x82001)return {};return read(a,at);};
 journal.clear();assert(journal.stage(7,8));
 assert(h::interrupt0(r,late,journal)==h::Status::missingWord&&journal.size()==1&&r.a==before.a&&r.r==before.r);
 dsp_lab::runtime::FixedWriteJournal<h::Word,unsigned,1> full;assert(full.stage(7,8));
 assert(h::interrupt0(r,read,full)==h::Status::capacity&&full.size()==1&&r.a==before.a);
 std::cout<<"PASS canonical DMA0 interrupt context, next-command staging, missing/late/capacity rollback and zero allocations\n";
}
