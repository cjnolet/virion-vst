#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace s=virion::ti2::canonical_esai_irq;
static bool same(const s::Registers&a,const s::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory{{0x17,0x4bff0},{0x520b8,0x400000},{0x520cb,0x200000},{0xffffa8,123},{0xffffb3,0x6000},{0xffffb5,-1},{0x1ffff93,0},{0x1ffff88,0},{0x1ffff89,0}};
 for(unsigned i=0;i<0x2000;++i)memory[0x4a000+i]=0x10000+int(i);
 unsigned missing=0xffffffff;const auto read=[&](s::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto i=memory.find(*key);return i==memory.end()?std::nullopt:std::optional<int>{i->second};};
 s::Registers input;input.m.fill(0xffffff);input.m[7]=0x1fff;input.n[7]=16;input.r[7]=0x4a120;input.x0=-456;input.y0=789;input.a=-0x123456789abcd;input.b=0x23456789abcd;
 auto writes=std::make_unique<virion::ti2::program_context::Journal>();s::ReturnStack stack;stack.size=1;stack.top[0]=0x12345;s::Return action{0x7654,0x321};auto r=input;
 assert(s::process(0xd1f,r,read,*writes,nullptr,0x300,action)==s::Status::missingStack&&same(r,input)&&!writes->size()&&action.pc==0x7654);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=s::process(0xd1f,r,read,*writes,&stack,0x300,action);allocation_probe::trackAllocations=false;
 assert(result==s::Status::applied&&!allocation_probe::allocations&&r.r[7]==0x4a000&&writes->latest(0x17)==0x4a000&&writes->latest(0x4a010)==123&&r.x0==input.x0&&r.y0==input.y0&&r.a==input.a&&r.b==input.b&&action.pc==0x12345&&action.savedStatus==0x300);
 writes->clear();r=input;missing=0xffffa8;action={0x7654,0x321};assert(s::process(0xd1f,r,read,*writes,&stack,0x300,action)==s::Status::missingWord&&same(r,input)&&!writes->size()&&action.pc==0x7654);missing=0xffffffff;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,2> tiny;assert(s::process(0xd1f,r,read,tiny,&stack,0x300,action)==s::Status::capacity&&same(r,input)&&!tiny.size());
 assert(s::process(0x52012,r,read,*writes,&stack,0x300,action)==s::Status::applied&&r.r[7]==0x4a000&&writes->latest(0xffffb5)==0x7fffff);
 auto engine=std::make_unique<virion::Engine>();auto direct=std::make_unique<virion::ti2::program_context::Journal>();
 for(unsigned entry:{0xd1fu,0xd3fu,0xd5eu,0x52012u,0x52019u,0x5201bu,0x52026u}){
  writes->clear();direct->clear();auto expected=input;auto actual=input;s::Return expectedReturn,actualReturn;
  assert(s::process(entry,expected,read,*direct,&stack,0x300,expectedReturn)==s::Status::applied);
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto applied=engine->processTI2CanonicalEsaiInterrupt(entry,actual,read,*writes,&stack,0x300,actualReturn);
  allocation_probe::trackAllocations=false;
  assert(applied==s::Status::applied&&!allocation_probe::allocations&&same(actual,expected));
  assert(actualReturn.pc==expectedReturn.pc&&actualReturn.savedStatus==expectedReturn.savedStatus&&writes->size()==direct->size());
  for(unsigned i=0;i<writes->size();++i)assert(writes->at(i)->address==direct->at(i)->address&&writes->at(i)->value==direct->at(i)->value);
  assert(actual.x0==input.x0&&actual.y0==input.y0&&actual.a==input.a&&actual.b==input.b);
  if(entry==0xd1f||entry==0x52019){assert(actual.r[7]==0x4a000&&writes->latest(0x17)==0x4a000&&writes->latest(0x4a010)==123);assert(writes->latest(0xffffa2)==writes->latest(0xffffd2));}
  if(entry==0x52019)assert(writes->at(0)->address==0xffffb3&&writes->at(0)->value==0x2000);
  if(entry==0xd3f)assert(writes->latest(0x4a009)==123&&!writes->latest(0xffffd2));
  if(entry==0xd5e){assert(actual.r[7]==0x4a000&&writes->latest(0x4a010)==123);assert(writes->latest(0xffffa2)==0x11ffc&&writes->latest(0xffffa3)==0x11ffd&&writes->latest(0xffffa4)==0x11ffe&&writes->latest(0xffffd2)==0x11ffc);}
  if(entry==0x5201b)assert(actual.r[7]==input.r[7]+2&&writes->latest(0x4a120)==0&&writes->latest(0x4a121)==0);
  if(entry==0x52026)assert(actual.r[7]==input.r[7]+2&&writes->latest(0x1ffff80)==0&&writes->latest(0x1ffff81)==0);
 }
 // A pending canonical publication is authoritative for both pointer and RX
 // words. A late rejection preserves that entire incoming epoch and result.
 writes->clear();assert(writes->stage(0x17,0x4a020)&&writes->stage(0xffffa8,-0x800000));r=input;
 assert(engine->processTI2CanonicalEsaiInterrupt(0xd1f,r,read,*writes,&stack,0x300,action)==s::Status::applied);
 assert(r.r[7]==0x4a030&&writes->latest(0x4a040)==-0x800000&&writes->latest(0x17)==0x4a030);
 for(unsigned entry:{0xd1fu,0xd3fu,0xd5eu,0x52012u,0x52019u,0x5201bu,0x52026u}){
  writes->clear();assert(writes->stage(0x600,42));r=input;action={0x7654,0x321};
  const auto rejected=[&](const s::Registers& state){return same(r,state)&&writes->size()==1&&writes->at(0)->address==0x600&&writes->at(0)->value==42&&action.pc==0x7654&&action.savedStatus==0x321;};
  assert(engine->processTI2CanonicalEsaiInterrupt(entry,r,read,*writes,nullptr,0x300,action)==s::Status::missingStack&&rejected(input));
  assert(engine->processTI2CanonicalEsaiInterrupt(entry,r,read,*writes,&stack,std::nullopt,action)==s::Status::missingStack&&rejected(input));
  assert(engine->processTI2CanonicalEsaiInterrupt(entry,r,read,*writes,&stack,0x1000000,action)==s::Status::invalidInput&&rejected(input));
  assert(engine->processTI2CanonicalEsaiInterrupt(entry,r,read,*writes,&stack,0x400,action)==s::Status::invalidInput&&rejected(input));
  for(unsigned index=0;index<8;++index){r=input;r.m[index]=0x1000000;const auto invalid=r;assert(engine->processTI2CanonicalEsaiInterrupt(entry,r,read,*writes,&stack,0x300,action)==s::Status::invalidInput&&rejected(invalid));}
  r=input;
  missing=entry==0x52012?0xffffb5:entry==0x5201b?0x1ffff89:entry==0x52026?0x1ffff93:0xffffa8;
  assert(engine->processTI2CanonicalEsaiInterrupt(entry,r,read,*writes,&stack,0x300,action)==s::Status::missingWord&&rejected(input));missing=0xffffffff;
 }
 writes->clear();r=input;action={0x7654,0x321};assert(engine->processTI2CanonicalEsaiInterrupt(0x12345,r,read,*writes,&stack,0x300,action)==s::Status::unsupportedEntry&&same(r,input)&&!writes->size()&&action.pc==0x7654);
 assert(engine->processTI2CanonicalEsaiInterrupt(0xd1f,r,read,tiny,&stack,0x300,action)==s::Status::capacity&&same(r,input)&&!tiny.size()&&action.pc==0x7654);
 std::cout<<"PASS shared Engine native ESAI CPU bodies, exact ordered stores, retained pointer/RX publications, scratch/RTI preservation, input/late/capacity rollback and zero allocations; clock/event/IRQ admission remains caller-owned\n";
}
