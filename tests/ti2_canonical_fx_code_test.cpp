#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace g=virion::ti2::canonical_threaded_fx_graph;
namespace c=virion::ti2::canonical_fx_code;
static bool same(const g::Registers&a,const g::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 auto engine=std::make_unique<virion::Engine>();c::Bindings code;
 assert(!code.add(0x123456,0x12000,23)&&!code.size());
 assert(!code.add(0x5ee65,0x12000,24)&&!code.add(0x5ee65,0,23)&&!code.add(0x5ee65,0xbfff0,23));
 assert(code.add(0x5ee65,0x12000,23)&&code.add(0x5ee65,0x12000,23)&&code.size()==1);
 assert(!code.add(0x5ee65,0x13000,23)&&!code.add(0x5634a,0x12010,34)&&code.size()==1);
 assert(code.actual(0x12000)&&code.actual(0x12000)->source==0x5ee65&&!code.actual(0x5ee65));
 assert(code.add(0x5634a,0x12100,34)&&code.returnPC(0x5634a,0x5635e)==0x12114);
 assert(!code.returnPC(0x5634a,0x56349)&&!code.returnPC(0x5634a,0x5636b)&&!code.returnPC(0x5634a,0x5636c)&&!code.returnPC(0x56373,0x5637f));
 std::map<unsigned,int> ram{{0x70000,0x71000},{0x70001,0x71001},{0x70002,0x71002},{0x70003,0x12000},
  {0x70004,0x71003},{0x70005,0x71002},{0x70006,0x71004},{0x70007,0x1ef2},
  {0x71000,0},{0x71001,0x200000},{0x71002,77},{0x71003,0x400000},{0x71004,99}};
 const auto read=[&](g::Space area,unsigned at)->std::optional<int>{if(area!=g::Space::x)return {};const auto found=ram.find(at);return found==ram.end()?std::nullopt:std::optional<int>{found->second};};
 g::Registers initial;initial.m.fill(0xffffff);initial.r[3]=0x70000;g::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
 using Journal=dsp_lab::runtime::FixedWriteJournal<int,unsigned,8>;Journal writes;auto r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto result=engine->processTI2CanonicalFXGraph(0x12000,0x1ef2,0,r,read,writes,&stack,0,2,&code);
 allocation_probe::trackAllocations=false;
 assert(result&&result.nodes==2&&r.r[3]==0x70008&&r.r[5]==0x1ef2&&!allocation_probe::allocations);
 // Original5EE65 polynomial: control0 gives gain17/512; input1/4 yields17/2048.
 assert(writes.latest(0x71002)==0x11000&&writes.latest(0x71004)==0);
 // A canonical PC is not an alternate dispatch when a copied-code epoch was
 // supplied. A late jump outside that epoch rolls the earlier gain back.
 ram[0x70003]=0x5ee65;r=initial;writes.clear();assert(writes.stage(0xbffff,17));
 const auto missing=engine->processTI2CanonicalFXGraph(0x12000,0x1ef2,0,r,read,writes,&stack,0,2,&code);
 assert(missing.status==g::Status::unsupportedGraph&&missing.nodes==1&&same(r,initial)&&writes.size()==1&&writes.latest(0xbffff)==17);
 ram[0x70003]=0x12000;r=initial;dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> small;
 const auto capacity=engine->processTI2CanonicalFXGraph(0x12000,0x1ef2,0,r,read,small,&stack,0,2,&code);
 assert(capacity.status==g::Status::capacity&&capacity.nodes==1&&same(r,initial)&&!small.size());
 r=initial;writes.clear();const auto budget=engine->processTI2CanonicalFXGraph(0x12000,0x1ef2,0,r,read,writes,&stack,0,1,&code);
 assert(budget.status==g::Status::invalidSequence&&same(r,initial)&&!writes.size());
 std::cout<<"PASS copied-code native scalar graph, real signal forwarding/null endpoint, noalloc, mapped return PCs, binding admission and late epoch/capacity/budget rollback\n";
}
