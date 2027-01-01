#include "virion/ti2_canonical_hdi_interrupt.hpp"
#include "dsp56kEmu/dsp.h"

#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
namespace body = virion::ti2::canonical_hdi_interrupt;
namespace hdi = body::hdi;
namespace irq = body::irq;
using namespace dsp56k;

static_assert(!g_useJIT, "Use the authenticated FORCE_INTERPRETER closure");
enum class Path { receiveShort, receiveLong, receiveCleared, transmitData, transmitEmpty };
struct Seed { EMemArea area; unsigned address, value; };
struct Counts { std::uint64_t checks = 0; unsigned generated = 0, wakeEpochs = 0, callbacks = 0, paired = 0; };
using Journal = dsp_lab::runtime::FixedWriteJournal<body::Word, unsigned, 32>;
constexpr unsigned ordinary = 0x1f10;
constexpr std::uint64_t triggerAt = 200;

void require(bool condition, const char* field) {
    if (!condition) throw std::runtime_error(field);
}

unsigned bits(std::uint64_t value) { return unsigned(value) & 0xffffffu; }
body::Word word(unsigned value) { return body::Word(dsp_lab::sign_extend(bits(value), 24)); }

template<class A, class B>
void equal(Counts& counts, A actual, B expected, const char* field) {
    ++counts.checks;
    if (std::uint64_t(actual) != std::uint64_t(expected)) {
        std::cerr << field << " original=" << std::hex << std::uint64_t(expected)
                  << " native=" << std::uint64_t(actual) << std::dec << '\n';
        throw std::runtime_error(field);
    }
}

struct Original {
    DefaultMemoryValidator validator;
    Peripherals56367 y;
    Peripherals56362 x{&y};
    Memory memory{validator, 0x100000, 0x100000, 0x20000};
    DSP core{memory, &x, &y};
    HDI08& host = x.getHDI08();
    std::array<std::uint64_t, 3> callbackEpochs{};

    explicit Original(const std::vector<Seed>& seed) {
        for (const auto& item : seed) memory.set(item.area, item.address, item.value);
        core.memWriteP(ordinary, 0);
        core.memWriteP(ordinary + 1, 0);
        core.setPC(ordinary);
        x.getEsaiClock().setEnabled(false);
        x.disableTimers(true);
        host.setHostStateChangedCallback([&] { callback(0); });
        host.setReadRxCallback([&] { callback(1); });
        host.setWriteTxCallback([&] { callback(2); });
    }

    ~Original() {
        host.setHostStateChangedCallback({});
        host.setReadRxCallback({});
        host.setWriteTxCallback({});
    }

    void callback(unsigned type) {
        require(callbackEpochs[type] == 0, "duplicate original HDI callback");
        callbackEpochs[type] = core.getInstructionCounter();
    }

    void set(EReg reg, unsigned value) { require(core.writeReg(reg, TReg24(bits(value))), "original register setter"); }

    unsigned get(EReg reg) {
        TReg24 value;
        require(core.readReg(reg, value), "original register readback");
        return value.var;
    }

    body::Registers registers() {
        body::Registers result;
        for (unsigned i = 0; i < 8; ++i) {
            result.r[i] = get(EReg(Reg_R0 + i));
            result.n[i] = get(EReg(Reg_N0 + i));
            result.m[i] = get(EReg(Reg_M0 + i));
        }
        result.x0 = word(get(Reg_X0));
        result.x1 = word(get(Reg_X1));
        result.y0 = word(get(Reg_Y0));
        result.y1 = word(get(Reg_Y1));
        TReg56 accumulator;
        require(core.readReg(Reg_A, accumulator), "original A");
        result.a = dsp_lab::sign_extend(accumulator.var, 56);
        require(core.readReg(Reg_B, accumulator), "original B");
        result.b = dsp_lab::sign_extend(accumulator.var, 56);
        return result;
    }

    void idleToTrigger() {
        x.resetDelayCycles(0, triggerAt);
        while (core.getInstructionCounter() < triggerAt) {
            core.setPC(ordinary);
            core.execInterpreter();
        }
        require(!core.hasPendingInterrupts(), "an early original HDI request appeared");
    }
};

