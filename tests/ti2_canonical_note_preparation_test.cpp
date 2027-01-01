#include <virion/ti2_canonical_note_preparation.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_note_preparation;namespace bus=virion::ti2::canonical_bus;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 constexpr unsigned part=0x74040,physical=0x50,expanded=0x88000,work=0x90000;constexpr c::I q=0x1000000;std::map<unsigned,int>memory;
 const auto set=[&](c::Space s,unsigned at,int value){memory[*bus::key(s,at)]=value;};const auto ky=[](unsigned at){return *bus::key(c::Space::y,at);};
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto k=bus::key(s,at);if(!k)return {};const auto f=memory.find(*k);return f==memory.end()?std::nullopt:std::optional<int>{f->second};};
 for(unsigned i=0;i<80;++i)set(c::Space::x,0x49a62+i,0);set(c::Space::x,0x49a61,10);set(c::Space::x,physical+0x2b,expanded);
 for(unsigned slot:{1u,4u}){const unsigned at=0x49a62+5*slot;set(c::Space::x,at,slot==1?5:9);set(c::Space::x,at+1,part);set(c::Space::x,at+2,0x11);set(c::Space::x,at+3,0x22);set(c::Space::x,at+4,0x33);}
 c::Registers initial;initial.m.fill(0xffffff);initial.r[0]=physical;initial.r[1]=part;initial.r[4]=part+0x169;initial.r[5]=0x12345;auto r=initial;auto w=std::make_unique<c::Journal>();c::Result out;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto hit=c::process(c::Entry::phase5305F,r,read,*w,out);allocation_probe::trackAllocations=false;
 assert(hit==c::Status::applied&&!allocation_probe::allocations&&out.returned&&!out.continuation&&w->latest(0x49a61)==12&&w->latest(0x49a62+5*4)==0&&w->latest(physical+0x1a)==0x11&&w->latest(ky(physical+0x20))==0x22&&w->latest(expanded+5)==0x33&&r.r[2]==0x49ab2&&r.n[2]==5&&r.r[4]==part+0x169&&r.r[5]==expanded&&r.a==12*q&&r.b==c::I(part)*q);
 w->clear();r=initial;c::Result untouched{777,false};memory.erase(0x49a62+5*4+3);assert(c::process(c::Entry::phase5305F,r,read,*w,untouched)==c::Status::missingWord&&same(r,initial)&&!w->size()&&untouched.continuation==777&&!untouched.returned);set(c::Space::x,0x49a62+5*4+3,0x22);
 for(unsigned i=0;i<16;++i)set(c::Space::x,0x49a62+5*i,0);set(c::Space::x,0x4c000,0x1000);set(c::Space::x,0x4c001,0x200);
 assert(c::process(c::Entry::phase5305F,r,read,*w,out)==c::Status::applied&&w->latest(physical+0x1a)==0x1200&&w->latest(ky(physical+0x20))==0x1400&&w->latest(expanded+5)==0x1600&&w->latest(0x4c000)==0x1600&&w->latest(ky(0x46ac3))==0x1600);
 w->clear();r=initial;set(c::Space::x,part+0xf,0);set(c::Space::y,0x4848f,0x484a0);for(unsigned i=0;i<16;++i)set(c::Space::x,0x48490+i,int(100+i));
 assert(c::process(c::Entry::activation52F8A,r,read,*w,out)==c::Status::applied&&r.a==100*q&&r.r[2]==0x48491&&r.r[5]==initial.r[5]&&w->latest(ky(0xe))==int(initial.r[5])&&w->latest(ky(0x4848f))==0x48491);
 w->clear();r=initial;set(c::Space::x,part+0xf,123);memory.erase(0x4848f);assert(c::process(c::Entry::activation52F8A,r,read,*w,out)==c::Status::applied&&!w->size()&&r.a==123*q&&r.r[5]==initial.r[5]);
 w->clear();r=initial;set(c::Space::x,0x5ccea,0x5ccfb);set(c::Space::x,0x5cceb,234);assert(c::process(c::Entry::activation5CCDB,r,read,*w,out)==c::Status::applied&&r.a==234*q&&r.r[2]==0x5ccec&&r.r[5]==0x5cceb&&w->latest(0x5ccea)==0x5ccec);
 w->clear();r=initial;for(auto item:std::array<std::pair<unsigned,int>,7>{{{0x53983,0x80000},{0x53984,0x10000},{0x53b03,0x53983},{0x53b04,0x53985},{0x53b05,0x53b03},{0x53b06,0x10000},{0x1f8a,0}}})set(c::Space::x,item.first,item.second);
 assert(c::process(c::Entry::allocate5442F,r,read,*w,out)==c::Status::applied&&w->latest(0x54135)==0x80002&&w->latest(0x1f8a)==0x80000&&w->latest(0x80000)==23&&w->latest(0x80001)==0&&w->latest(0x53983)==0x80017&&w->latest(0x53b06)==0x10000-23&&r.y1==0x80002&&r.y0==21);
 // Qualify all three placements with literal saved work fields, rather than
 // merely checking that the shared admission helper returns success.
 for(unsigned kind=0;kind<3;++kind){
  w->clear();r=initial;for(unsigned at=0x1f77;at<=0x1f8b;++at)set(c::Space::x,at,0);
  for(unsigned at:{0x1f3eu,0x1f40u,0x1f44u,0x1f46u,0x1f47u,0x54141u,0x548d8u,0x1f5bu,0x54144u,0x54142u,0x545fcu,0x548dbu,0x548d5u,0x55248u})set(c::Space::x,at,0);
  set(c::Space::x,0x1f3b,kind==2?0x80000:0x30000);set(c::Space::x,0x54135,work);set(c::Space::x,0x54145,kind==1?0x20000:0x10000);set(c::Space::x,0x55865,0x10000);set(c::Space::y,0x2a,64);set(c::Space::x,0x1f52,20);set(c::Space::x,0x548cf,0x100000);set(c::Space::x,0x548d4,0x300000);
  assert(c::process(c::Entry::admit546A7,r,read,*w,out)==c::Status::applied&&w->latest(work+8)==int((5+kind)*0x10000)&&w->latest(0x1f89)==(kind==0?20:kind==1?84:0x10000));
  if(kind==2)assert(w->latest(0x54141)==1&&w->latest(0x1f46)==int(work)&&w->latest(0x1f47)==int(work));else assert(w->latest(0x1f3e)==1&&w->latest(0x1f44)==int(work));
 }
 w->clear();r=initial;r.r[5]=expanded;set(c::Space::x,expanded+0x33,work);set(c::Space::x,part+0x126,0x79000);set(c::Space::x,0x54133,0x79000);set(c::Space::x,0x1f3a,0x100000);set(c::Space::x,0x1f3c,2);set(c::Space::y,work+7,0x10000);set(c::Space::y,work+8,0x10000);
 assert(c::process(c::Entry::retriggerPrefix564B4,r,read,*w,out)==c::Status::applied&&!out.returned&&out.continuation==0x564cb&&w->latest(work+0x10)==-1&&w->latest(work+0xd)==0&&w->latest(0x1f3c)==3&&w->latest(work+7)==0x40000&&w->latest(work+8)==0x40000&&r.r[1]==part&&r.r[5]==work);
 w->clear();r=initial;memory.erase(0x53984);assert(c::process(c::Entry::allocate5442F,r,read,*w,untouched)==c::Status::missingWord&&same(r,initial)&&!w->size()&&untouched.continuation==777);
 while(w->size()<w->capacity()-20)assert(w->stage(9,7));const auto kept=w->size();assert(c::process(c::Entry::allocate5442F,r,read,*w,untouched)==c::Status::capacity&&same(r,initial)&&w->size()==kept&&w->latest(9)==7&&untouched.continuation==777);
 w->clear();r=initial;assert(c::process(c::Entry(0),r,read,*w,untouched)==c::Status::invalidInput&&same(r,initial)&&!w->size());
 std::cout<<"PASS native preparation literal newest cache/RNG/phase/activation/heap and three work placements, AGU/register outputs, missing/late/capacity/input rollback and zero allocations\n";
}
