#include "virion/ti2_canonical_filter_coefficient_nodes.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace f=virion::ti2::canonical_filter_coefficient_nodes;namespace cm=virion::ti2::canonical_memory;
int main(){
 cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
 const auto seed=[&](cm::Area s,unsigned at,int v){assert(memory.write(s,at,v)==cm::Status::applied);};
 seed(cm::Area::x,0x73000,0);seed(cm::Area::x,0x73001,0x100000);seed(cm::Area::x,0x73002,0x200000);seed(cm::Area::y,0x43,0);
 for(unsigned i:{0u,1u}){seed(cm::Area::y,0x5988e + i,0x200000);seed(cm::Area::y,0x5988e + 129+i,0x100000);seed(cm::Area::y,0x59990+i,0x100000);seed(cm::Area::y,0x59990+129+i,0x100000);seed(cm::Area::y,0x5a6aa+i,0x200000);seed(cm::Area::y,0x5a75f+i,0x123456);}
 const auto record=[&](std::initializer_list<int> values){unsigned at=0x75000;for(int v:values)seed(cm::Area::x,at++,v);};
 unsigned missing=0xffffffffu;const auto read=[&](f::Space s,unsigned at)->std::optional<int>{return at==missing?std::nullopt:memory.read(s,at);};
 f::Context context;context.r3=0x75000;context.modifiers.fill(0xffffff);f::Journal writes;f::Result result{99,88};
 record({0x73000,0x73002,0x4594c8,0x1ef2});
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto status=f::process(f::Entry::firstOrder,context,read,writes,result);allocation_probe::trackAllocations=false;
 assert(status==f::Status::applied&&!allocation_probe::allocations&&writes.size()==6&&result.r3==0x75004&&result.nextEntry==0x1ef2);
 constexpr std::array<unsigned,6> firstOrder{{0x34,0x38,0x39,0x3a,0x38,0x39}};for(unsigned i=0;i<firstOrder.size();++i)assert(writes.at(i)->address==(0x1000000u|firstOrder[i]));
 assert(writes.latest(0x1000038)==0x40000&&writes.latest(0x1000039)==0x40000&&writes.latest(0x100003a)==0x100000);writes.clear();
 record({0x73000,0x73001,0x73002,0x4595f1,0x1ef2});
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;status=f::process(f::Entry::biquad,context,read,writes,result);allocation_probe::trackAllocations=false;
 assert(status==f::Status::applied&&!allocation_probe::allocations&&writes.size()==6&&result.r3==0x75005);
 constexpr std::array<unsigned,6> secondOrder{{0x34,0x3c,0x3b,0x39,0x38,0x3a}};for(unsigned i=0;i<secondOrder.size();++i)assert(writes.at(i)->address==(0x1000000u|secondOrder[i]));
 assert(writes.latest(0x1000038)==0x24000&&writes.latest(0x1000039)==0x48000&&writes.latest(0x100003b)==0xc0000&&writes.latest(0x100003c)==0x100000);writes.clear();
 missing=0x59990+129;result={99,88};assert(f::process(f::Entry::biquad,context,read,writes,result)==f::Status::missingWord&&!writes.size()&&result.r3==99);missing=0xffffffffu;
 record({0x73000,0x73002,0x459999,0x1ef2});assert(f::process(f::Entry::firstOrder,context,read,writes,result)==f::Status::unsupportedCallback&&!writes.size()&&result.r3==99);
 record({0x73000,0x73002,0x4594c8,0x1ef2});dsp_lab::runtime::IndexedWriteJournal<int,unsigned,3> small;assert(f::process(f::Entry::firstOrder,context,read,small,result)==f::Status::capacity&&!small.size()&&result.r3==99);
 seed(cm::Area::x,0x73002,0x654321);record({0x73000,0x73001,0x73002,0x50000,0x73004,0x73005,0x1ef2});assert(f::process(f::Entry::coordinate,context,read,writes,result)==f::Status::applied&&writes.size()==2&&writes.at(0)->address==0x73005&&writes.at(1)->address==0x73004&&writes.latest(0x73005)==0x654321&&writes.latest(0x73004)==0x123456);
 std::cout<<"PASS native coefficient/coordinate records, live table views, actual ordered overwrite events, discarded-row presence, missing/callback/capacity rollback and zero allocations\n";
}
