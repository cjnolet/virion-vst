#include "virion/ti2_canonical_startup.hpp"
#include "virion/ti2_canonical_cold_calibration.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <limits>
#include <memory>
#include <type_traits>
namespace cm=virion::ti2::canonical_memory;namespace s=virion::ti2::canonical_startup;namespace wc=virion::ti2::wave_cache;

namespace {
namespace cal = virion::ti2::canonical_cold_calibration;
namespace bus = virion::ti2::canonical_bus;

void coldCalibrationRollback() {
    using Writes = dsp_lab::runtime::FixedWriteJournal<cal::Word, unsigned, 64>;
    cal::Registers registers;
    registers.m.fill(0xffffff);
    registers.a = 23;
    registers.r[2] = 9;
    const auto initial = registers;
    Writes writes;
    assert(writes.stage(0x2a, 0x4c800));
    cal::Result result{0x123, 9, true, true};
    const auto missing = [](auto, auto) -> std::optional<int> { return {}; };
    const auto code = [](auto) -> std::optional<int> { return {}; };
    const auto seeds = [](cal::Space space, unsigned at) -> std::optional<int> {
        if (space == cal::Space::x && (at == 0xffff8f || at == 0x4c000 || at == 0x4c001)) return 1;
        return {};
    };
    const auto withoutRx = [](cal::Space space, unsigned at) -> std::optional<int> {
        if (space != cal::Space::x) return {};
        switch (at) {
        case 0x2b: return 0x48380;
        case 0x2c: return 0x483c0;
        case 0x483d0: return 0x1f;
        case 0x483c0: return 900;
        default: return {};
        }
    };
    for (auto status : {cal::Status::missingWord, cal::Status::invalidInput}) {
        const unsigned sr = status == cal::Status::invalidInput ? 0x400 : 0x880300;
        assert(cal::process(cal::Entry::start, registers, sr, missing, code, writes, result) == status);
    }
    assert(cal::process(cal::Entry::start, registers, 0x880300, seeds, code, writes, result) == cal::Status::missingWord);
    cal::ReturnStack stack;
    cal::InterruptReturn returned{0x345, 0x880300};
    assert(cal::interrupt(registers, missing, writes, stack, 0x880300, returned) == cal::Status::missingStack);
    stack.size = 1;
    stack.top[0] = 0x1000000;
    assert(cal::interrupt(registers, missing, writes, stack, 0x880300, returned) == cal::Status::missingStack);
    stack.top[0] = 0x222;
    assert(cal::interrupt(registers, missing, writes, stack, 0x400, returned) == cal::Status::invalidInput);
    assert(cal::interrupt(registers, withoutRx, writes, stack, 0x880300, returned) == cal::Status::missingWord);
    assert(returned.pc == 0x345 && returned.savedStatus == 0x880300);
    assert(writes.size() == 1 && writes.latest(0x2a) == 0x4c800);
    assert(result.continuation == 0x123 && result.settlingToggles == 9 && result.waiting && result.complete);
    for (unsigned i = 1; i < Writes::capacity() - 1; ++i) assert(writes.stage(i, int(i)));
    assert(cal::process(cal::Entry::start, registers, 0x880300, seeds, code, writes, result) == cal::Status::capacity);
    assert(writes.size() == Writes::capacity() - 1 && !writes.latest(0x483d7));
    assert(registers.r == initial.r && registers.n == initial.n && registers.m == initial.m);
    assert(registers.a == initial.a && registers.b == initial.b && registers.x0 == initial.x0 &&
           registers.x1 == initial.x1 && registers.y0 == initial.y0 && registers.y1 == initial.y1);
}

void coldPeripheralPublication(s::Owner& owner) {
    dsp_lab::runtime::FixedWriteJournal<cal::Word, unsigned, 4> writes;
    bus::Peripherals ports;
    const bus::Seed timer{cal::Space::x, 0xffff8f, 0x260};
    const auto oldRam = owner.read(cm::Area::x, 0x2d);
    assert(writes.stage(0x2d, 19) && writes.stage(timer.address, 0x262));
    assert(owner.publishBootStores(ports, writes) == s::Status::unprepared);
    assert(owner.read(cm::Area::x, 0x2d) == oldRam);
    assert(ports.prepareActual(&timer, 1) == bus::Status::applied);
    assert(owner.publishBootStores(ports, writes) == s::Status::applied);
    assert(owner.read(cm::Area::x, 0x2d) == 19 && ports.read(cal::Space::x, timer.address) == 0x262);
    writes.clear();
    assert(writes.stage(0x2d, 21) && writes.stage(timer.address, 0x260) && writes.stage(0x100000, 0));
    assert(owner.publishBootStores(ports, writes) == s::Status::invalidState);
    assert(owner.read(cm::Area::x, 0x2d) == 19 && ports.read(cal::Space::x, timer.address) == 0x262);
}
} // namespace

