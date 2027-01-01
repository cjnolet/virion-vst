#include <virion/ti2_canonical_note_input.hpp>
#include "allocation_probe.hpp"
#include <vector>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_note_input;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 constexpr unsigned part=0x72040,partY=part+0x169,program=0x79000,keys=part+0xa1,keysY=partY+0xa1,pattern=0x78000,held=part+0x11c,heldY=partY+0x11c;std::vector<int>x(0xc0000),y(0x20000);auto writes=std::make_unique<c::Journal>();c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=part;initial.r[4]=partY;initial.n[1]=0xa1;initial.y1=0x3c0000;initial.y0=0x400000;auto r=initial;c::Result result;c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;unsigned missing=0xffffffffu;
 const auto read=[&](c::Space space,unsigned at)->std::optional<int>{const auto k=virion::ti2::canonical_bus::key(space,at);if(!k||*k==missing||at>=x.size())return {};return space==c::Space::y&&at<y.size()?y.at(at):x.at(at);};
 const auto setup=[&](){std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);writes->clear();r=initial;missing=0xffffffffu;x.at(part+0x126)=program;x.at(0x54132)=x.at(0x54133)=program;x.at(0x1f3a)=0x100000;x.at(0x1f3b)=0x30000;x.at(0x1f76)=part;x.at(0)=part;y.at(0)=partY;x.at(3)=initial.y1;y.at(3)=initial.y0;x.at(part+0x95)=0;x.at(part+0x97)=keys;x.at(partY+0x97)=keys;x.at(partY+0x116)=0x7f0000;x.at(partY+0x11a)=0x7f0000;x.at(0x55868)=0x10000;x.at(0x5eead)=program;x.at(part+0x9d)=pattern;x.at(partY+0x9e)=pattern;x.at(pattern)=0x640001;x.at(pattern+1)=-0x10000;y.at(0x16)=1;y.at(0x17)=0x7fffff;x.at(0x54145)=x.at(0x55865)=0x10000;x.at(0x53ec0)=0x400000;x.at(0x46eae)=keys;x.at(0x46eb0)=0x400001;
  x.at(0x53983)=0x80000;x.at(0x53984)=0x10000;x.at(0x53b03)=0x53983;x.at(0x53b04)=0x53985;x.at(0x53b05)=0x53b03;x.at(0x53b06)=0x10000;x.at(0x49235)=100;x.at(0x49236)=1;x.at(0x49237)=0x50;x.at(0x5ccea)=0x5cceb;x.at(0x4848f)=0x48490;y.at(0x2a)=64;x.at(0x4c000)=123;x.at(0x4c001)=456;x.at(0x53104)=x.at(0x50c42)=x.at(0x50b3c)=0xc;
  for(unsigned i=0;i<3;++i){x.at(part-0x26+8*i)=0x4f51a;x.at(partY-0x26+8*i)=0x20000;}for(unsigned i=0;i<55;++i){x.at(0x50+0x32*i+0x2b)=int(0x94000+0x100*i);y.at(0x50+0x32*i+0x2c)=-0x40000;}
 };
 setup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto onset=c::process(c::Entry::on53337,r,read,*writes,result,4096,&stack,0x12345);allocation_probe::trackAllocations=false;
 if(onset!=c::Status::applied)std::cerr<<"input onset="<<unsigned(onset)<<'\n';
 assert(onset==c::Status::applied&&!allocation_probe::allocations&&result.notes.onset.allocations==1&&result.notes.onset.initialized==1&&!result.rangeRejected&&!result.specialCalls&&writes->latest(0x7e)==initial.y1&&writes->latest(0x482c6)==int(part)&&writes->latest(0x54137)==int(part));
 setup();x.at(part+0x11a)=0x400000;x.at(partY+0x11a)=0x600000;
 assert(c::process(c::Entry::on53337,r,read,*writes,result,4096,&stack,0x12345)==c::Status::applied&&result.rangeRejected==1&&!result.notes.onset.allocations&&r.b==c::I(0x5336d)*0x1000000&&r.a==c::I(0x400000)*0x1000000&&r.r[1]==part&&!writes->latest(0x7e));
 setup();x.at(part+0x11a)=0x500000;x.at(partY+0x11a)=0x200000;
 assert(c::process(c::Entry::on53337,r,read,*writes,result,4096,&stack,0x12345)==c::Status::applied&&result.rangeRejected==1&&!result.notes.onset.allocations);
 setup();x.at(part+0x11a)=0x500000;x.at(partY+0x11a)=0x200000;r.y1=0x100000;
 assert(c::process(c::Entry::on53337,r,read,*writes,result,4096,&stack,0x12345)==c::Status::applied&&!result.rangeRejected&&result.notes.onset.initialized==1&&writes->latest(0x7e)==0x100000);
 setup();x.at(partY+0x116)=0;
 assert(c::process(c::Entry::on53337,r,read,*writes,result)==c::Status::applied&&!result.notes.onset.allocations&&writes->latest(0x482c6)==int(part)&&writes->latest(0x54137)==int(part));
 setup();x.at(0x566b0)=1;x.at(part+0x111)=0x20000;r.y1=0x260000;
 assert(c::process(c::Entry::on53337,r,read,*writes,result)==c::Status::applied&&result.specialCalls==1&&!result.notes.onset.allocations&&writes->latest(0x5eeb2)==0x10000&&r.y1==0x260000&&r.y0==initial.y0);
 setup();x.at(0x566b0)=1;x.at(part+0x111)=0x20000;r.y1=0x260000;
 assert(c::process(c::Entry::off53548,r,read,*writes,result)==c::Status::applied&&result.specialCalls==1&&writes->latest(0x5eeb2)==0&&writes->latest(0x4923b)==initial.y0&&!result.notes.noteOffs);
 setup();r.y0=0;missing=partY+0x116;
 assert(c::process(c::Entry::on53337,r,read,*writes,result)==c::Status::applied&&result.notes.noteOffs==1&&result.notes.released.physical&&!result.notes.onset.allocations);
 setup();x.at(partY+0x11b)=held+3;for(unsigned i=0;i<3;++i){x.at(held+i)=int(60+2*i)*0x10000;x.at(heldY+i)=int(3+i)*0x100000;}r.y1=0x3e0000;
 assert(c::process(c::Entry::retainedOff5351A,r,read,*writes,result)==c::Status::applied&&writes->latest(held+1)==0x400000&&writes->latest(heldY+1)==0x500000&&writes->latest(partY+0x11b)==int(held+2)&&!result.notes.onset.initialized);
 setup();x.at(partY+0x118)=0x10000;x.at(partY+0x11b)=held+3;for(unsigned i=0;i<3;++i){x.at(held+i)=int(60+2*i)*0x10000;x.at(heldY+i)=int(3+i)*0x100000;}r.y1=0x400000;
 const auto top=c::process(c::Entry::retainedOff5351A,r,read,*writes,result,4096,&stack,0x12345);if(top!=c::Status::applied)std::cerr<<"retained top="<<unsigned(top)<<'\n';
 assert(top==c::Status::applied&&writes->latest(partY+0x11b)==int(held+2)&&result.notes.onset.allocations==1&&result.notes.onset.initialized==1&&writes->latest(0x7e)==0x3e0000);
 setup();x.at(partY+0x11b)=held+1;x.at(held)=initial.y1;x.at(heldY)=initial.y0;
 assert(c::process(c::Entry::retainedOff5351A,r,read,*writes,result)==c::Status::applied&&writes->latest(partY+0x11b)==int(held)&&result.notes.noteOffs==1&&result.notes.released.physical&&!result.notes.onset.initialized);
 setup();x.at(part+0x95)=0x51607;x.at(partY+0x97)=keys+1;x.at(part+0x9a)=1;x.at(keys)=initial.y1;x.at(keysY)=initial.y0;x.at(0x55868)=0x2222;
 assert(c::process(c::Entry::arpeggiatorOff51768,r,read,*writes,result)==c::Status::applied&&writes->latest(keysY)==-0x10000&&writes->latest(part+0x9a)==0&&writes->latest(0x54145)==0x2222&&result.notes.noteOffs==1&&result.notes.released.physical);
 setup();missing=0x566b0;result.rangeRejected=777;
 assert(c::process(c::Entry::on53337,r,read,*writes,result)==c::Status::missingWord&&same(r,initial)&&!writes->size()&&result.rangeRejected==777);
 setup();x.at(0x566b0)=1;missing=*virion::ti2::canonical_bus::key(c::Space::y,0x43);
 assert(c::process(c::Entry::on53337,r,read,*writes,result)==c::Status::missingWord&&same(r,initial)&&!writes->size());
 setup();x.at(0x50b3c)=0;
 assert(c::process(c::Entry::on53337,r,read,*writes,result,4096,&stack,0x12345)==c::Status::unsupportedCall&&same(r,initial)&&!writes->size());
 setup();for(unsigned i=0;i<55;++i)y.at(0x50+0x32*i+0x2c)=0x50000;
 assert(c::process(c::Entry::on53337,r,read,*writes,result)==c::Status::missingContext&&same(r,initial)&&!writes->size());
 setup();assert(c::process(c::Entry::on53337,r,read,*writes,result,0)==c::Status::budgetExceeded&&same(r,initial)&&!writes->size());
 setup();while(writes->size()<writes->capacity()-4)assert(writes->stage(9,7));const auto retained=writes->size();assert(c::process(c::Entry::on53337,r,read,*writes,result)==c::Status::capacity&&same(r,initial)&&writes->size()==retained&&writes->latest(9)==7);
 setup();assert(c::process(c::Entry(0),r,read,*writes,result)==c::Status::invalidInput&&same(r,initial)&&!writes->size());
 std::cout<<"PASS native note input literal physical onset, true range/pop-SSH rejection and wrapped range, original guards, built-in special/velocity-zero/arp release, retained middle/top/last removal and legato, late memory/special/source/context/capacity/budget rollback and zero allocations\n";
}
