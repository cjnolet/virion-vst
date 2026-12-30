#include "virion/ti2_graph_budget_owners.hpp"
#include "ti2_work_retirement_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <type_traits>
namespace g=virion::ti2::graph_budget;
namespace q=virion::ti2::quality_owner;
using Retirement=retirement_test::Owner;
static_assert(!std::is_copy_constructible_v<g::CanonicalSingle<Retirement>>);
static_assert(!std::is_move_constructible_v<g::CanonicalSingle<Retirement>>);
static q::Resources resources() {
    q::Resources r;
    for(auto& p:r.profiles){p.count=2;p.rows[0]={0,0x101,0};p.rows[1]={0,0x101,0x7fffff};}
    r.profiles[0].rows[1]={0,0x54ab6,0x7fffff};
    r.profiles[1].rows[1]={0x400000,0x56268,0x7fffff};
    r.profiles[2].rows[1]={0x20000,0x56274,0x7fffff};
    r.oscillatorPairs={{{{2,3}},{{4,5}}}};r.instructions={{{{11,12,13}},{{21,22,23}}}};
    return r;
}
static q::State quality() {
    q::State s;s.unitY16=1;s.spanY2A=64;s.exponentY2B=6;s.prior54A2D=-1;return s;
}
static g::Startup startup() {
    g::Startup s;s.originalRead55247=0x4a000;s.measuredLoad55248=0x200000;
    s.state.governor=0x400000;s.state.target=0x460000;return s;
}
int main() {
    auto memory=retirement_test::fixture();auto source=quality();auto table=resources();
    q::PhysicalBank physical;for(unsigned i=0;i<55;++i)physical.slots[i].x18=100+int(i);
    memory.retired548DA=123;
    g::CanonicalSingle<Retirement> owner(startup(),memory,source,physical,table);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(owner.serviceAtGlobalBoundary(0x4ac00,0,0x74000));
    // Real selection retires prepared work and fades the three retained works.
    assert(memory.count5412E==3&&memory.pending54141==0&&memory.fading54142==3);
    assert(!memory.works[3].occupied&&memory.scan.count==3);
    for(unsigned i=0;i<3;++i)assert(memory.works[i].saved.at(0x1f7e)==0x10000);
    assert(memory.reconstruct548D9==0x40000&&memory.retired548DA==0);
    assert(owner.snapshot().state.mode==0x123&&memory.mode5413C==0x123);
    assert(owner.snapshot().state.reconstruct==memory.reconstruct548D9);
    // Same actual count/scan reaches the quality owner; inactive source cells
    // retain their history rather than being cleared by metadata retirement.
    assert(source.owners5412E==3&&physical.count==3&&physical.slots[3].x15==0);
    assert(source.exponentY2B==9&&source.code==table.instructions[1]);
    for(unsigned i=0;i<3;++i)assert(physical.slots[i].x15==100+int(i));
    virion::ti2::voice_admission::Budget admission;admission.cost=0x10000;
    assert(owner.refreshAdmission(admission,0));
    assert(admission.retired==memory.fading54142&&admission.span==source.spanY2A&&
           admission.busy==memory.busy548D8&&admission.extra==memory.extra548DB);
    // External original admission may change the canonical counters between
    // service phases. Accounting reset reads those cells and publishes zeroes.
    memory.busy548D8=777;memory.extra548DB=999;
    assert(owner.beginAccountingPass()&&memory.busy548D8==0&&memory.extra548DB==0&&memory.reconstruct548D9==0);
    assert(owner.recordBackgroundLoad(0x4ac00)&&owner.advanceReaderEpoch());
    assert(owner.snapshot().originalRead55247==0x4a800);
    assert(owner.finishGlobalService());
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    // Deferred allocator/DMA completion remains unavailable, with no successful
    // retirement invented by the bridge and no partial accounting publication.
    auto blocked=retirement_test::fixture();blocked.resources[0]={0x76000,0,20};
    blocked.works[3].saved.at(0x1f8a)=0x76000;
    auto qs=quality();q::PhysicalBank qp;
    g::CanonicalOwners<Retirement> hooks(blocked,qs,qp,table);g::State accounting;
    accounting.reconstruct=37;
    assert(!hooks.steal(accounting));
    assert(blocked.works[3].occupied&&blocked.count5412E==4&&blocked.reconstruct548D9==0&&accounting.reconstruct==37);
    // Last-owner retirement clears the SAME X5413C mode subsequently read
    // by the governor tail, even when its cached starting mode was nonzero.
    auto last=retirement_test::fixture();last.count5412E=1;last.pending54141=0;
    for(unsigned i=1;i<4;++i){last.works[i].occupied=false;last.physical.voices[i].state=virion::ti2::voice_work::freeState;}
    last.scan={virion::ti2::voice_work::PhysicalPool::address(0),1};
    auto& one=last.works[0].saved;
    for(unsigned at:{0x1f78u,0x1f79u,0x1f7cu,0x1f7du})one.at(at)=0;
    one.at(0x1f7a)=one.at(0x1f7b)=0x70000;one.at(0x1f7f)=0x50000;
    last.programs[0].x[4]=last.programs[0].x[5]=last.programs[0].x[6]=1;
    last.programs[0].x[8]=0x10000;last.programs[0].x[0xc]=0x70000;
    last.programs[0].x[0xe]=last.programs[0].x[0xf]=0;
    last.parts[0].active118=0x10000;
    g::CanonicalOwners<Retirement> lastOwner(last,qs,qp,table);accounting.mode=0x123;
    const auto retired=lastOwner.steal(accounting);assert(retired&&*retired);
    assert(last.count5412E==0&&last.mode5413C==0&&accounting.mode==0);
    // Null scans still retain their original loaded-work scan pointer.
    auto empty=retirement_test::fixture();for(auto& e:empty.works)e.saved.at(0x1f7e)=0x10000;
    g::CanonicalOwners<Retirement> noCandidate(empty,qs,qp,table);
    const auto no=noCandidate.steal(accounting);assert(no&&!*no);
    assert(empty.loadedWork.at(0x1f7d)==0x70000);
    std::cout<<"PASS real ring/governor/quality/retirement composition; canonical counters, original null scan, unavailable resource propagation and zero allocation\n";
}
