#include "virion/ti2_canonical_quality.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_quality;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory;
 const auto seed=[&](c::Space area,unsigned at,int value){memory[virion::ti2::wave_cache::key(area,at)]=value;};
 unsigned missing=0xffffffffu;
 const auto read=[&](c::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::wave_cache::key(area,at);if(key==missing)return {};const auto found=memory.find(key);return found==memory.end()?std::optional<int>{}:found->second;};
 const auto x=c::Space::x,y=c::Space::y;
 seed(x,0x54a2c,0x180000);seed(x,0x54144,0);seed(y,0x2a,64);seed(y,0x2b,6);seed(y,0x16,1);
 c::Registers input;input.m.fill(0xffffff);auto r=input;
 using Journal=virion::ti2::program_context::Journal;auto writes=std::make_unique<Journal>();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto target=c::process(0x54b1e,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(target&&!allocation_probe::allocations&&writes->latest(0x5413b)==528&&r.x0==128&&r.x1==1536&&r.a==c::I(528)*0x1000000);
 writes->clear();r=input;missing=0x54144;assert(c::process(0x54b1e,r,read,*writes).status==c::Status::missingWord&&same(r,input)&&!writes->size());missing=0xffffffffu;
 seed(y,0x2b,9);seed(y,0x2a,512);
 seed(x,0x54ab5,1);seed(x,0x5412e,2);seed(x,0x545fd,0);r=input;r.a=0x7fffffLL*0x1000000;const auto request=r;
 assert(c::process(0x54ab6,r,read,*writes)&&writes->latest(0x54ab4)==0&&writes->latest(0x54ab3)==0&&writes->latest(0x54144)==0);
 writes->clear();r=request;missing=0x100002b;assert(c::process(0x54ab6,r,read,*writes).status==c::Status::missingWord&&same(r,request)&&!writes->size());missing=0xffffffffu;
 seed(x,0x54a2d,0);seed(x,0x54a7b,-1);seed(x,0x54a7c,1);seed(x,0x54a7d,0x12345);seed(x,0x54a7e,0x7fffff);
 r=input;r.r[0]=0x54a7b;const auto unknown=r;const auto rejected=c::process(0x54a59,r,read,*writes);
 assert(rejected.status==c::Status::unsupportedHandler&&rejected.missingEntry==0x12345&&same(r,unknown)&&!writes->size());
 // Synthetic instruction cells test publication only; no kernel executes them.
 for(auto pair:std::array<std::array<unsigned,2>,3>{{{{0x4f925,17}},{{0x4f927,19}},{{0x4f928,23}}}})seed(x,pair[0],int(pair[1]));
 seed(y,0x46a5d,64);seed(x,0x49236,1);seed(x,0x50+0x26,3);seed(x,0x50+0x18,123);
 r=input;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto mode=c::process(0x4f8e2,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(mode&&!allocation_probe::allocations&&writes->latest(0x20004a3)==17&&writes->latest(0x20004a9)==19&&writes->latest(0x20004aa)==23&&writes->latest(0x76)==0x400003&&writes->latest(0x65)==123&&writes->latest(0x1000065)==123&&r.r[0]==0x82&&r.n[0]==0x32&&r.a==0x1000000);
 writes->clear();r=input;missing=0x68;assert(c::process(0x4f8e2,r,read,*writes).status==c::Status::missingWord&&same(r,input)&&!writes->size());missing=0xffffffffu;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> tiny;r=input;assert(c::process(0x4f8e2,r,read,tiny).status==c::Status::capacity&&same(r,input)&&!tiny.size());
 r=input;r.m[0]=0x1000000;assert(c::process(0x54b1e,r,read,*writes).status==c::Status::invalidInput&&!writes->size());

 using Epoch=virion::ti2::quality_owner::OscillatorCode;
 std::array<std::optional<int>,3> liveCode;
 const auto code=[&](unsigned at)->std::optional<int>{
  for(unsigned i=0;i<liveCode.size();++i)
   if(c::oscillatorCodeCells[i]==at)return liveCode[i];
  return {};
 };
 const auto original=[&](unsigned at){return read(x,at);};
 const std::array<int,3> ordinary{{17,19,23}},alternate{{29,19,31}};
 auto detected=Epoch::alternate;
 for(unsigned i=0;i<ordinary.size();++i){
  liveCode[i]=ordinary[i];
  seed(x,c::oscillatorCodeTemplates[0][i],ordinary[i]);
  seed(x,c::oscillatorCodeTemplates[1][i],alternate[i]);
 }
 assert(c::readOscillatorCode(code,original,*writes,detected)==c::Status::applied&&detected==Epoch::ordinary);
 assert(writes->stage(0x20004a3,alternate[0]));
 assert(c::readOscillatorCode(code,original,*writes,detected)==c::Status::unsupportedEntry&&detected==Epoch::ordinary);
 assert(writes->stage(0x20004aa,alternate[2]));
 assert(c::readOscillatorCode(code,original,*writes,detected)==c::Status::applied&&detected==Epoch::alternate);
 writes->clear();
 liveCode[1].reset();
 assert(c::readOscillatorCode(code,original,*writes,detected)==c::Status::missingWord&&detected==Epoch::alternate);
 liveCode[1]=ordinary[1];missing=0x4f929;
 assert(c::readOscillatorCode(code,original,*writes,detected)==c::Status::missingWord&&detected==Epoch::alternate);
 missing=0xffffffffu;liveCode[0]=0x12345;
 assert(c::readOscillatorCode(code,original,*writes,detected)==c::Status::unsupportedEntry&&detected==Epoch::alternate);
 std::cout<<"PASS native canonical quality target/span/oscillator publication, actual code cells, unsupported handler, late/capacity rollback and zero allocation\n";
}
