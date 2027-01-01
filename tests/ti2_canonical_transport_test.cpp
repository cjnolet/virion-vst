#include <virion/ti2_canonical_transport.hpp>
#include <virion/ti2_canonical_boot_defaults.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_transport;namespace bus=virion::ti2::canonical_bus;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 constexpr c::I q=0x1000000;std::map<unsigned,int>memory;
 const auto set=[&](c::Space s,unsigned at,int value){memory[*bus::key(s,at)]=value;};
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=bus::key(s,at);if(!key)return {};const auto f=memory.find(*key);return f==memory.end()?std::nullopt:std::optional<int>{f->second};};
 const auto ky=[](unsigned at){return *bus::key(c::Space::y,at);};
 set(c::Space::x,0x5f158,123);set(c::Space::x,0x5f159,1);
 c::Registers initial;initial.m.fill(0xffffff);auto r=initial;auto w=std::make_unique<c::Journal>();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto zero=c::process(c::Entry::start540D3,r,read,*w);allocation_probe::trackAllocations=false;
 assert(zero==c::Status::applied&&!allocation_probe::allocations&&w->latest(0x5f158)==0&&w->latest(0x5f159)==0&&w->latest(0x5f15a)==0&&r.a==0&&r.b==0&&r.x0==0);
 w->clear();r=initial;set(c::Space::x,0x5f159,0);assert(c::process(c::Entry::start540D3,r,read,*w)==c::Status::applied&&w->latest(0x5f158)==123&&r.a==123*q);
 w->clear();r=initial;r.a=q;set(c::Space::y,0x53eba,1);set(c::Space::y,0x53ebb,100);
 assert(c::process(c::Entry::start540D3,r,read,*w)==c::Status::applied&&w->size()==1&&w->latest(0x5f15a)==0x158&&r.a==0&&r.b==100*q&&r.x0==0x158);
 w->clear();r=initial;r.a=q;set(c::Space::x,0x5f159,1);assert(c::process(c::Entry::start540D3,r,read,*w)==c::Status::applied&&w->latest(0x5f158)==0&&w->latest(0x5f15a)==0);
 w->clear();r=initial;set(c::Space::y,0x53eba,0);set(c::Space::y,0x53ebb,0x88);assert(c::process(c::Entry::pulse540D6,r,read,*w)==c::Status::applied&&!w->size()&&r.a==0&&r.b==0x88*q);
 w->clear();r=initial;r.a=123*q+0xabcdef;const auto resetInput=r;set(c::Space::y,0x53ebd,77);set(c::Space::y,0x17,0x7fffff);
 assert(c::process(c::Entry::reset53FEB,r,read,*w)==c::Status::applied&&w->size()==12&&w->latest(ky(0x53eb7))==123&&w->latest(ky(0x53eb8))==-0x543211&&w->latest(ky(0x53ebc))==77&&w->latest(ky(0x53ec6))==0x7fffff&&r.a==resetInput.a);
 w->clear();r=initial;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto cleared=c::process(c::Entry::clear5F410,r,read,*w);allocation_probe::trackAllocations=false;
 assert(cleared==c::Status::applied&&!allocation_probe::allocations&&w->size()==112&&r.r[4]==0x5f1f5&&r.a==0&&w->latest(0x5f1a6)==0&&w->latest(0x5f1e5)==0&&w->latest(0x5f225)==0&&w->latest(0x5f1f6)==0&&!w->latest(0x5f1e6));
 // At zero smoothing gain and zero derivative the original preserves the
 // measured period and phase, while clearing elapsed and transient errors.
 for(unsigned at=0x53eb3;at<=0x53ecb;++at)set(c::Space::y,at,0);
 set(c::Space::y,0x53eb3,100);set(c::Space::y,0x53eb4,12345);set(c::Space::y,0x53ebc,0x400000);set(c::Space::y,0x53ebd,0x400000);set(c::Space::y,0x53ec9,0x400000);set(c::Space::y,0x16,1);
 w->clear();r=initial;assert(c::process(c::Entry::smooth53F92,r,read,*w)==c::Status::applied&&w->latest(ky(0x53ebd))==0x400000&&w->latest(ky(0x53ebe))==0&&w->latest(ky(0x53eb5))==100&&w->latest(ky(0x53eb6))==12345&&w->latest(ky(0x53ebb))==0&&w->latest(ky(0x53ec6))==0&&r.a==0&&r.b==0);
 // Failed reads after the start pulse has staged several actual stores must
 // roll back every store and the complete represented register carrier.
 w->clear();r=initial;r.a=q;const auto before=r;set(c::Space::y,0x53eba,0);set(c::Space::y,0x53ebb,0x158);memory.erase(ky(0x53ec5));assert(c::process(c::Entry::start540D3,r,read,*w)==c::Status::missingWord&&same(r,before)&&!w->size());set(c::Space::y,0x53ec5,0);
 w->clear();r=initial;while(w->size()<w->capacity()-111)assert(w->stage(9,7));const auto kept=w->size();assert(c::process(c::Entry::clear5F410,r,read,*w)==c::Status::capacity&&same(r,initial)&&w->size()==kept&&w->latest(9)==7);
 w->clear();r=initial;assert(c::process(c::Entry(0),r,read,*w)==c::Status::invalidInput&&same(r,initial)&&!w->size());r.m[4]=0x1000000;const auto bad=r;assert(c::process(c::Entry::clear5F410,r,read,*w)==c::Status::invalidInput&&same(r,bad)&&!w->size());
 // Exercise the actual catalog callback owner with active transport data,
 // rather than qualifying only its original zero-start boot configuration.
 namespace b=virion::ti2::canonical_boot_defaults;
 set(c::Space::y,0x48479,0x78000);set(c::Space::y,0x482e6,0x74040);set(c::Space::x,0x78000,0x10000);set(c::Space::x,0x78001,0x540d3);set(c::Space::y,0x53eba,1);set(c::Space::y,0x53ebb,100);set(c::Space::x,0x5f159,0);
 b::Cursor cursor{b::Stage::firstCatalog,0};b::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;b::Result output;auto catalogWrites=std::make_unique<b::Journal>();r=initial;
 assert(b::step(cursor,r,read,*catalogWrites,output,stack,0x12345)==b::Status::applied&&output.callback==0x540d3&&cursor.callbacks==1&&catalogWrites->latest(0x5f15a)==0x158&&r.r[1]==0x74040&&r.r[4]==0x741a9);
 std::cout<<"PASS native transport literal stop/start guards, period/phase reset and smoothing, exact112-word clear and returned AGU, early/late/capacity/input rollback and zero allocations and active cold-catalog binding\n";
}