void compareRegisters(Counts& counts, const body::Registers& native, const body::Registers& original) {
    for (unsigned i = 0; i < 8; ++i) {
        equal(counts, native.r[i], original.r[i], "R return");
        equal(counts, native.n[i], original.n[i], "N return");
        equal(counts, native.m[i], original.m[i], "M return");
    }
    equal(counts, native.x0, original.x0, "X0 return");
    equal(counts, native.x1, original.x1, "X1 return");
    equal(counts, native.y0, original.y0, "Y0 return");
    equal(counts, native.y1, original.y1, "Y1 return");
    equal(counts, native.a, original.a, "A return");
    equal(counts, native.b, original.b, "B return");
}

template<class T>
void compareOptional(Counts& counts, const std::optional<T>& a, const std::optional<T>& b, const char* field) {
    equal(counts, a.has_value(), b.has_value(), field);
    if (a) equal(counts, *a, *b, field);
}

void compareAccess(Counts& counts, const hdi::Access& a, const hdi::Access& b) {
    equal(counts, a.status, b.status, "access status");
    compareOptional(counts, a.value, b.value, "access value");
    compareOptional(counts, a.wakeAt, b.wakeAt, "access wake epoch");
    compareOptional(counts, a.pinsWritten, b.pinsWritten, "access pin value");
    equal(counts, a.hostStateChanged, b.hostStateChanged, "access host notification");
    equal(counts, a.receivePopped, b.receivePopped, "access RX notification");
    equal(counts, a.transmitWritten, b.transmitWritten, "access TX notification");
}

struct PortReturn {
    hdi::Snapshot snapshot;
    std::array<std::optional<hdi::Word>, 2> received{}, transmitted{};

    PortReturn(const hdi::Port& host, std::uint64_t epoch) : snapshot(host.snapshot()) {
        auto queue = host;
        require(queue.rxCount() <= received.size() && queue.txCount() <= transmitted.size(), "unexpected qualification queue length");
        for (std::size_t i = 0; i < received.size() && queue.rxCount(); ++i)
            received[i] = queue.read(hdi::Space::x, hdi::horx, epoch).value;
        for (std::size_t i = 0; i < transmitted.size() && queue.txCount(); ++i)
            transmitted[i] = queue.dequeueTX().value;
    }
};

void comparePort(Counts& counts, const PortReturn& a, const PortReturn& b) {
    const auto& x = a.snapshot;
    const auto& y = b.snapshot;
    equal(counts, x.control, y.control, "port control");
    equal(counts, x.status, y.status, "port status");
    equal(counts, x.portControl, y.portControl, "port control pins");
    equal(counts, x.direction, y.direction, "port direction");
    equal(counts, x.data, y.data, "port data");
    compareOptional(counts, x.pendingHostFlags, y.pendingHostFlags, "port host flags latch");
    equal(counts, x.lastReceiveAt, y.lastReceiveAt, "port last RX epoch");
    equal(counts, x.pendingTransmit, y.pendingTransmit, "port pending TX");
    equal(counts, x.waitingForReceive, y.waitingForReceive, "port RX service latch");
    equal(counts, x.prepared, y.prepared, "port prepared");
    for (unsigned i = 0; i < a.received.size(); ++i) {
        compareOptional(counts, a.received[i], b.received[i], "port RX word");
        compareOptional(counts, a.transmitted[i], b.transmitted[i], "port TX word");
    }
}

struct Row {
    const body::Registers registers;
    const Journal writes;
    const PortReturn host;
    const body::DispatchOutcome<body::BodyResult> returned;
};

template<class Return>
Row row(const body::Registers& registers, const Journal& writes, const hdi::Port& host,
        const body::DispatchOutcome<Return>& result) {
    return {registers, writes, PortReturn{host, result.counters.instructions},
            {result.status, result.decision, result.handler, result.counters, result.context, result.earliestWake}};
}

