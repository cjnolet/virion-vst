#include "virion/ti2_canonical_pre_output_frame.hpp"
#include "virion/ti2_canonical_builder_release_execution.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>

namespace frame = virion::ti2::canonical_pre_output_frame;
namespace builder = frame::builder;
namespace resource = frame::resource;
namespace release = virion::ti2::canonical_builder_release_execution;
namespace wc = virion::ti2::wave_cache;

namespace {
struct RejectPeripheral {
    unsigned visits=0;
    template<class Machine> void before(Machine& machine) noexcept {
        ++visits;
        machine.error=resource::Result::peripheral;
    }
    template<class Machine> void armed(Machine&) noexcept {}
};
} // namespace

int main() {
    using Journal = dsp_lab::runtime::FixedWriteJournal<int,unsigned,16>;
    bool missing = true;
    const auto read = [&](wc::Space bank,unsigned at)->std::optional<int> {
        if (bank==wc::Space::y&&at==0x48293) return missing?std::optional<int>{}:std::optional<int>{1};
        if (bank==wc::Space::x&&at==0x53b09) return 0;
        if (bank==wc::Space::x&&at==0x550a9) return 0;
        return {};
    };
    frame::Registers registers;
    registers.r[7]=0x4a900;
    registers.m.fill(0xffffff);
    registers.a=123;
    Journal journal;
    assert(journal.stage(0x2b,0x48380));
    builder::Cursor cursor;
    cursor.phase=builder::Phase::release55222;
    assert(frame::begin(registers,read,journal,cursor).status==frame::Status::inputRejected);
    assert(cursor.phase==builder::Phase::release55222&&journal.size()==1&&journal.latest(0x2b)==0x48380);
    missing=false;
    const auto first=frame::begin(registers,read,journal,cursor);
    assert(first&&first.continuation==0x53861&&cursor.phase==builder::Phase::begin550AA);
    assert(cursor.registers.r[7]==registers.r[7]&&cursor.registers.a==0x1000000&&registers.a==123);

    resource::Execution epoch;
    assert(frame::finishDMAOnly(cursor,registers,epoch,read,journal,100).status==frame::Status::builderIncomplete);
    cursor.phase=builder::Phase::done;
    assert(frame::finishDMAOnly(cursor,registers,epoch,read,journal,100).status==frame::Status::resourceEpochInvalid);
    assert(epoch.prepareActualDisabled(100,3,0,0,0,0,false,false));
    auto invalid=epoch;
    assert(invalid.clock.scheduleAfter(10,0x18));
    assert(frame::finishDMAOnly(cursor,registers,invalid,read,journal,100).status==frame::Status::resourceEpochInvalid);
    const auto limited=frame::finishDMAOnly(cursor,registers,epoch,read,journal,6);
    assert(limited.status==frame::Status::reclaimRejected&&limited.endpoint==0x53c24&&
           limited.dependencyStatus==unsigned(resource::Result::budget));
    assert(epoch.instructions==100&&registers.a==123&&journal.size()==1&&journal.latest(0x2b)==0x48380);

    struct NoPrelude {} unknown;
    const auto unsupported=frame::finish(cursor,registers,epoch,read,journal,unknown,100);
    assert(unsupported.status==frame::Status::reclaimRejected&&unsupported.dependencyStatus==unsigned(resource::Result::clock));
    assert(epoch.instructions==100&&registers.a==123&&journal.size()==1);

    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    const auto last=frame::finishDMAOnly(cursor,registers,epoch,read,journal,100);
    allocation_probe::trackAllocations=false;
    assert(last&&last.continuation==0x53865&&epoch.instructions==108&&!allocation_probe::allocations);
    assert(registers.a==0&&registers.y1==0&&registers.r[7]==0x4a900);
    assert(journal.size()==3&&journal.latest(0x53b09)==0&&journal.latest(0x53b0a)==0);

    cursor.phase=builder::Phase::release55222;
    release::ReturnStack stack;
    assert(release::stepDMAOnly(cursor,epoch,stack,read,journal,100).status==resource::Result::invalidInput);
    stack.size=1;
    stack.top[0]=0x53863;
    assert(release::stepDMAOnly(cursor,epoch,stack,read,journal,3).status==resource::Result::budget);
    assert(epoch.instructions==108&&cursor.phase==builder::Phase::release55222&&journal.size()==3);
    RejectPeripheral prelude;
    assert(release::step(cursor,epoch,stack,read,journal,prelude,100).status==resource::Result::peripheral);
    assert(!prelude.visits&&epoch.instructions==108&&cursor.phase==builder::Phase::release55222&&journal.size()==3);

    allocation_probe::trackAllocations=true;
    const auto released=release::stepDMAOnly(cursor,epoch,stack,read,journal,100);
    allocation_probe::trackAllocations=false;
    assert(released&&released.continuation==0x53863&&cursor.phase==builder::Phase::done&&
           cursor.release==release::ReleasePhase::done&&epoch.instructions==112&&journal.size()==3&&
           !allocation_probe::allocations);
    std::cout<<"PASS pre-output handoff, incomplete builder and DMA epoch checks, peripheral rollback, allocation-free release and reclamation\n";
}
