#include "virion/ti2_graph_budget.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace g=virion::ti2::graph_budget;
// Deliberate component double: validates owner wiring; never production DSP.
struct OriginalOwnerDouble {
    unsigned loads=0,steals=0,quality=0;
    g::Word received=0,cooldownWord=0,loadTarget=0,qualityMode=0;
    g::State* observed=nullptr;
    bool allow=true,simulateRetirement=false;
    bool load(g::Word coordinate)noexcept {received=coordinate;++loads;if(observed)loadTarget=observed->target;return allow;}
    std::optional<bool> steal(g::State& state)noexcept {
        ++steals;if(!allow)return std::nullopt;
        if(simulateRetirement){state.reconstruct+=0x10000;state.target=0x300000;return true;}
        return false;
    }
    g::Word cooldown()const noexcept{return cooldownWord;}
    bool qualityZero()noexcept {++quality;if(observed)qualityMode=observed->mode;return allow;}
};
int main(){
    g::RingMeter meter;auto peak=meter.observe(0x4b000,0x4a000,0);
    assert(peak&&*peak==0x400000&&meter.peak55249==0x400000);
    peak=meter.observe(0x4a000,0x4a000,0);
    assert(peak&&*peak==0xc00000&&meter.peak55249==0x7fffff);
    g::Word reader=0x4bfff;assert(meter.advance(reader)&&reader==0x4a7ff&&!meter.peak55249);
    const auto before=reader;assert(!meter.advance(reader=-1));reader=before;
    assert(!meter.observe(0,0x4a000,0));
    g::State state;state.fastCoefficient=0x200000;state.slowCoefficient=0x4000;
    state.governor=0x100000;state.base=0x100000;state.cursor=-1;
    assert(g::begin(state,{0x200000,0,0x400000,123}));
    const auto low=g::low(state,123);assert(low.applied&&!low.continueHigh&&state.cursor==123&&state.workLimit==256);
    std::array<g::Word,9> table{};table.fill(0x200000);
    state.mode=0x7fffff;auto tail=g::tail(state,0,table);assert(tail.applied&&state.mode<=0x10000);
    assert(g::tail(state,1,table).applied&&state.mode==-0x800000&&state.limit==0x400000);
    state.retired=0x10000;state.busy=1;state.reconstruct=2;state.extra=3;state.total=41;state.cost=17;
    assert(g::resetAccounting(state)&&state.base==41&&state.previousCost==17&&state.cost==0&&state.busy==0&&state.reconstruct==0&&state.extra==0);
    auto invalid=state;invalid.slowCoefficient=-1;const auto prior=invalid.total;
    assert(!g::begin(invalid,{})&&invalid.total==prior);
    g::Startup startup;startup.state.fastCoefficient=0x20000;startup.state.slowCoefficient=0x4000;
    startup.state.base=startup.state.governor=0x100000;startup.originalRead55247=0x4a000;
    startup.measuredLoad55248=0x200000;startup.thresholdTable=table;
    OriginalOwnerDouble hooks;g::SingleOwner<OriginalOwnerDouble> owner(startup,hooks);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(owner.serviceAtGlobalBoundary(0x4ac00,0,0x71000));
    assert(hooks.loads==1&&hooks.steals==0);
    virion::ti2::voice_admission::Budget budget;budget.cost=0x10000;
    assert(owner.refreshAdmission(budget,0,1,64,0)&&budget.load==0x200000&&budget.governor==hooks.received);
    assert(owner.recordBackgroundLoad(0x4ac00)&&owner.beginAccountingPass()&&owner.advanceReaderEpoch());
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    startup.state.governor=0x400000;startup.state.target=0x460000;startup.state.fastCoefficient=0;
    hooks=OriginalOwnerDouble{};hooks.simulateRetirement=true;
    g::SingleOwner<OriginalOwnerDouble> pressured(startup,hooks);
    assert(pressured.serviceAtGlobalBoundary(0x4ac00,0,0));
    assert(hooks.steals==1&&hooks.loads==1&&pressured.snapshot().state.reconstruct==0x10000);
    hooks=OriginalOwnerDouble{};g::SingleOwner<OriginalOwnerDouble> noCandidate(startup,hooks);
    assert(noCandidate.serviceAtGlobalBoundary(0x4ac00,0,0)&&hooks.steals==1&&hooks.quality==1);
    // Actual call sites: load before the low->high target replacement, and
    // quality before the tail mode normalization/forced128 marker.
    startup.state.governor=0x100000;startup.state.base=0x300000;
    startup.state.target=0x200000;startup.state.fastCoefficient=0;
    hooks=OriginalOwnerDouble{};g::SingleOwner<OriginalOwnerDouble> crossing(startup,hooks);
    hooks.observed=&crossing.accounting();
    assert(crossing.serviceAtGlobalBoundary(0x4ac00,0,0)&&hooks.loads==2);
    // The last dispatch is the high-branch dispatch; compare the first one
    // independently through a failing real-owner boundary.
    hooks=OriginalOwnerDouble{};hooks.allow=false;
    g::SingleOwner<OriginalOwnerDouble> loadBoundary(startup,hooks);hooks.observed=&loadBoundary.accounting();
    assert(!loadBoundary.serviceAtGlobalBoundary(0x4ac00,0,0)&&hooks.loadTarget==0x200000);
    startup.state.governor=0x400000;startup.state.target=0x460000;startup.state.mode=0x7fffff;
    hooks=OriginalOwnerDouble{};hooks.cooldownWord=1;
    g::SingleOwner<OriginalOwnerDouble> qualityBoundary(startup,hooks);hooks.observed=&qualityBoundary.accounting();
    assert(qualityBoundary.serviceAtGlobalBoundary(0x4ac00,0,0)&&hooks.qualityMode==0x7fffff&&qualityBoundary.snapshot().state.mode==-0x800000);
    hooks.allow=false;g::SingleOwner<OriginalOwnerDouble> blocked(startup,hooks);
    assert(!blocked.serviceAtGlobalBoundary(0x4ac00,0,0));
    std::cout<<"PASS original graph budget components/ring owner composition; test doubles are not a full backend\n";
}
