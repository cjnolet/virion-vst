#include "virion/ti2_canonical_note_flush.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace n=virion::ti2::note_flush;
int main(){
 std::map<unsigned,n::Word> bank;
 for(unsigned i=0;i<112;++i)bank[0x49951+i]=0;
 bank[0x49951]=0x10000;bank[0x49953]=0x72040;bank[0x49954]=0x47b54;bank[0x49956]=0x50000;
 const auto read=[&](n::Space s,unsigned at)->std::optional<n::Word>{auto i=bank.find(virion::ti2::wave_cache::key(s,at));return i==bank.end()?std::nullopt:std::optional<n::Word>(i->second);};
 n::Registers original{0x72040,0x721a9,12,13,14,0x3c0000,0x640000,0xffffff};
 original.m4=0xffffff;original.m0=-1;original.m1=-1;original.r3=0x12345;original.r6=0x34567;original.m6=63;
 auto r=original;n::Journal writes;assert(writes.stage(0x70000,7));unsigned calls=0;
 const auto callback=[&](n::Registers& actual,unsigned descriptor,const auto& current,n::Journal& pending){
  ++calls;assert(descriptor==0x47b54&&actual.r5==0x49952&&actual.n5==2&&actual.y0==0x50000);
  assert(current(n::Space::x,0x49951)==0&&current(n::Space::x,0x49955)==0x50000);
  return pending.stage(0x70001,9);
 };
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=n::process(r,read,writes,callback);
 allocation_probe::trackAllocations=false;
 assert(r.m0==original.m0&&r.m1==original.m1&&r.r3==original.r3&&r.r6==original.r6&&r.m6==original.m6);
 assert(status==n::Status::applied&&!allocation_probe::allocations&&calls==1&&r.r5==0x499c1&&r.n5==2&&r.y0==original.y0&&r.y1==original.y1&&writes.latest(0x70001)==9);
 auto absent=original;absent.r2.reset();n::Journal emptyJournal;
 const auto emptyRead=[](n::Space,unsigned)->std::optional<n::Word>{return 0;};
 const auto never=[](auto&,unsigned,const auto&,auto&)->bool{assert(false);return false;};
 assert(n::process(absent,emptyRead,emptyJournal,never)==n::Status::applied&&!absent.r2&&absent.r5==0x499c1);
 auto copy=writes;assert(copy.stage(0x70001,10)&&writes.latest(0x70001)==9);
 auto same=[&](const n::Registers& v){return v.r1==original.r1&&v.r4==original.r4&&v.r2==original.r2&&v.r5==original.r5&&v.n5==original.n5&&v.y1==original.y1&&v.y0==original.y0&&v.m5==original.m5;};
 const auto missing=[&](n::Space s,unsigned at)->std::optional<n::Word>{if(at==0x49951+15*7+2)return {};return read(s,at);};
 writes.clear();assert(writes.stage(0x70000,7));r=original;assert(n::process(r,missing,writes,callback)==n::Status::missingWord&&same(r)&&writes.size()==1);
 r=original;const auto reject=[](auto&,unsigned,const auto&,auto&)->bool{return false;};assert(n::process(r,read,writes,reject)==n::Status::receiver&&same(r)&&writes.size()==1);
 r=original;const auto redirect=[](auto&,unsigned,const auto&,auto& journal)->bool{return journal.stage(0x481a2,0xbffff);};assert(n::process(r,read,writes,redirect)==n::Status::invalidAddress&&same(r)&&writes.size()==1);
 r=original;r.m5=0x1000000;const auto bad=r;assert(n::process(r,read,writes,callback)==n::Status::invalidRegister&&r.r5==bad.r5&&writes.size()==1);
 r=original;r.m1=0x800000;assert(n::process(r,read,writes,callback)==n::Status::invalidRegister&&r.m1==0x800000&&writes.size()==1);
 while(writes.size()<writes.capacity()-1)assert(writes.stage(0x70000,7));r=original;assert(n::process(r,read,writes,callback)==n::Status::capacity&&same(r)&&writes.size()==writes.capacity()-1);
 std::cout<<"PASS canonical51AA9 shared-journal prefix visibility, exact ordinary output registers, sparse reads, late missing/receiver/address/capacity rollback, copies and zero allocations\n";
}
