#include <virion/ti2_canonical_arpeggiator_input.hpp>
#include "allocation_probe.hpp"
#include <vector>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_arpeggiator_input;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 constexpr unsigned part=0x72040,partY=part+0x169,program=0x79000,keys=part+0xa1,keysY=partY+0xa1,pattern=0x78000;std::vector<int>x(0xc0000),y(0x20000);auto writes=std::make_unique<c::Journal>();c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=part;initial.r[4]=partY;initial.n[1]=0xa1;initial.y1=0x3c0000;initial.y0=0x400000;auto r=initial;c::Result result;c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;unsigned missing=0xffffffffu;
 const auto read=[&](c::Space space,unsigned at)->std::optional<int>{const auto k=virion::ti2::canonical_bus::key(space,at);if(!k||*k==missing||at>=x.size())return {};return space==c::Space::y&&at<y.size()?y.at(at):x.at(at);};
 const auto setup=[&](){std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);writes->clear();r=initial;missing=0xffffffffu;x.at(part+0x126)=program;x.at(0x54132)=x.at(0x54133)=program;x.at(0x1f3a)=0x100000;x.at(0x1f3b)=0x30000;x.at(0x1f76)=part;x.at(0)=part;y.at(0)=partY;x.at(3)=initial.y1;y.at(3)=initial.y0;x.at(part+0x95)=0x51608;x.at(part+0x97)=keys;x.at(partY+0x97)=keys;x.at(part+0x9d)=pattern;x.at(partY+0x9e)=pattern;x.at(pattern)=0x640001;x.at(pattern+1)=-0x10000;y.at(0x16)=1;y.at(0x17)=0x7fffff;x.at(0x54145)=x.at(0x55865)=0x10000;x.at(0x53ec0)=0x400000;x.at(0x46eae)=keys;x.at(0x46eb0)=0x400001;
  x.at(0x53983)=0x80000;x.at(0x53984)=0x10000;x.at(0x53b03)=0x53983;x.at(0x53b04)=0x53985;x.at(0x53b05)=0x53b03;x.at(0x53b06)=0x10000;x.at(0x49235)=100;x.at(0x49236)=1;x.at(0x49237)=0x50;x.at(0x5ccea)=0x5cceb;x.at(0x4848f)=0x48490;y.at(0x2a)=64;x.at(0x4c000)=123;x.at(0x4c001)=456;x.at(0x53104)=x.at(0x50c42)=x.at(0x50b3c)=0xc;
  for(unsigned i=0;i<3;++i){x.at(part-0x26+8*i)=0x4f51a;x.at(partY-0x26+8*i)=0x20000;}for(unsigned i=0;i<55;++i){x.at(0x50+0x32*i+0x2b)=int(0x94000+0x100*i);y.at(0x50+0x32*i+0x2c)=-0x40000;}
 };
 setup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto added=c::process(c::Entry::pressed516AE,r,read,*writes,result,4096,&stack,0x12345);allocation_probe::trackAllocations=false;
 assert(added==c::Status::applied&&!allocation_probe::allocations&&writes->latest(keys)==initial.y1&&writes->latest(keysY)==initial.y0&&writes->latest(partY+0x97)==int(keys+1)&&writes->latest(part+0x9a)==1&&writes->latest(part+0x115)==0x7f0000&&writes->latest(part+0x99)==-0x10000&&writes->latest(part+0x9b)==-1&&!result.noteOns&&r.n[1]==0xa1);
 setup();x.at(partY+0x97)=keys+16;assert(c::process(c::Entry::pressed516AE,r,read,*writes,result,4096,&stack,0x12345)==c::Status::applied&&!writes->latest(keys)&&!writes->latest(partY+0x97)&&!result.noteOns);
 setup();x.at(part+0x95)=0x51607;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto physical=c::process(c::Entry::on516A4,r,read,*writes,result,4096,&stack,0x12345);allocation_probe::trackAllocations=false;
 if(physical!=c::Status::applied)std::cerr<<"physical input status="<<unsigned(physical)<<'\n';
 assert(physical==c::Status::applied&&!allocation_probe::allocations&&result.noteOns==1&&result.onset.allocations==1&&result.onset.initialized==1&&result.onset.entryStackKnown&&result.onset.entryStack.size==2&&result.onset.entryStack.top[0]==0x1ef2&&writes->latest(0x7e)==initial.y1);
 setup();x.at(partY+0x97)=keys+3;x.at(part+0x9a)=3;for(unsigned i=0;i<3;++i){x.at(keys+i)=i<2?initial.y1:0x400000;x.at(keysY+i)=0x400000;}
 assert(c::process(c::Entry::released51772,r,read,*writes,result)==c::Status::applied&&writes->latest(keysY)==-0x10000&&writes->latest(part+0x9a)==2&&!writes->latest(keysY+1));
 setup();x.at(partY+0x97)=keys+3;x.at(partY+0x95)=1;x.at(part+0x9a)=3;for(unsigned i=0;i<3;++i){x.at(keys+i)=i<2?initial.y1:0x400000;x.at(keysY+i)=0x400000;}
 assert(c::process(c::Entry::released51772,r,read,*writes,result)==c::Status::applied&&writes->latest(keysY)==0x400001&&writes->latest(keysY+1)==0x400001&&!writes->latest(part+0x9a));
 setup();x.at(partY+0x97)=keys+2;x.at(part+0x9a)=2;x.at(keysY)=x.at(keysY+1)=0x400001;
 assert(c::process(c::Entry::clearLatched517A6,r,read,*writes,result)==c::Status::applied&&writes->latest(keysY)==-0x10000&&writes->latest(keysY+1)==-0x10000&&writes->latest(part+0x9a)==0);
 setup();x.at(partY+0x97)=keys+2;x.at(part+0x9a)=2;x.at(keysY)=x.at(keysY+1)=0x400001;x.at(partY+0x99)=1;
 assert(c::process(c::Entry::clearHeld517BC,r,read,*writes,result)==c::Status::applied&&writes->latest(keysY)==-0x10000&&writes->latest(keysY+1)==-0x10000&&writes->latest(part+0x9a)==0&&writes->latest(0x46eb2)==1&&r.y1==initial.y1&&r.y0==initial.y0);
 setup();missing=partY+0x97;result.pulses=777;assert(c::process(c::Entry::pressed516AE,r,read,*writes,result)==c::Status::missingWord&&same(r,initial)&&!writes->size()&&result.pulses==777);
 setup();x.at(part+0x95)=0x51607;x.at(0x50b3c)=0;assert(c::process(c::Entry::on516A4,r,read,*writes,result,4096,&stack,0x12345)==c::Status::unsupportedCall&&same(r,initial)&&!writes->size());
 setup();assert(c::process(c::Entry::pressed516AE,r,read,*writes,result,0)==c::Status::budgetExceeded&&same(r,initial)&&!writes->size());
 setup();while(writes->size()<writes->capacity()-2)assert(writes->stage(9,7));const auto retained=writes->size();assert(c::process(c::Entry::pressed516AE,r,read,*writes,result)==c::Status::capacity&&same(r,initial)&&writes->size()==retained&&writes->latest(9)==7);
 setup();auto invalid=stack;invalid.size=64;assert(c::process(c::Entry::pressed516AE,r,read,*writes,result,4096,&invalid)==c::Status::invalidInput&&same(r,initial)&&!writes->size());assert(c::process(c::Entry(0),r,read,*writes,result)==c::Status::invalidInput&&same(r,initial)&&!writes->size());
 std::cout<<"PASS native arp input literal key add/full list, actual physical onset, duplicate key release/latch and held clearing, late memory/source/capacity/budget/context/input rollback and zero allocations\n";
}