int main(){
 coldCalibrationRollback();
 cm::Owner strict;assert(strict.prepare(nullptr,0)==cm::Status::applied);assert(!strict.initializedSpan(cm::Area::x,0,1));
 const cm::Seed spans[]={{cm::Area::x,0,7},{cm::Area::x,1,-8},{cm::Area::p,0,9},{cm::Area::p,0x1ffff,10},{cm::Area::x,0x20000,11},{cm::Area::x,0xbffff,12}};
 assert(strict.prepare(spans,6)==cm::Status::applied);assert(strict.initializedSpan(cm::Area::x,0,2)&&!strict.initializedSpan(cm::Area::x,0,3));
 assert(!strict.initializedSpan(cm::Area::x,0,0)&&!strict.initializedSpan(cm::Area(3),0,1)&&!strict.initializedSpan(cm::Area::x,0xc0000,1));
 assert(!strict.initializedSpan(cm::Area::x,0,std::numeric_limits<std::size_t>::max())&&!strict.initializedSpan(cm::Area::p,0x1ffff,2));
 const auto& constStrict=strict;static_assert(std::is_same_v<decltype(constStrict.initializedSpan(cm::Area::x,0,2)),const cm::Word*>);
 assert(*constStrict.initializedSpan(cm::Area::p,0,1)==9);*strict.initializedSpan(cm::Area::y,0x20000,1)=-123;assert(strict.read(cm::Area::p,0x20000)==-123);
 assert(strict.initializedSpan(cm::Area::y,0xbffff,1)&&!strict.initializedSpan(cm::Area::y,0xbffff,2));
 auto strictCopy=strict;*strictCopy.initializedSpan(cm::Area::x,0,1)=99;assert(strict.read(cm::Area::x,0)==7);
 s::Owner owner;assert(owner.freshOsTirusAllocation()==s::Status::applied);assert(owner.freshOsTirusAllocation()==s::Status::invalidState);
 assert(owner.read(cm::Area::x,0x1ffff)==0x111111&&owner.read(cm::Area::y,0x1ffff)==0x222222&&owner.read(cm::Area::p,0x1ffff)==0x333333);
 assert(owner.read(cm::Area::p,0x20000)==0x444444&&owner.read(cm::Area::x,0x20001)==0x555555&&owner.read(cm::Area::y,0x20002)==0x666666);
 assert(owner.read(cm::Area::x,0x81234)==0&&!owner.read(cm::Area::x,0xc0000)&&!owner.read(cm::Area::p,0x8f0000));
 assert(owner.readDsp(cm::Area::x,0x8f0000)==0&&!owner.readDsp(cm::Area::y,0xffff80));
 std::vector<cm::Seed> seeds{{cm::Area::p,0xd0c,0x84},{cm::Area::p,0x53c3b,0x60f400},{cm::Area::x,0x53b03,0x53983},{cm::Area::x,0x53b04,0x53983},{cm::Area::x,0x53b05,0x53b03},{cm::Area::p,0x53c40,0x6f8bd},{cm::Area::p,0x53c43,0x50743},{cm::Area::y,0x16,1},{cm::Area::y,0x4d,-7},{cm::Area::x,0x57d08,65536}};
 assert(owner.load(seeds.data(),seeds.size())==s::Status::applied);assert(!owner.resourceManager());
 coldPeripheralPublication(owner);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto heapStatus=owner.initializeHeap();allocation_probe::trackAllocations=false;
 assert(heapStatus==s::Status::applied&&!allocation_probe::allocations&&owner.initializeHeap()==s::Status::invalidState);
 assert(owner.resourceManager()->heap.data==owner.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743));assert(owner.read(cm::Area::p,0x6f8bd)==-7&&owner.read(cm::Area::y,0xbffff)==-7);
 assert(owner.read(cm::Area::x,0x482c0)==0x101&&owner.read(cm::Area::y,0x482be)==0);
 auto copied=owner;assert(copied.resourceManager()->heap.data!=owner.resourceManager()->heap.data&&copied.resourceManager()->heap.data==copied.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743));
 auto moved=std::move(copied);assert(!copied.loaded()&&moved.heapReady()&&moved.resourceManager()->heap.data==moved.memory().initializedSpan(cm::Area::x,0x6f8bd,0x50743));
 virion::ti2::source_bindings::Journal journal;assert(journal.stage(0x8f0000,123));assert(owner.publish(journal)==s::Status::applied);
 assert(owner.readDsp(cm::Area::y,0x1f0000)==123&&owner.readDsp(cm::Area::p,0xff0000)==123&&!owner.read(cm::Area::x,0x8f0000));
 journal.clear();assert(journal.stage(0x8f0000,456)&&journal.stage(0,999)&&journal.stage(0xffff80,1));assert(owner.publish(journal)==s::Status::invalidState&&owner.read(cm::Area::x,0)==0&&owner.readDsp(cm::Area::x,0x8f0000)==123);
 assert(owner.load(seeds.data(),seeds.size())==s::Status::applied&&owner.readDsp(cm::Area::x,0x8f0000)==123&&owner.read(cm::Area::x,0x81234)==-7);
 assert(owner.initializeHeap()==s::Status::applied);allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto compilerStatus=owner.bootstrapCompiler();const auto codeStatus=owner.bootstrapCode();allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&compilerStatus==s::Status::applied&&codeStatus==s::Status::applied);
 const auto allocationRead=[&](unsigned at){return owner.read(cm::Area::x,at);};const auto writable=[&](unsigned at){return owner.writable(at);};journal.clear();const auto payload=s::allocateLinked(0,0x1f4e,allocationRead,writable,journal);assert(payload&&journal.size());
 auto pending=*owner.resourceManager();const auto readBank=[&](wc::Space area,unsigned at){return owner.read(area,at);};assert(virion::ti2::canonical_resources::forwardManager(readBank,journal,pending)==wc::Status::applied);assert(pending.free.total==owner.resourceManager()->free.total-2);
 auto plan=std::make_unique<wc::Plan>();assert(owner.stageDeferChain(0x1f4e,0x1234,journal,*plan)==s::Status::applied);
 auto alien=owner;assert(alien.publish(*plan)==s::Status::invalidState&&owner.publish(*plan)==s::Status::applied&&owner.read(cm::Area::x,0x1f4e)==0);
 std::cout<<"PASS initialized spans, explicit fresh OsTIrus image, heap alias ownership, rebound copies/moves, preserved cold/warm scratch, atomic publication, zero processing allocations andstaged resource-manager forwarding\n";
}
