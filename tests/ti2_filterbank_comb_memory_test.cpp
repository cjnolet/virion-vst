#include "virion/ti2_filterbank_comb_memory.hpp"
#include "allocation_probe.hpp"
#include "ti2_filterbank_comb_memory_fixture.hpp"
#include <cassert>
#include <iostream>
#include <vector>
namespace r=virion::ti2_filterbank::comb;namespace c=r::canonical;
using Fixture=comb_memory_fixture::Fixture;

int main(){
 Fixture fixture;c::Owner owner;auto badLayout=fixture.snapshot;++badLayout.records[12].base;assert(!owner.restore(badLayout));assert(owner.restore(fixture.snapshot));c::Owner independent=owner;
 c::Audio output{},sentinel{};for(auto& row:sentinel)row.fill(901);output=sentinel;
 const auto heapBefore=fixture.heap;auto context=fixture.context;
 assert(owner.stage(fixture.resource,context,fixture.input,output)==c::Status::applied);assert(fixture.heap==heapBefore&&owner.writes()&&owner.writes()->size());
 assert(owner.graph()->snapshot().records[15].words[4]==-8388608);assert(independent.graph()->snapshot().records[15].words[4]==-8388608);
 // Staged lookup is deliberately partial, so unrelated predecessor reads do
 // not resolve through a stale buffer snapshot.
 assert(!owner.stagedGraph()->staged(0x77777));const auto* first=owner.writes()->at(0);assert(first&&owner.stagedGraph()->staged(first->address)==first->value);
 const auto rendered=output;owner.commit();assert(fixture.heap!=heapBefore);assert(owner.graph()->snapshot().records[15].words[4]!=-8388608);assert(independent.graph()->snapshot().records[15].words[4]==-8388608);
 // A failed later event discards the staged graph and canonical stores.
 const auto committedHeap=fixture.heap;const auto history=owner.graph()->snapshot().records[14].words;
 context=fixture.context;assert(owner.stage(fixture.resource,context,fixture.input,output)==c::Status::applied);
 auto invalid=fixture.input;invalid[1][63]=0x800000;output=sentinel;context=fixture.context;const auto contextBefore=context;
 assert(owner.stage(fixture.resource,context,invalid,output)==c::Status::invalidInput);owner.commit();assert(output==sentinel&&fixture.heap==committedHeap&&owner.graph()->snapshot().records[14].words==history&&context.y==contextBefore.y);
 // A synchronous predecessor is an owner/callback pair. Incomplete pairs
 // reject before mutation, including when the function ignores its argument.
 auto brokenPair=fixture.context;brokenPair.precedingOwner=&owner;output=sentinel;
 assert(owner.stage(fixture.resource,brokenPair,fixture.input,output)==c::Status::invalidInput&&output==sentinel&&fixture.heap==committedHeap);
 brokenPair=fixture.context;brokenPair.precedingWord=[](const void*,unsigned)noexcept->std::optional<int>{return {};};
 assert(owner.stage(fixture.resource,brokenPair,fixture.input,output)==c::Status::invalidInput&&output==sentinel&&fixture.heap==committedHeap);owner.commit();assert(owner.graph()->snapshot().records[14].words==history);
 // Canonical failure never selects the bounded implementation.
 auto missing=fixture.context;missing.liveXCount=0;output=sentinel;assert(owner.stage(fixture.resource,missing,fixture.input,output)==c::Status::missingWord);owner.commit();assert(output==sentinel&&fixture.heap==committedHeap);
 // Copies own their records/buffers; external memory is explicitly supplied
 // per visit and may be independently cloned by the enclosing owner.
 Fixture copyFixture;context=copyFixture.context;assert(independent.stage(copyFixture.resource,context,copyFixture.input,output)==c::Status::applied&&output==rendered);independent.commit();
 // Explicit allocator producer success/null and absent-outcome controls.
 Fixture allocating;allocating.snapshot.records[9].words[0]=allocating.snapshot.records[10].words[0]=0;c::Owner allocated;assert(allocated.restore(allocating.snapshot));
 auto allocationContext=allocating.context;output=sentinel;assert(allocated.stage(allocating.resource,allocationContext,allocating.input,output)==c::Status::missingAllocation&&output==sentinel);
 for(unsigned ch=0;ch<2;++ch){c::t::Allocation actual;actual.identity=0x78000+16*ch;for(unsigned i=0;i<8;++i)actual.descriptor[i]=allocating.context.memory.at(actual.identity+i);allocationContext.allocationOutcomes[ch]=actual;}
 assert(allocated.stage(allocating.resource,allocationContext,allocating.input,output)==c::Status::applied);allocated.commit();assert(allocated.graph()->snapshot().records[9].words[0]==0x78000);
 c::Owner nullAllocation;assert(nullAllocation.restore(allocating.snapshot));auto nullContext=allocating.context;nullContext.allocationOutcomes={c::t::Allocation{},c::t::Allocation{}};
 assert(nullAllocation.stage(allocating.resource,nullContext,allocating.input,output)==c::Status::applied);nullAllocation.commit();assert(nullAllocation.graph()->snapshot().records[9].words[0]==0&&nullAllocation.graph()->snapshot().records[14].words[4]==0);
 // Preceding staged stores take priority; null overlays preserve the result.
 Fixture forwarding;c::Owner positive,negative;assert(positive.restore(forwarding.snapshot)&&negative.restore(forwarding.snapshot));c::Journal prior;assert(prior.stage(0x56699,0x700000));
 auto positiveContext=forwarding.context;positiveContext.precedingOwner=&prior;positiveContext.precedingWord=[](const void* p,unsigned at)noexcept{return static_cast<const c::Journal*>(p)->latest(at);};
 c::Audio positiveOutput=sentinel,negativeOutput=sentinel;assert(positive.stage(forwarding.resource,positiveContext,forwarding.input,positiveOutput)==c::Status::applied);
 auto negativeContext=forwarding.context;negativeContext.precedingOwner=&prior;negativeContext.precedingWord=[](const void*,unsigned)noexcept->std::optional<int>{return {};};
 const auto negativeStatus=negative.stage(forwarding.resource,negativeContext,forwarding.input,negativeOutput);assert(negativeStatus==c::Status::applied&&negativeOutput==rendered&&positiveOutput!=negativeOutput);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<128;++i){context=fixture.context;assert(owner.stage(fixture.resource,context,fixture.input,output)==c::Status::applied);owner.commit();}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS canonical Comb transactional stores, partial forwarding, copies, actual allocator outcomes, null/missing memory, rollback and zero processing allocations\n";
}
