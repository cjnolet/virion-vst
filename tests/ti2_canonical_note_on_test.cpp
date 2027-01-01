#include <virion/ti2_canonical_note_on.hpp>
#include <virion/ti2_canonical_arpeggiator.hpp>
#include "allocation_probe.hpp"
#include <vector>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_note_on;namespace arp=virion::ti2::canonical_arpeggiator;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
struct Reject {unsigned count=0;template<class Read,class Writes>c::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return c::Status::unsupportedCall;}};
int main(){
 constexpr unsigned part=0x72040,partY=part+0x169,program=0x79000,expanded=0x94000,cursor=0x4c800;constexpr c::I q=0x1000000;
 std::vector<int>x(0xc0000),y(0x20000);auto w=std::make_unique<c::Journal>();Reject calls;c::Statistics out;
 c::Registers initial;initial.m.fill(0xffffff);initial.r[0]=0x50;initial.r[1]=part;initial.r[4]=partY;initial.r[5]=expanded;initial.y1=0x3c0000;initial.y0=0x640000;auto r=initial;
 c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;unsigned missing=0xffffffffu;
 const auto read=[&](c::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing||at>=x.size())return {};return area==c::Space::y&&at<y.size()?y[at]:x[at];};
 const auto setup=[&](){
  std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);w->clear();r=initial;calls={};missing=0xffffffffu;
  x[part+0x126]=program;x[0x54133]=program;x[0x54132]=program;x[0x1f3a]=0x100000;x[0x1f3b]=0x30000;x[0x1f76]=part;
  x[0x53983]=0x80000;x[0x53984]=0x10000;x[0x53b03]=0x53983;x[0x53b04]=0x53985;x[0x53b05]=0x53b03;x[0x53b06]=0x10000;
  x[0x49235]=100;x[0x49236]=1;x[0x49237]=0x50;x[0x5ccea]=0x5cceb;x[0x4848f]=0x48490;y[0x16]=1;y[0x17]=0x7fffff;y[0x2a]=64;x[0x4c000]=123;x[0x4c001]=456;
  x[part+0x111]=0x20000;x[part+0xf]=1;x[0x53104]=x[0x50c42]=x[0x50b3c]=0xc;
  for(unsigned i=0;i<3;++i){x[part-0x26+8*i]=0x4f51a;x[partY-0x26+8*i]=0x20000;}
  for(unsigned i=0;i<55;++i){const unsigned at=0x50+0x32*i;x[at+0x2b]=int(expanded+0x100*i);y[at+0x2c]=-0x40000;}
  x[0x53c55]=cursor;x[0x53c57]=cursor+512;x[0x53c5c]=program;x[0x548d4]=0x300000;x[0x54145]=1234;
 };
 setup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto fresh=c::process(c::Entry::fresh5340B,r,read,*w,calls,out,&stack,0x12345);allocation_probe::trackAllocations=false;
 if(!fresh)std::cerr<<"fresh status="<<unsigned(fresh.status)<<" endpoint="<<std::hex<<fresh.endpoint<<'\n';
 assert(fresh&&!allocation_probe::allocations&&!calls.count&&out.allocations==1&&!out.initialized&&out.returned&&!out.continuation&&w->latest(0x7c)==int(part)&&w->latest(0x1f3d)==1&&w->latest(expanded+0x33)==0x80002&&w->latest(0x80002+0x14)==0x50&&w->latest(0x49235)==101&&r.r[0]==0x50&&r.r[1]==part&&r.r[4]==partY&&r.m[6]==initial.m[6]);
 setup();x[0x4923e]=0x200000;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto paired=c::process(c::Entry::pair533DE,r,read,*w,calls,out,&stack,0x12345);allocation_probe::trackAllocations=false;
 if(!paired)std::cerr<<"pair status="<<unsigned(paired.status)<<" endpoint="<<std::hex<<paired.endpoint<<'\n';
 assert(paired&&!allocation_probe::allocations&&!calls.count&&out.allocations==2&&out.initialized==2&&w->latest(0x80)==0x82&&w->latest(0xb2)==0x50&&w->latest(0x1000080)==0x200000&&w->latest(0x10000b2)==-0x200000&&w->latest(0x1f3d)==2&&w->latest(expanded+0x33)==0x80002&&w->latest(expanded+0x100+0x33)==0x80019);
 // A real defer stores the complete tag/type/pitch/velocity/timestamp packet;
 // it creates no physical voice and consults no successful onset policy.
 setup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto deferred=c::process(c::Entry::queued53DE9,r,read,*w,calls,out,&stack,0x12345);allocation_probe::trackAllocations=false;
 assert(deferred&&!allocation_probe::allocations&&!calls.count&&out.queued==1&&!out.allocations&&!out.initialized&&w->latest(cursor)==0x123456&&w->latest(cursor+32)==0x100000&&w->latest(cursor+64)==initial.y1&&w->latest(cursor+96)==initial.y0&&w->latest(cursor+128)==1234&&w->latest(cursor+160)==0&&w->latest(0x53c55)==int(cursor+160));
 setup();x[0x48293]=1;assert(c::process(c::Entry::filtered5346B,r,read,*w,calls,out,&stack,0x12345)&&!out.allocations&&!out.initialized&&!out.queued&&!calls.count);
 setup();for(unsigned i=0;i<55;++i)y[0x50+0x32*i+0x2c]=0x50000;
 assert(c::process(c::Entry::single533D5,r,read,*w,calls,out,&stack,0x12345)&&out.skippedAllocations==1&&out.returned&&!out.continuation&&!out.allocations&&!out.initialized&&r.b==c::I(0x533d6)*q&&r.r[0]==0xb0e&&r.y1==0x30000&&r.y0==-0x40000&&w->latest(3)==initial.y1&&w->latest(0x1000003)==initial.y0);
 w->clear();r=initial;assert(c::process(c::Entry::fresh5340B,r,read,*w,calls,out,&stack,0x12345)&&!out.returned&&out.continuation==0x1eef&&out.skippedAllocations==1&&r.b==c::I(0x1ef2)*q);
 w->clear();r=initial;out.allocations=987;assert(c::process(c::Entry::single533D5,r,read,*w,calls,out,nullptr,0x12345).status==c::Status::missingContext&&same(r,initial)&&!w->size()&&out.allocations==987);
 setup();for(unsigned i=1;i<55;++i)y[0x50+0x32*i+0x2c]=0x50000;
 assert(c::process(c::Entry::pair533DE,r,read,*w,calls,out,&stack,0x12345)&&out.allocations==1&&!out.initialized&&out.skippedAllocations==1&&w->latest(expanded+0x33)==0x80002&&w->latest(0x80)==0);
 setup();x[part+0x111]=0;assert(c::process(c::Entry::single533D5,r,read,*w,calls,out,&stack,0x12345)&&out.allocations==1&&out.initialized==1);
 for(unsigned i=0;i<w->size();++i){const auto e=*w->at(i);const auto at=e.address&0xffffffu;assert(at<x.size());if((e.address>>24)==1)y[at]=e.value;else x[at]=e.value;}
 w->clear();r=initial;r.y1=0x3e0000;r.y0=0x300000;
 const auto legato=c::process(c::Entry::legato5348D,r,read,*w,calls,out,&stack,0x12345);
 if(!legato)std::cerr<<"legato status="<<unsigned(legato.status)<<" endpoint="<<std::hex<<legato.endpoint<<'\n';
 assert(legato&&!out.allocations&&out.initialized==1&&w->latest(0x7e)==0x3e0000&&w->latest(0x49235)==102&&w->latest(0x80002+0x10)==-1&&!calls.count);
 setup();x[partY+0x11b]=int(part+0x126);assert(c::process(c::Entry::retained5347D,r,read,*w,calls,out,&stack,0x12345)&&!w->size()&&!out.allocations&&!out.initialized&&r.n[1]==0x126);
 // Actual source admission can fail after phase/heap/physical state has been
 // staged. No alternative callback is tried and none of those stores commit.
 setup();x[0x50b3c]=0;out.allocations=987;assert(c::process(c::Entry::single533D5,r,read,*w,calls,out,&stack,0x12345).status==c::Status::unsupportedCall&&same(r,initial)&&!w->size()&&out.allocations==987&&!calls.count);
 setup();missing=0x53984;assert(c::process(c::Entry::fresh5340B,r,read,*w,calls,out,&stack,0x12345).status==c::Status::missingWord&&same(r,initial)&&!w->size());
 setup();while(w->size()<w->capacity()-2)assert(w->stage(9,7));const auto kept=w->size();assert(c::process(c::Entry::fresh5340B,r,read,*w,calls,out,&stack,0x12345).status==c::Status::capacity&&same(r,initial)&&w->size()==kept&&w->latest(9)==7);
 setup();assert(c::process(c::Entry::single533D5,r,read,*w,calls,out,&stack,0x12345,1).status==c::Status::invalidInput&&same(r,initial)&&!w->size());
 setup();x[0x46eb0]=0x500001;arp::Result arpeggiator;
 assert(arp::process(arp::Entry::on515A3,r,read,*w,calls,arpeggiator,4096,&stack,0x12345)==arp::Status::applied&&!calls.count&&!arpeggiator.callbacks&&arpeggiator.noteOns==1&&arpeggiator.onset.allocations==1&&arpeggiator.onset.initialized==1&&arpeggiator.onset.entryStackKnown&&arpeggiator.onset.entryStack.size==2&&arpeggiator.onset.entryStack.top[0]==0x1ef2&&w->latest(partY+0x9a)==0x500001);
 setup();for(unsigned i=0;i<55;++i)y[0x50+0x32*i+0x2c]=0x50000;
 assert(arp::process(arp::Entry::on515A3,r,read,*w,calls,arpeggiator,4096,&stack,0x12345)==arp::Status::applied&&!calls.count&&!arpeggiator.callbacks&&arpeggiator.onset.skippedAllocations==1&&r.b==c::I(0x533d6)*q);
 setup();assert(c::process(c::Entry(0),r,read,*w,calls,out,&stack,0x12345).status==c::Status::invalidInput&&same(r,initial)&&!w->size());
 std::cout<<"PASS native onset literal physical/work/peer links, real defer packet and caller skip, first-only pair exhaustion, native source join, late source/heap/context/capacity/budget rollback and zero allocations, built-in arp onset with actual context and rejecting external policy\n";
}
