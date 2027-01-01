#include "virion/ti2_canonical_input_frame.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace p=virion::ti2::canonical_input_frame;
static bool same(const p::Registers&a,const p::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::vector<int>x(0xc0000),y(0x20000);unsigned missing=0xffffffffu;
 const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size()||virion::ti2::wave_cache::key(area,at)==missing)return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
 p::Registers input;input.m.fill(0xffffff);input.m[6]=0x1fff;input.r[1]=0x70000;auto r=input;auto writes=std::make_unique<virion::ti2::program_context::Journal>();
 x[0x48293]=1;missing=0x48299;assert(p::process(r,read,*writes)&&!writes->size());x[0x48293]=0;r=input;assert(p::process(r,read,*writes).status==p::Status::missingWord&&same(r,input)&&!writes->size());missing=0xffffffffu;
 y[0x16]=1;y[0x27]=0;x[0x48299]=0x400000;x[0x48297]=0x400000;
 for(unsigned channel=0;channel<2;++channel){const unsigned at=channel?0x51ec9:0x51ec4;x[at]=0x55435;x[at+1]=channel?0x1000:0x800;x[at+2]=0x48297;x[at+3]=0;}
 for(unsigned i=0;i<130;++i)x[0x4c200+i]=(i&1)?-0x200000:0x200000;
 r=input;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto result=p::process(r,read,*writes);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&writes->latest(0xb52)==0x70000&&writes->latest(0x100000e)==0x1fff&&r.m[6]==input.m[6]&&r.n[6]==2&&writes->latest(0x4829c)&&writes->latest(0x4829d)&&writes->latest(0x1000800)&&writes->latest(0x1001000));
 writes->clear();assert(writes->stage(7,9));r=input;missing=0x4c27f;assert(p::process(r,read,*writes).status==p::Status::missingWord&&same(r,input)&&writes->size()==1&&writes->latest(7)==9);missing=0xffffffffu;
 x[0x51ec9]=0x12345;r=input;assert(p::process(r,read,*writes).status==p::Status::unsupportedCall&&same(r,input)&&writes->size()==1);x[0x51ec9]=0x55435;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,5> tiny;r=input;assert(p::process(r,read,tiny).status==p::Status::capacity&&same(r,input)&&!tiny.size());
 writes->clear();r=input;r.m[6]=0x1000000;assert(p::process(r,read,*writes).status==p::Status::invalidInput&&!writes->size());
 r=input;r.r[1]=0x741ff;r.m[1]=0xff;x[0x74100]=0x800;assert(virion::ti2::canonical_input_mixer::process(0x55435,r,read,*writes)==virion::ti2::canonical_input_mixer::Status::applied&&r.r[4]==0x800&&r.r[6]==0x800);
 std::cout<<"PASS native input frame actual two-buffer mixer/history/descriptor composition, M6 restoration, zero allocations, late/unsupported/capacity rollback and modulo descriptor addressing\n";
}
