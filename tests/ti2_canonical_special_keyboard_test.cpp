#include <virion/ti2_canonical_special_keyboard.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_special_keyboard;namespace bus=virion::ti2::canonical_bus;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 std::map<unsigned,int>memory;auto writes=std::make_unique<c::Journal>();c::Registers initial;initial.m.fill(0xffffff);initial.y1=0x260000;initial.y0=0x400000;initial.a=123;initial.b=-456;auto r=initial;
 const auto set=[&](c::Space s,unsigned at,int value){memory[*bus::key(s,at)]=value;};const auto x=[&](unsigned at,int value){set(c::Space::x,at,value);};const auto y=[&](unsigned at,int value){set(c::Space::y,at,value);};
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto k=bus::key(s,at);if(!k)return {};const auto f=memory.find(*k);return f==memory.end()?std::nullopt:std::optional<int>{f->second};};
 const auto setup=[&](int note){writes->clear();memory.clear();r=initial;r.y1=note;x(0x54132,0x79000);x(0x5eead,0x79000);x(3,note);y(3,initial.y0);y(0x16,1);y(0x17,0x7fffff);};
 setup(0x260000);allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto enabled=c::process(c::Entry::on5EF93,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(enabled==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x5eeb2)==0x10000&&r.y1==0x260000&&r.y0==initial.y0);
 setup(0x260000);assert(c::process(c::Entry::off5EFA0,r,read,*writes)==c::Status::applied&&writes->latest(0x5eeb2)==0);
 setup(0x240000);y(0x53ebb,0);y(0x53eba,0);x(0x5f159,0);assert(c::process(c::Entry::on5EF93,r,read,*writes)==c::Status::applied&&writes->latest(0x5f15a)==0x158&&r.y1==0x240000&&r.y0==initial.y0);
 setup(0x280000);x(0x53ec1,0x400000);x(0x5eeb1,-0x800000);x(0x5eeac,0x1234);
 assert(c::process(c::Entry::on5EF93,r,read,*writes)==c::Status::applied&&writes->latest(0x5eeb4)==0x3000&&writes->latest(0x5eeb1)==0x280000&&writes->latest(0x5eeaf)==0x1234&&writes->latest(0x5eeb0)==0x1234&&writes->latest(0x5eeb3)==1&&writes->latest(0x5eeb5)==0x7fffff&&writes->latest(0x5eeb6)==0&&r.y1==0x280000&&r.y0==initial.y0);
 setup(0x280000);x(0x5eeb1,0x280000);assert(c::process(c::Entry::off5EFA0,r,read,*writes)==c::Status::applied&&writes->latest(0x5eeb1)==-0x800000&&writes->latest(0x5eeaf)==0&&writes->latest(0x5eeb0)==0&&writes->latest(0x5eeb6)==0x7fffff&&writes->latest(0x5eeb5)==0);
 for(unsigned kind=0;kind<3;++kind){setup(0);x(0x5f04a,kind?0x7fffff:0);x(0x5f04b,kind==2?0x7fffff:0);assert(c::process(c::Entry::flags5F071,r,read,*writes)==c::Status::applied&&writes->latest(0x5f04c)==(kind==1?0:0x7fffff)&&writes->latest(0x5f04d)==(kind==1?0x7fffff:0));}
 setup(0x280000);x(0x5eead,0x79001);auto expected=r;expected.a=c::I(r.y1)*0x1000000;expected.x0=0x79000;assert(c::process(c::Entry::on5EF93,r,read,*writes)==c::Status::applied&&same(r,expected)&&!writes->size());
 setup(0x280000);x(0x53ec1,0x400000);const auto before=r;assert(c::process(c::Entry::on5EF93,r,read,*writes)==c::Status::missingWord&&same(r,before)&&!writes->size());
 setup(0x300000);y(0x43,0x400000);const auto curveBefore=r;assert(c::process(c::Entry::on5EF93,r,read,*writes)==c::Status::missingWord&&same(r,curveBefore)&&!writes->size());
 setup(0x260000);while(writes->size()<writes->capacity())assert(writes->stage(9,7));const auto fullBefore=r;assert(c::process(c::Entry::on5EF93,r,read,*writes)==c::Status::capacity&&same(r,fullBefore)&&writes->size()==writes->capacity()&&writes->latest(9)==7);
 setup(0x260000);const auto invalidBefore=r;assert(c::process(c::Entry(0),r,read,*writes)==c::Status::invalidInput&&same(r,invalidBefore)&&!writes->size());
 std::cout<<"PASS native special-keyboard literal transport and special flags, divided period/activation and release ownership, selected-program guard, late curve/memory/capacity/input rollback and zero allocation\n";
}