void compareRows(Counts& counts, const Row& a, const Row& b) {
    compareRegisters(counts, a.registers, b.registers);
    comparePort(counts, a.host, b.host);
    equal(counts, a.writes.size(), b.writes.size(), "ordered write count");
    for (std::size_t i = 0; i < a.writes.size(); ++i) {
        equal(counts, a.writes.at(i)->address, b.writes.at(i)->address, "ordered write address");
        equal(counts, a.writes.at(i)->value, b.writes.at(i)->value, "ordered write value");
    }
    const auto& x = a.returned;
    const auto& y = b.returned;
    equal(counts, x.status, y.status, "dispatch status");
    equal(counts, x.decision.status, y.decision.status, "FIFO decision");
    equal(counts, x.decision.vector, y.decision.vector, "FIFO vector");
    equal(counts, x.decision.at, y.decision.at, "FIFO epoch");
    equal(counts, x.decision.arrival, y.decision.arrival, "FIFO arrival");
    equal(counts, x.decision.token, y.decision.token, "FIFO token");
    equal(counts, x.decision.executePeripherals, y.decision.executePeripherals, "FIFO executePeripherals");
    equal(counts, x.handler.status, y.handler.status, "handler status");
    equal(counts, x.handler.kind, y.handler.kind, "handler branch");
    equal(counts, x.handler.instructions, y.handler.instructions, "handler instructions");
    equal(counts, x.handler.cycles, y.handler.cycles, "handler cycles");
    equal(counts, x.handler.returnedRTI, y.handler.returnedRTI, "handler RTI");
    equal(counts, x.handler.prevented, y.handler.prevented, "handler prevention");
    equal(counts, x.handler.peripheralStatus, y.handler.peripheralStatus, "handler peripheral status");
    equal(counts, x.handler.accessCount, y.handler.accessCount, "handler access count");
    for (unsigned i = 0; i < x.handler.accesses.size(); ++i) compareAccess(counts, x.handler.accesses[i], y.handler.accesses[i]);
    compareOptional(counts, x.earliestWake, y.earliestWake, "earliest wake");
    equal(counts, x.counters.instructions, y.counters.instructions, "returned instructions");
    equal(counts, x.counters.cycles, y.counters.cycles, "returned cycles");
    equal(counts, x.counters.prepared, y.counters.prepared, "returned counters prepared");
    equal(counts, x.counters.actualReset, y.counters.actualReset, "returned counters reset");
    equal(counts, x.context.instructions, y.context.instructions, "returned context instruction");
    equal(counts, x.context.mode.arithmetic, y.context.mode.arithmetic, "returned arithmetic mode");
    equal(counts, x.context.mode.mask, y.context.mode.mask, "returned mask");
    equal(counts, x.context.mode.processing, y.context.mode.processing, "returned processing mode");
    equal(counts, x.context.mode.prevented, y.context.mode.prevented, "returned context prevention");
    equal(counts, x.context.prepared, y.context.prepared, "returned context prepared");
    equal(counts, x.context.requestsCompleteThroughPrelude, y.context.requestsCompleteThroughPrelude,
          "returned request completeness");
}

