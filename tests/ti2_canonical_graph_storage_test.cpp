#include "virion/ti2_canonical_graph_storage.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace s=virion::ti2::canonical_graph_storage;
static bool same(const s::Registers&a,const s::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::vector<int>x(0xc0000),y(0x20000);unsigned missing=0xffffffff;const auto read=[&](s::Space area,unsigned at)->std::optional<int>{if(at>=x.size()||virion::ti2::wave_cache::key(area,at)==missing)return {};return (area==s::Space::y&&at<y.size()?y:x)[at];};
 auto writes=std::make_unique<s::Journal>();s::Registers r;r.m.fill(0xffffff);r.r[4]=0x70000;x[0x70000]=0xa00010;x[0x70001]=0x900010;x[0x70002]=0xb00003;x[0x70003]=0x54c22;
 for(unsigned i=0;i<4;++i)x[0x70000+i]=int(dsp_lab::sign_extend(unsigned(x[0x70000+i]),24));
 x[0x1f8c]=x[0x1f8d]=0x72000;x[0x1f8e]=0x72800;x[0x54d04]=x[0x54d05]=0x74000;x[0x54d06]=0x74800;x[0x1f97]=x[0x1f98]=0x73000;x[0x1f9a]=0xe00;x[0x54d07]=0x75000;
 for(unsigned i=0;i<8;++i){x[0x1f8f+i]=int(virion::ti2::descriptor_compiler::censusHandlers[i]);x[0x1f9e +i]=int(virion::ti2::descriptor_compiler::physicalHandlers[i]);}y[0x16]=1;y[0x2c]=8;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=s::process(s::Entry::census54C2A,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(result==s::Status::applied&&!allocation_probe::allocations&&r.r[4]==0x70004&&writes->latest(0x72001)==-1&&writes->latest(0x54d08)==1);
 const auto commit=[&](){for(unsigned i=0;i<writes->size();++i){const auto e=*writes->at(i);(e.address&0x1000000?y:x)[e.address&0xffffff]=e.value;}writes->clear();};commit();
 r.r[4]=0x70000;const auto input=r;missing=0x54d07;assert(s::process(s::Entry::physical54C72,r,read,*writes)==s::Status::missingWord&&same(r,input)&&!writes->size());missing=0xffffffff;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,2> tiny;assert(s::process(s::Entry::physical54C72,r,read,tiny)==s::Status::capacity&&same(r,input)&&!tiny.size());
 x[0x1f9e +4]=0x101;assert(s::process(s::Entry::physical54C72,r,read,*writes)==s::Status::invalidInput&&same(r,input)&&!writes->size());x[0x1f9e +4]=0x54cab;
 assert(s::process(s::Entry::physical54C72,r,read,*writes)==s::Status::applied&&writes->latest(0x70000)==0xe00&&writes->latest(0x70001)==0xe00&&writes->latest(0x70002)==0x75000);commit();
 x[0x74002]=-123;assert(s::process(s::Entry::globals54D3F,r,read,*writes)==s::Status::applied&&writes->latest(0x75000)==-123);
 std::cout<<"PASS native graph storage handler authentication, definition/reference/global publication, missing/capacity rollback and zero processing allocations\n";
}
