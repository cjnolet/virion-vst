#include "virion/ti2_canonical_fixed_filter_nodes.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::canonical_fixed_filter_nodes;namespace cm=virion::ti2::canonical_memory;
int main(){
 cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
 const auto seed=[&](cm::Area a,unsigned at,int value){assert(memory.write(a,at,value)==cm::Status::applied);};
 seed(cm::Area::x,0x75000,0x76000);seed(cm::Area::x,0x75001,0x77000);
 for(unsigned i=2;i<9;++i)seed(cm::Area::x,0x75000+i,0);
 seed(cm::Area::y,0x26,1);seed(cm::Area::y,0x27,0);
 for(unsigned i=0;i<5;++i)seed(cm::Area::y,0x38+i,i?0:0x400000);
 for(unsigned i=0;i<4;++i){seed(cm::Area::x,0x76000+i,int(i+1)*123);seed(cm::Area::x,0x77000+i,-9);}
 unsigned missing=0xffffffffu;const auto read=[&](f::Space s,unsigned at)->std::optional<int>{return at==missing?std::nullopt:memory.read(s,at);};
 f::Context context;context.r3=0x75000;context.modifiers.fill(0xffffff);f::Journal writes;f::Result result{99,88,77,66,55};
 for(auto entry:{f::Entry::firstOrder,f::Entry::firstOrderAdd,f::Entry::biquad,f::Entry::scaledBiquad}){
  const unsigned histories=entry==f::Entry::firstOrder||entry==f::Entry::firstOrderAdd?2:entry==f::Entry::biquad?4:6;
  for(unsigned i=0;i<histories;++i)seed(cm::Area::x,context.r3+2+i,0);
  seed(cm::Area::x,context.r3+2+histories,0x1ef2);
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=f::process(entry,context,read,writes,result);allocation_probe::trackAllocations=false;
  assert(status==f::Status::applied&&!allocation_probe::allocations&&result.r3==context.r3+histories+3&&result.nextEntry==0x1ef2&&result.frames==4);
  for(unsigned i=0;i<4;++i)assert(writes.latest(0x77000+i)==int((i+1)*123*(entry==f::Entry::scaledBiquad?32:1))-(entry==f::Entry::firstOrderAdd?9:0));
  writes.clear();
 }
 missing=0x76003;result={99,88,77,66,55};assert(f::process(f::Entry::scaledBiquad,context,read,writes,result)==f::Status::missingWord&&!writes.size()&&result.r3==99&&result.nextEntry==88);missing=0xffffffffu;
 while(writes.size()<writes.capacity())assert(writes.stage(0x90000,0));const auto count=writes.size();assert(f::process(f::Entry::scaledBiquad,context,read,writes,result)==f::Status::capacity&&writes.size()==count&&result.r3==99);writes.clear();
 seed(cm::Area::x,0x75001,0x75000);assert(f::process(f::Entry::scaledBiquad,context,read,writes,result)==f::Status::unsupportedOverlap&&!writes.size());
 seed(cm::Area::x,0x75001,0x76000);assert(f::process(f::Entry::scaledBiquad,context,read,writes,result)==f::Status::applied&&writes.latest(0x76000)==3936);writes.clear();
 context.modifiers[3]=3;assert(f::process(f::Entry::scaledBiquad,context,read,writes,result)==f::Status::unsupportedAddressing&&!writes.size());
 std::cout<<"PASS canonical first/first-add/second/scaled filter records, live coefficient/history mapping, exact in-place buffers, missing/capacity/overlap/address rollback and zero allocations\n";
}