Row check(const std::vector<Seed>& seed, Path path, unsigned variant, bool invertCCR, Counts& counts) {
    auto original = std::make_unique<Original>(seed);
    std::mt19937 noise(0x9860523bu + 256 * unsigned(path) + variant);
    const bool receive = path == Path::receiveShort || path == Path::receiveLong || path == Path::receiveCleared;
    const unsigned vector = receive ? hdi::rxVector : hdi::txVector;
    const unsigned entry = receive ? 0x5237d : 0x523a1;
    equal(counts, original->memory.get(MemArea_P, vector), 0x0bf080, "untouched vector JSR");
    equal(counts, original->memory.get(MemArea_P, vector + 1), entry, "untouched vector target");
    for (unsigned i = 0; i < 8; ++i) {
        original->set(EReg(Reg_R0 + i), noise());
        original->set(EReg(Reg_N0 + i), noise());
        original->set(EReg(Reg_M0 + i), std::array<unsigned, 4>{0xffffff, 127, 511, 0x12ffff}[(variant + i) % 4]);
    }
    for (const auto reg : {Reg_X0, Reg_X1, Reg_Y0, Reg_Y1}) original->set(reg, noise());
    original->core.writeReg(Reg_A, TReg56((std::uint64_t(noise()) << 24) ^ noise()));
    original->core.writeReg(Reg_B, TReg56((std::uint64_t(noise()) << 24) ^ noise()));
    original->set(Reg_SP, 0);
    original->core.writeReg(Reg_SC, TReg5(char(0)));
    original->set(Reg_LA, 0x23456);
    original->set(Reg_LC, 17);
    const unsigned mask = variant % 3;
    const unsigned ccr = (noise() & 0xffu) ^ (invertCCR ? 0xffu : 0u);
    const unsigned savedStatus = (mask << 8) | ccr | (variant & 1u ? 0x888000u : 0u);
    original->set(Reg_SR, savedStatus);

    const auto tail = variant % 2 ? 0x4ca7f : 0x4c812;
    const auto head = path == Path::transmitEmpty ? tail : 0x4c812u + variant + 1;
    original->memory.set(MemArea_X, 0x25, variant % 2 ? 0x4b07f : 0x4b011);
    original->memory.set(MemArea_X, 0x27, variant % 2 ? 0x4b3ff : 0x4b245);
    original->memory.set(MemArea_X, 0x29, head);
    original->memory.set(MemArea_X, 0x2a, tail);
    original->memory.set(MemArea_X, tail, bits(noise()));

    hdi::Snapshot hostSnapshot;
    hostSnapshot.prepared = true;
    hostSnapshot.control = word(original->host.readControlRegister());
    hostSnapshot.status = word(original->host.readStatusRegister());
    hostSnapshot.portControl = word(original->x.read(hdi::hpcr, Nop));
    hdi::Port host;
    equal(counts, host.prepareActual(hostSnapshot, nullptr, 0, nullptr, 0), hdi::Status::applied, "original port setup");
    const unsigned control = receive ? 0x1d : 0x1e;
    original->x.write(hdi::hpcr, 0x1c5e);
    original->x.write(hdi::hcr, control);
    require(host.write(hdi::Space::x, hdi::hpcr, 0x1c5e, 0).status == hdi::Status::applied &&
            host.write(hdi::Space::x, hdi::hcr, word(control), 0).status == hdi::Status::applied, "native enable");
    if (receive) {
        const auto marker = path == Path::receiveShort ? 0x80u : 0;
        const std::array<unsigned, 2> packet{(bits(noise()) & ~0x80u) | marker, bits(noise())};
        original->host.writeRX(packet.data(), packet.size());
        require(host.enqueueRX(0, packet.data(), packet.size()).status == hdi::Status::applied, "native RX enqueue");
    }

    original->idleToTrigger();
    original->core.setPC(ordinary + unsigned(invertCCR));
    original->core.execInterpreter();
    require(original->core.hasPendingInterrupt(vector), "live original HDI flag did not enqueue the selected vector");
    equal(counts, original->core.getInstructionCounter(), triggerAt + 1, "ordinary instruction before admission");
    const hdi::DMA dma{{}, true};
    const auto tick = host.exec(triggerAt, dma);
    equal(counts, tick.status, hdi::Status::applied, "stock HDI tick");
    require(tick.vector && *tick.vector == vector, "native live HDI vector");
    equal(counts, tick.nextVisitAt, original->x.getTargetClock(), "original prelude deadline");
    ++counts.generated;
    if (path == Path::receiveCleared) {
        original->host.clearRX();
        require(host.clearRX(triggerAt + 1).status == hdi::Status::applied, "native RX clear with queued IRQ");
    }

    auto registers = original->registers();
    std::vector<body::Word> expectedX(0xc0000), expectedY(0x20000), expectedP(0x20000);
    for (unsigned at = 0; at < expectedX.size(); ++at) expectedX[at] = word(original->memory.get(MemArea_X, at));
    for (unsigned at = 0; at < expectedY.size(); ++at) {
        expectedY[at] = word(original->memory.get(MemArea_Y, at));
        expectedP[at] = word(original->memory.get(MemArea_P, at));
    }
    const auto read = [&](body::Space area, unsigned at) -> std::optional<body::Word> {
        if (at >= expectedX.size()) return {};
        if (area == body::Space::x || at >= expectedY.size()) return expectedX[at];
        return expectedY[at];
    };
    const auto code = [&](unsigned at) -> std::optional<body::Word> {
        return at < expectedP.size() ? std::optional<body::Word>(expectedP[at]) : std::nullopt;
    };

    const auto admittedAt = original->core.getInstructionCounter();
    const auto admittedCycles = original->core.getCycles();
    const auto callerPC = unsigned(original->core.getPC().var);
    const irq::Context prelude{triggerAt, {0, mask, irq::Processing::ordinary, false}, true, true};
    auto context = prelude;
    context.instructions = admittedAt;
    irq::Arbiter<8, irq::PeripheralSources> arbiter;
    equal(counts, arbiter.prepareActual(prelude, nullptr, 0, true), irq::Status::ready, "native FIFO preparation");
    equal(counts, arbiter.before(prelude).status, irq::Status::runPeripherals, "native prelude admission");
    equal(counts, arbiter.publish(*tick.vector, irq::Publication::peripheralAfterPrelude, prelude),
          irq::Status::queued, "live native request publication");

    // Expose the first wake hint without an older target masking it. Only the
    // original peripheral deadline is initialized here. The queued vector,
    // firmware body and its MMIO instructions all stay untouched.
    original->callbackEpochs.fill(0);
    original->x.resetDelayCycles(admittedAt, hdi::idleDelay);
    original->core.execInterrupts();
    require(original->core.getProcessingMode() == DSP::LongInterrupt, "original vector did not enter its actual JSR");
    equal(counts, unsigned(original->core.getPC().var), entry, "actual live vector destination");
    for (unsigned step = 0; step < 64 && original->core.getProcessingMode() == DSP::LongInterrupt; ++step)
        original->core.execInterpreter();
    require(!original->core.hasPendingInterrupt(0, 0xff) && !original->core.hasPendingExternalInterrupts(),
            "original HDI queue did not complete");
    equal(counts, original->core.getProcessingMode(), DSP::DefaultPreventInterrupt, "actual original RTI prevention");

    auto opaqueRegisters = registers;
    auto opaqueHost = host;
    auto opaqueArbiter = arbiter;
    Journal writes, opaqueWrites;
    const auto result = body::dispatch(registers, host, arbiter, {admittedAt, admittedCycles, true, false},
                                       context, {callerPC, savedStatus, true, true, true, true, true},
                                       read, code, writes, 64);
    equal(counts, result.status, body::DispatchStatus::applied, "native IRQ dispatch");
    const auto opaque = body::dispatchOpaque(opaqueRegisters, opaqueHost, opaqueArbiter,
                                             {admittedAt, admittedCycles, true, false}, context,
                                             {true, true, true, true, true}, read, code, opaqueWrites, 64);
    equal(counts, opaque.status, body::DispatchStatus::applied, "opaque IRQ dispatch");
    require(opaque.handler.continuationPreserved && opaque.handler.statusPreserved,
            "opaque continuation and status preservation");
    equal(counts, callerPC, unsigned(original->core.getPC().var), "actual continuation preservation");
    equal(counts, savedStatus, original->get(Reg_SR), "actual saved status preservation");
    const auto normalRow = row(registers, writes, host, result);
    compareRows(counts, normalRow, row(opaqueRegisters, opaqueWrites, opaqueHost, opaque));
    equal(counts, opaqueArbiter.pendingCount(), arbiter.pendingCount(), "opaque FIFO count");
    equal(counts, opaqueArbiter.activeVector(), arbiter.activeVector(), "opaque active vector");
    equal(counts, opaqueArbiter.before(opaque.context).status, irq::Status::prevented, "opaque RTI inhibition");
    const auto expectedKind = path == Path::receiveShort ? body::Kind::receiveShort :
        receive ? body::Kind::receiveLong : path == Path::transmitData ? body::Kind::transmitData : body::Kind::transmitEmpty;
    equal(counts, result.handler.kind, expectedKind, "actual branch");
    equal(counts, result.decision.vector, vector, "actual FIFO head");
    equal(counts, result.counters.instructions, original->core.getInstructionCounter(), "retired instruction count");
    equal(counts, result.counters.cycles, original->core.getCycles(), "original model cycles");
    equal(counts, result.handler.returnedPC, unsigned(original->core.getPC().var), "return PC");
    equal(counts, result.handler.returnedStatus, original->get(Reg_SR), "saved status return");
    equal(counts, arbiter.pendingCount(), 0, "native pending after RTI");
    equal(counts, arbiter.before(result.context).status, irq::Status::prevented, "native RTI prevention");
    equal(counts, result.earliestWake.value_or(0), original->x.getTargetClock(), "exact original earliest wake");
    ++counts.wakeEpochs;
    std::array<std::uint64_t, 3> notifications{};
    for (unsigned i = 0; i < result.handler.accessCount; ++i) {
        const auto& event = result.handler.accesses[i];
        const auto at = event.wakeAt.value_or(0);
        if (event.hostStateChanged) notifications[0] = at;
        if (event.receivePopped) notifications[1] = at;
        if (event.transmitWritten) notifications[2] = at;
    }
    for (unsigned i = 0; i < notifications.size(); ++i) {
        equal(counts, notifications[i], original->callbackEpochs[i], "actual passive callback and epoch");
        counts.callbacks += notifications[i] != 0;
    }

    for (std::size_t i = 0; i < writes.size(); ++i) {
        const auto& item = *writes.at(i);
        const auto address = bits(item.address);
        if (address < expectedX.size()) expectedX[address] = item.value;
    }
    for (unsigned at = 0; at < expectedX.size(); ++at)
        equal(counts, expectedX[at], word(original->memory.get(MemArea_X, at)), "full X return image");
    for (unsigned at = 0; at < expectedY.size(); ++at) {
        equal(counts, expectedY[at], word(original->memory.get(MemArea_Y, at)), "full Y return image");
        equal(counts, expectedP[at], word(original->memory.get(MemArea_P, at)), "full P return image");
    }
    compareRegisters(counts, registers, original->registers());
    equal(counts, original->get(Reg_SP), 0, "caller SP");
    TReg5 loopStack;
    require(original->core.readReg(Reg_SC, loopStack), "read original SC");
    equal(counts, loopStack.var, 0, "caller SC");
    equal(counts, original->get(Reg_LA), 0x23456, "caller LA");
    equal(counts, original->get(Reg_LC), 17, "caller LC");
    equal(counts, host.snapshot().control, word(original->host.readControlRegister()), "HCR return");
    equal(counts, host.read(hdi::Space::x, hdi::hsr, result.counters.instructions).value.value_or(-1),
          word(original->host.readStatusRegister()), "HSR return");
    equal(counts, host.rxCount(), original->host.rxData().size(), "RX size at RTI");
    equal(counts, host.txCount(), original->host.txData().size(), "TX size at RTI");
    for (std::size_t i = 0; i < original->host.rxData().size(); ++i)
        equal(counts, host.read(hdi::Space::x, hdi::horx, result.counters.instructions).value.value_or(-1),
              word(original->host.rxData()[i]), "retained RX words");
    for (std::size_t i = 0; i < original->host.txData().size(); ++i)
        equal(counts, host.dequeueTX().value.value_or(-1), word(original->host.txData()[i]), "emitted TX words");
    return normalRow;
}
} // namespace

