#include "virion/ti2_canonical_hdi_interrupt.hpp"
#include "allocation_probe.hpp"

#include <cassert>
#include <iostream>

namespace body = virion::ti2::canonical_hdi_interrupt;
namespace hdi = body::hdi;
namespace irq = body::irq;

namespace {
constexpr std::uint64_t epoch = 200;
constexpr auto context = irq::Context{epoch, {0, 2, irq::Processing::ordinary, false}, true, true};
constexpr auto caller = body::Caller{0x12345, 0x217, true, true, true, true, true};

const auto vectorWord = [](unsigned address) -> std::optional<body::Word> {
    switch (address) {
    case 0x60: case 0x62: return 0x0bf080;
    case 0x61: return 0x5237d;
    case 0x63: return 0x523a1;
    default: return {};
    }
};

const auto read = [](body::Space area, unsigned address) -> std::optional<body::Word> {
    if (area != body::Space::x) return {};
    switch (address) {
    case 0x25: return 0x4b07f;
    case 0x27: return 0x4b3ff;
    case 0x29: return 0x4c800;
    case 0x2a: return 0x4ca7f;
    case 0x4ca7f: return -0x123456;
    default: return {};
    }
};

void prepare(hdi::Port& port, irq::Arbiter<8, irq::PeripheralSources>& arbiter,
             unsigned vector, const hdi::Word* rx, std::size_t count) {
    hdi::Snapshot host;
    host.prepared = true;
    host.status = 2;
    host.control = 3;
    host.portControl = 0x40;
    host.waitingForReceive = count > 0;
    assert(port.prepareActual(host, rx, count, nullptr, 0) == hdi::Status::applied);
    const irq::Pending queued{vector, epoch};
    assert(arbiter.prepareActual(context, &queued, 1, true) == irq::Status::ready);
}

void receive() {
    body::Registers registers;
    registers.r[0] = 0x5566;
    registers.m[0] = 0x1234;
    const std::array<hdi::Word, 2> rx{0x12ab, 0x345678};
    hdi::Port port;
    irq::Arbiter<8, irq::PeripheralSources> arbiter;
    prepare(port, arbiter, hdi::rxVector, rx.data(), rx.size());
    dsp_lab::runtime::FixedWriteJournal<body::Word, unsigned, 3> full;
    assert(full.stage(0x100, 44));
    const auto limited = body::dispatch(registers, port, arbiter, {epoch, 512, true, false}, context,
                                        caller, read, vectorWord, full, 15);
    assert(limited.status == body::DispatchStatus::handler && limited.handler.status == body::Status::capacity);
    assert(full.size() == 1 && full.latest(0x100) == 44 && arbiter.pendingCount() == 1);
    assert(port.rxCount() == 2 && port.snapshot().waitingForReceive && registers.r[0] == 0x5566);

    dsp_lab::runtime::FixedWriteJournal<body::Word, unsigned, 16> writes;
    auto unsafe = caller;
    unsafe.safeStack = false;
    const auto rejected = body::dispatch(registers, port, arbiter, {epoch, 512, true, false}, context,
                                         unsafe, read, vectorWord, writes, 15);
    assert(rejected.status == body::DispatchStatus::handler && rejected.handler.status == body::Status::unknownStack);
    assert(arbiter.pendingCount() == 1 && port.rxCount() == 2 && writes.size() == 0);

    const auto wrongVector = [](unsigned address) -> std::optional<body::Word> {
        if (address == 0x61) return 0x523a1;
        return vectorWord(address);
    };
    const auto wrong = body::process(registers, port, {hdi::rxVector, epoch, caller, true, false},
                                     read, wrongVector, writes, 15);
    assert(wrong.status == body::Status::unknownCode && port.rxCount() == 2 && !writes.size());

    allocation_probe::allocations = 0;
    allocation_probe::trackAllocations = true;
    const auto result = body::dispatch(registers, port, arbiter, {epoch, 512, true, false}, context,
                                       caller, read, vectorWord, writes, 15);
    allocation_probe::trackAllocations = false;
    assert(!allocation_probe::allocations && result.status == body::DispatchStatus::applied);
    assert(result.handler.kind == body::Kind::receiveShort && result.earliestWake == epoch + 1);
    assert(result.handler.accessCount == 2 && !result.handler.accesses[0].receivePopped);
    assert(result.handler.accesses[1].receivePopped && result.handler.accesses[1].wakeAt == epoch + 10);
    assert(result.counters.instructions == epoch + 15 && result.counters.cycles == 539);
    assert(result.handler.returnedPC == caller.pc && result.handler.returnedStatus == caller.status);
    assert(port.rxCount() == 1 && !port.snapshot().waitingForReceive);
    assert(port.read(body::Space::x, hdi::horx, epoch + 15).value == rx[1]);
    assert(writes.size() == 4 && writes.latest(0x25) == 0x4b000 && writes.latest(0x4b07f) == rx[0]);
    assert(registers.r[0] == 0x5566 && registers.m[0] == 0x1234);
    assert(arbiter.pendingCount() == 0 && arbiter.before(result.context).status == irq::Status::prevented);
}

void transmit() {
    body::Registers registers;
    registers.a = -0x345aaabc12345;
    registers.r[4] = 0x31000;
    registers.m[4] = 0x777;
    hdi::Port port;
    irq::Arbiter<8, irq::PeripheralSources> arbiter;
    prepare(port, arbiter, hdi::txVector, nullptr, 0);
    dsp_lab::runtime::FixedWriteJournal<body::Word, unsigned, 16> writes;
    const body::Admission entry{hdi::txVector, epoch, caller, true, false};
    const auto limited = body::process(registers, port, entry, read, vectorWord, writes, 31);
    assert(limited.status == body::Status::budget && !port.txCount() && !writes.size());

    const auto unknown = [](body::Space, unsigned) -> std::optional<body::Word> { return {}; };
    const auto missing = body::process(registers, port, entry, unknown, vectorWord, writes, 32);
    assert(missing.status == body::Status::missingWord && !port.txCount() && !writes.size());

    const auto overflow = body::dispatch(registers, port, arbiter, {epoch, std::uint64_t(-2), true, false},
                                         context, caller, read, vectorWord, writes, 32);
    assert(overflow.status == body::DispatchStatus::overflow && !port.txCount() && !writes.size());
    assert(arbiter.pendingCount() == 1 && registers.r[4] == 0x31000 && registers.m[4] == 0x777);

    allocation_probe::allocations = 0;
    allocation_probe::trackAllocations = true;
    const auto result = body::process(registers, port, entry, read, vectorWord, writes, 32);
    allocation_probe::trackAllocations = false;
    assert(!allocation_probe::allocations && result && result.kind == body::Kind::transmitData);
    assert(result.instructions == 32 && result.cycles == 53 && result.accessCount == 1);
    assert(result.accesses[0].transmitWritten && result.accesses[0].wakeAt == epoch + 20);
    assert(port.txCount() == 1 && port.dequeueTX().value == -0x123456);
    assert(registers.a == -0x345aaabc12345 && registers.r[4] == 0x31000 && registers.m[4] == 0x777);
    assert(writes.latest(0xffffc7) == -0x123456 && writes.latest(0x2a) == 0x4c800);
}

void opaqueReturn() {
    body::Registers registers;
    const hdi::Word rx = 0xab;
    hdi::Port port;
    irq::Arbiter<8, irq::PeripheralSources> arbiter;
    prepare(port, arbiter, hdi::rxVector, &rx, 1);
    dsp_lab::runtime::FixedWriteJournal<body::Word, unsigned, 16> writes;
    const body::OpaqueCaller proof{true, true, true, true, true};
    const body::clock::Counters counters{epoch, 512, true, false};
    auto unsupported = context;
    unsupported.mode.arithmetic = 0x400u;
    const auto mode = body::dispatchOpaque(registers, port, arbiter, counters, unsupported,
                                           proof, read, vectorWord, writes, 15);
    assert(mode.status == body::DispatchStatus::invalidInput);
    auto unknownHost = proof;
    unknownHost.hostStableThroughReturn = false;
    const auto host = body::dispatchOpaque(registers, port, arbiter, counters, context,
                                           unknownHost, read, vectorWord, writes, 15);
    assert(host.status == body::DispatchStatus::handler && host.handler.status == body::Status::unknownHostHistory);
    const auto limited = body::dispatchOpaque(registers, port, arbiter, counters, context,
                                              proof, read, vectorWord, writes, 14);
    assert(limited.status == body::DispatchStatus::handler && limited.handler.status == body::Status::budget);
    assert(!limited.handler.continuationPreserved && !limited.handler.statusPreserved);
    assert(!writes.size() && port.rxCount() == 1 && port.snapshot().waitingForReceive && arbiter.pendingCount() == 1);

    allocation_probe::allocations = 0;
    allocation_probe::trackAllocations = true;
    const auto result = body::dispatchOpaque(registers, port, arbiter, counters, context,
                                             proof, read, vectorWord, writes, 15);
    allocation_probe::trackAllocations = false;
    assert(!allocation_probe::allocations && result.status == body::DispatchStatus::applied);
    assert(result.handler.continuationPreserved && result.handler.statusPreserved && result.handler.returnedRTI);
    assert(result.context.mode.mask == context.mode.mask && result.context.mode.arithmetic == context.mode.arithmetic);
    assert(result.counters.instructions == epoch + 15 && result.counters.cycles == 539);
    assert(writes.latest(0x4b07f) == rx && !port.rxCount() && !arbiter.pendingCount());
    assert(arbiter.before(result.context).status == irq::Status::prevented);
}
} // namespace

int main() {
    receive();
    transmit();
    opaqueReturn();
    std::cout << "PASS native stock HDI normal/opaque dispatch, exact wake/access effects, rollback and zero allocations\n";
}
