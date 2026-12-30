#include "virion/ti2_work_retirement.hpp"
#include "allocation_probe.hpp"
#include "ti2_work_retirement_fixture.hpp"
#include <cassert>
#include <iostream>
namespace r=virion::ti2::work_retirement;
using Owner=r::Owner<4,2,1,4>;
using retirement_test::fixture;
int main() {
    auto initial=fixture();Owner owner(initial);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(owner.steal(*owner.handle(0x70000)).status==r::Status::applied);
    assert(owner.state().works[0].saved.at(0x1f7e)==0x10000);
    assert(owner.state().physical.voices[0].state==-0x30000);
    assert(owner.state().reconstruct548D9==0x10000&&owner.state().fading54142==1);
    assert(owner.retire(*owner.handle(0x70000)).status==r::Status::applied);
    assert(!owner.state().works[0].occupied&&owner.state().fading54142==0);
    assert(owner.state().physical.voices[0].state==virion::ti2::voice_work::freeState);
    assert(owner.state().parts[0].active118==0x40000); // FD path already detached
    const auto& p=owner.state().programs[0];assert(p.x[4]==3&&p.x[5]==3&&p.x[6]==2);
    assert(owner.state().head54134==0x70040&&p.x[0xb]==0x70040);
    assert(owner.retire({0x70000,10}).status==r::Status::staleHandle);
    r::PromotionInputs in;in.coefficient548D5=0x10000;
    assert(owner.promoteHead(0x74000,in).status==r::Status::applied);
    assert(owner.state().pending54141==0&&owner.state().programs[0].x[0xf]==0);
    assert(owner.state().programs[0].x[0xc]==0x700c0&&owner.state().works[3].saved.at(0x1f7f)==0x50000);
    assert(owner.state().works[3].saved.at(0x1f89)==92); // 1500+128 wraps1536
    assert(owner.state().busy548D8==0x10200);
    assert(owner.promoteReady(0x74000,in)==0);
    auto visitState=fixture();Owner visitOwner(visitState);
    assert(visitOwner.retireInVisit(*visitOwner.handle(0x70000),100).status==r::Status::unchanged);
    visitState.works[0].saved.at(0x1f87)=0;Owner quietOwner(visitState);
    assert(quietOwner.retireInVisit(*quietOwner.handle(0x70000),100).retired);
    auto stale=fixture();stale.works[1].generation=88;Owner staleOwner(stale);
    assert(staleOwner.retire({0x70040,1}).status==r::Status::staleHandle&&staleOwner.state().count5412E==4);
    assert(staleOwner.removePending(*staleOwner.handle(0x70000))==r::Status::invalidState);
    // Physical pair clearing, final-slot highwater trimming and last-note gate.
    auto paired=fixture();paired.parts[0].active118=0x10000;
    paired.physical.voices[3].pair=virion::ti2::voice_work::PhysicalPool::address(1);
    paired.physical.voices[1].pair=virion::ti2::voice_work::PhysicalPool::address(3);
    paired.physical.voices[1].spread=5;paired.physical.voices[2].state=virion::ti2::voice_work::freeState;
    Owner pairedOwner(paired);assert(pairedOwner.retire(*pairedOwner.handle(0x700c0)).status==r::Status::applied);
    assert(pairedOwner.state().scan.count==2&&pairedOwner.state().scan.lastAddress==virion::ti2::voice_work::PhysicalPool::address(1));
    assert(pairedOwner.state().physical.voices[1].pair==0&&pairedOwner.state().physical.voices[1].spread==0);
    assert(pairedOwner.state().parts[0].active118==0&&pairedOwner.state().parts[0].gateD==0);
    // An actual deferred free queue can accept a resource chain without
    // fabricating asynchronous DMA/allocator completion.
    auto resource=fixture();resource.resources[0]={0x76000,0,20};resource.resources[1]={0x76040,0,15};
    resource.resourceHead53B09=resource.resourceTail53B0A=resource.resourceBusy53B0B=0x76000;
    resource.works[0].saved.at(0x1f8a)=0x76040;
    Owner resourceOwner(resource);assert(resourceOwner.retire(*resourceOwner.handle(0x70000)).status==r::Status::applied);
    assert(resourceOwner.state().resources[0].next==0x76040&&resourceOwner.state().resourceTail53B0A==0x76040);
    auto blocked=resource;blocked.resourceHead53B09=blocked.resourceTail53B0A=blocked.resourceBusy53B0B=0;
    Owner blockedOwner(blocked);assert(blockedOwner.retire(*blockedOwner.handle(0x70000)).status==r::Status::unsupportedResourceDma);
    assert(blockedOwner.state().works[0].occupied&&blockedOwner.state().count5412E==4);
    // Conditional SUB preserves CMP flags: state5 retires even when part8
    // underflows. This is not a test of the decremented part8 value.
    auto immediate=fixture();immediate.works[0].saved.at(0x1f7f)=0x50000;immediate.programs[0].x[8]=0;
    Owner immediateOwner(immediate);const auto done=immediateOwner.steal(*immediateOwner.handle(0x70000));
    assert(done.status==r::Status::applied&&done.retired&&!immediateOwner.state().works[0].occupied);
    assert(immediateOwner.state().programs[0].x[8]==-0x10000);
    // The ordinary fade path tests the currently LOADED graph type, not the
    // selected candidate's backing program type.
    auto other=fixture();other.programs[1]=other.programs[0];other.programs[1].identity=0x75000;
    other.programs[0].x[2]=0;other.programs[1].x[2]=0x100000;
    other.works[0].saved.at(0x1f77)=0x75000;
    Owner otherOwner(other);assert(otherOwner.steal(*otherOwner.handle(0x70000)).status==r::Status::applied);
    assert(otherOwner.state().physical.voices[0].state==other.physical.voices[0].state);
    assert(otherOwner.state().selected54132==0x75000&&otherOwner.state().loaded54133==0x74000);
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    std::cout<<"PASS actual work/physical retirement, list ownership, pending promotion, exact overdue random state, stale guards and explicit resource boundaries\n";
}