int main(int argc, char** argv) try {
    require(argc == 2, "usage: canonical_hdi_interrupt_check LOADER_SEED");
    std::ifstream input(argv[1]);
    std::vector<Seed> seed;
    unsigned area, address, value;
    while (input >> std::hex >> area >> address >> value) seed.push_back({EMemArea(area), address, value});
    require(input.eof() && !seed.empty(), "authenticated loader seed required");

    Counts counts;
    for (auto path : {Path::receiveShort, Path::receiveLong, Path::receiveCleared, Path::transmitData, Path::transmitEmpty})
        for (unsigned variant = 0; variant < 4; ++variant) {
            const auto baseline = check(seed, path, variant, false, counts);
            const auto complementaryCCR = check(seed, path, variant, true, counts);
            compareRows(counts, baseline, complementaryCCR);
            ++counts.paired;
        }
    require(counts.generated == 40 && counts.wakeEpochs == 40 && counts.callbacks == 32 && counts.paired == 20,
            "HDI coverage is incomplete");
    std::cout << "PASS untouched stock HDI RX60/TX62 vectors through live routing and RTI"
              << " scenarios=40 opaque_pairs=" << counts.paired << " requests=" << counts.generated << " wakes=" << counts.wakeEpochs
              << " callbacks=" << counts.callbacks << " exact_checks=" << counts.checks << '\n';
    return 0;
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
