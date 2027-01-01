#include <virion/ti2_canonical_key_scale.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <map>
#include <memory>
#include <iostream>
namespace c=virion::ti2::canonical_key_scale;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int>memory{{0x485a4,0}};unsigned missing=0;
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(s,at);if(!key)return {};const auto found=memory.find(*key);if(found==memory.end())missing=*key;return found==memory.end()?std::nullopt:std::optional<int>{found->second};};
 c::Registers initial;initial.m.fill(0xffffff);auto r=initial;auto writes=std::make_unique<c::Journal>();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=c::process(c::Entry::control53319,r,read,*writes);allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x485a4)==0&&writes->latest(0x485a5)==0x7fffff&&writes->latest(0x485a6)==0&&writes->latest(0x49b3e)==0&&writes->latest(0x49b5b)==0);
 writes->clear();r=initial;memory.clear();assert(c::process(c::Entry::control53319,r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());
 // Literal initialization owns exactly128 key identities and three histories.
 assert(c::process(c::Entry::initialize53285,r,read,*writes)==c::Status::applied&&writes->latest(0x49ab2)==0&&writes->latest(0x49b31)==0x7f0000&&writes->latest(0x49b32)==0&&writes->latest(0x49b3e)==0&&writes->latest(0x49b5b)==0);
 writes->clear();r=initial;memory[0x485a3]=-0x10000;memory[0x485a4]=1;memory[0x485a6]=0;memory[0x485a7]=-1;memory[0x485a8]=0;memory[0x485a9]=0;memory[0x48b03]=0x71000;memory[0x48b04]=0x71000;
 for(unsigned i=0;i<12;++i){memory[0x49b3e +i]=0;memory[0x49b32+i]=100+int(i);memory[0x71000+i]=int(i+1)*0x10000;}
 initial.y1=0x3c0000;initial.y0=0x640000;r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto on=c::process(c::Entry::on53292,r,read,*writes);allocation_probe::trackAllocations=false;
 if(on!=c::Status::applied)std::cerr<<"on status="<<unsigned(on)<<" missing="<<std::hex<<missing<<'\n';
 assert(on==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x485a6)==1&&writes->latest(0x49b3e)==1&&writes->latest(0x49b32)==5&&r.y1==initial.y1&&r.y0==initial.y0&&r.m[5]==initial.m[0]);
 for(unsigned i=0;i<12;++i){assert(writes->latest(0x49b50+i)==int(i+1)*0x10000);if(i)assert(writes->latest(0x49b32+i)==100+int(i));}
 const auto publish=[&](){for(std::size_t i=0;i<writes->size();++i){const auto*entry=writes->at(i);assert(entry);memory[entry->address]=entry->value;}writes->clear();};publish();
 initial.y1=0x3d0000;r=initial;
 assert(c::process(c::Entry::on53292,r,read,*writes)==c::Status::applied&&writes->latest(0x485a6)==3&&writes->latest(0x49b3f)==1&&writes->latest(0x49b32)==5&&writes->latest(0x49b33)==10);publish();
 r=initial;assert(c::process(c::Entry::on53292,r,read,*writes)==c::Status::applied&&writes->latest(0x49b3f)==2&&!writes->latest(0x485a6)&&!writes->latest(0x49b50));publish();
 r=initial;assert(c::process(c::Entry::off532AF,r,read,*writes)==c::Status::applied&&writes->latest(0x49b3f)==1&&!writes->latest(0x485a6));publish();
 r=initial;assert(c::process(c::Entry::off532AF,r,read,*writes)==c::Status::applied&&writes->latest(0x49b3f)==0&&writes->latest(0x485a6)==1&&!writes->latest(0x49b50));publish();
 initial.y1=0x3c0000;r=initial;assert(c::process(c::Entry::off532AF,r,read,*writes)==c::Status::applied&&writes->latest(0x49b3e)==0&&writes->latest(0x485a6)==0);publish();
 // A previous, unpublished onset is part of the same physical memory epoch.
 r=initial;assert(writes->stage(0x485a6,1)&&writes->stage(0x49b3e,1));memory.erase(0x485a8);
 assert(c::process(c::Entry::on53292,r,read,*writes)==c::Status::applied&&writes->latest(0x49b3e)==2&&writes->latest(0x485a6)==1&&!writes->latest(0x49b50));writes->clear();r=initial;
 assert(c::process(c::Entry::on53292,r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());memory[0x485a8]=0;
 assert(c::process(c::Entry::on53292,r,read,*writes,0)==c::Status::budgetExceeded&&same(r,initial)&&!writes->size());
 // Fail after initialization but before profile publication, then after a
 // late ordered-store capacity failure. Neither may leak an initialization.
 memory[0x485a3]=0;memory.erase(0x48b03);
 assert(c::process(c::Entry::on53292,r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());memory[0x48b03]=0x71000;memory[0x485a3]=-0x10000;
 while(writes->size()<writes->capacity()-7)assert(writes->stage(9,7));const auto retained=writes->size();
 assert(c::process(c::Entry::on53292,r,read,*writes)==c::Status::capacity&&same(r,initial)&&writes->size()==retained&&writes->latest(9)==7);writes->clear();
 r.m[0]=0x1000000;const auto invalid=r;assert(c::process(c::Entry::on53292,r,read,*writes)==c::Status::invalidInput&&same(r,invalid)&&!writes->size());
 r=initial;assert(c::process(c::Entry(0),r,read,*writes)==c::Status::invalidInput&&same(r,initial)&&!writes->size());
 std::cout<<"PASS native key-scale literal initialization/profile rotation/mask/count/amounts, duplicate on/off, pending epoch, early/late/capacity/missing/budget/input rollback and zero allocation\n";
}
