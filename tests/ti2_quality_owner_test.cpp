#include "virion/ti2_quality_owner.hpp"
#include "virion/ti2_graph_budget.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace q=virion::ti2::quality_owner;
q::Resources resources() {
    q::Resources r;
    for(auto& p:r.profiles){p.count=2;p.rows[0]={0,0x101,0};p.rows[1]={0,0x101,0x7fffff};}
    r.profiles[0].rows[1]={0,0x54ab6,0x7fffff};
    r.profiles[1].rows[1]={0x400000,0x56268,0x7fffff};
    r.profiles[2].rows[1]={0x20000,0x56274,0x7fffff};
    r.oscillatorPairs={{{{2,3}},{{4,5}}}};r.instructions={{{{11,12,13}},{{21,22,23}}}};return r;
}
q::State state() {q::State s;s.unitY16=1;s.spanY2A=64;s.exponentY2B=6;s.prior54A2D=-1;return s;}
int main() {
    auto r=resources();auto s=state();q::PhysicalBank physical;physical.count=2;
    physical.slots[0].x18=123;physical.slots[1].x18=-456;
    physical.slots[2].x18=789;
    q::Owner owner(s,physical,r);
    assert(r.valid()&&s.valid());
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(owner.load(0x10000));
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    assert(s.exponentY2B==9&&s.spanY2A==512&&s.maximum56267==5);
    assert(s.x4816D==0x10000&&s.x4816F==0&&s.y34==0);
    assert(s.y46A5A[3]==64&&s.code==r.instructions[1]);
    assert(q::oscillatorCode(r,s)==q::OscillatorCode::alternate);
    for(unsigned i=0;i<2;++i){const auto& p=physical.slots[i];assert(p.x26==0x400000&&p.x15==p.x18&&p.y15==p.x18&&p.x16==p.x18&&p.y16==p.x18&&p.x23==p.x18);}
    assert(physical.slots[2].x26==0&&physical.slots[2].x15==0);
    // Equal effective load returns before dispatch; no physical reset or target update.
    physical.slots[0].x15=999;s.target5413B=777;
    assert(owner.load(0x10000)&&physical.slots[0].x15==999&&s.target5413B==777);
    // Override is applied before equality and authored coordinate selection.
    s.override54A2F=0x10000;assert(owner.load(0x600000)&&s.current54A2C==0x10000&&s.target5413B==777);
    s.override54A2F=0;s.prior54A2D=-1;s.rebuilding545FD=1;
    physical.slots[0].x26=0;s.y46A5A[3]=1;s.y46A5A[0]=0;
    assert(owner.load(0x20000)&&physical.slots[0].x26==0&&s.code==r.instructions[1]);
    assert(owner.qualityZero()&&s.maximum56267==9);
    // Exact first-word-only table equality leaves its paired value untouched.
    s.y46A5A[0]=r.oscillatorPairs[0][0];s.y46A5A[1]=999;
    assert(q::oscillatorSecond(s,physical,r,0)&&s.y46A5A[1]==999);
    // Physical updates use bit $16 (decimal22), preserving original dirty bits.
    s.rebuilding545FD=0;physical.slots[0].x26=-0x800000;
    assert(q::refreshPhysical(s,physical)&&physical.slots[0].x26==-0x400000);
    // Unknown patch epochs never select an ordinary native implementation.
    s.code={{1,2,3}};assert(!q::oscillatorCode(r,s));
    auto invalid=r;invalid.profiles[1].rows[1].callback=123;
    const auto before=s;const auto pbefore=physical;
    q::Owner rejected(s,physical,invalid);assert(!rejected.load(17));
    assert(s.target5413B==before.target5413B&&physical.slots[0].x15==pbefore.slots[0].x15);
    s=state();s.cooldown54144=-0x10000;s.requested54AB4=2;
    assert(owner.finishGlobalService(0)&&s.exponentY2B==7&&s.spanY2A==128&&s.cooldown54144==1&&s.changed54143==1);
    assert(owner.finishGlobalService(1)&&s.cooldown54144==0&&s.exponentY2B==7);
    assert(owner.finishGlobalService(0)&&s.exponentY2B==7); // zero cooldown returns
    s.cooldown54144=1;assert(owner.finishGlobalService(0)&&s.exponentY2B==8);
    s=state();s.exponentY2B=9;s.spanY2A=512;s.achieved54AB3=3;s.cooldown54144=-0x10000;
    assert(!owner.finishGlobalService(0)&&s.spanY2A==512&&s.cooldown54144==-0x10000);
    // Original P54B1E rounds one combined MACR with ties to even.
    auto tieResources=resources();tieResources.profiles[0].rows[1].ordinate=0x7fffff;
    auto tieState=state();q::Owner tieOwner(tieState,physical,tieResources);
    assert(tieOwner.load(0x104000)&&tieState.target5413B==202);
    assert(tieOwner.load(0x10c000)&&tieState.target5413B==224);
    // Actual quality backend in the existing governor composition. Retirement
    // explicitly reports unavailable; this declared branch requires no steal.
    auto integratedState=state();q::Owner integrated(integratedState,physical,r);
    struct Backend {
        q::Owner& quality;
        bool load(q::Word v)noexcept{return quality.load(v);}
        bool qualityZero()noexcept{return quality.qualityZero();}
        q::Word cooldown()const noexcept{return quality.cooldown();}
        std::optional<bool> steal(virion::ti2::graph_budget::State&)noexcept{return std::nullopt;}
    } backend{integrated};
    virion::ti2::graph_budget::State budget;budget.base=0x10000;
    const std::array<q::Word,9> thresholds{};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(virion::ti2::graph_budget::service(budget,{},thresholds,backend));
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    assert(integratedState.current54A2C==0x10000&&integratedState.exponentY2B==9&&
        integratedState.x4816D==0x10000&&integratedState.code==r.instructions[1]);
    std::cout<<"PASS original load/quality owner physical mutation, repeated load, override, code selection, lifecycle and no allocation\n";
}
