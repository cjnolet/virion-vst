#pragma once

#include "ti2_canonical_esai_clock.hpp"
#include "ti2_canonical_hdi08.hpp"
#include "ti2_canonical_irq_arbitration.hpp"
#include "ti2_canonical_registers.hpp"
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::canonical_hdi_interrupt {
namespace hdi = canonical_hdi08;
namespace irq = canonical_irq_arbitration;
namespace clock = canonical_esai_clock;
using Registers = canonical_registers::State;
using hdi::Space;
using hdi::Word;

enum class Status { applied, invalidInput, masked, unsupportedSource, unknownCode,
                    unknownStack, unknownHostHistory, unsupportedMode, missingWord,
                    invalidAddress, capacity, peripheral, budget, clockOverflow };
enum class Kind { receiveShort, receiveLong, transmitData, transmitEmpty };

struct Caller {
    unsigned pc = 0, status = 0;
    bool prepared = false, safeStack = false, knownFixedBodies = false;
    bool hostStableThroughReturn = false, requestsCompleteThroughReturn = false;
};

struct OpaqueCaller {
    bool prepared = false, safeStack = false, knownFixedBodies = false;
    bool hostStableThroughReturn = false, requestsCompleteThroughReturn = false;
};

struct Admission {
    unsigned vector = 0;
    std::uint64_t instructions = 0;
    Caller caller{};
    bool ordinary = false, prevented = false;
};

struct BodyResult {
    Status status = Status::invalidInput;
    Kind kind = Kind::receiveLong;
    std::uint64_t instructions = 0, cycles = 0;
    bool returnedRTI = false, prevented = false;
    std::array<hdi::Access, 2> accesses{};
    unsigned accessCount = 0;
    hdi::Status peripheralStatus = hdi::Status::unprepared;
    explicit operator bool() const noexcept { return status == Status::applied; }
};

struct Result : BodyResult {
    unsigned returnedPC = 0, returnedStatus = 0;
};

struct OpaqueResult : BodyResult {
    bool continuationPreserved = false, statusPreserved = false;
};

namespace detail {
inline bool supported(unsigned vector) noexcept {
    return vector == hdi::rxVector || vector == hdi::txVector;
}

inline unsigned bits(std::uint64_t value) noexcept {
    return unsigned(value) & 0xffffffu;
}

inline Word word(std::uint64_t value) noexcept {
    return Word(dsp_lab::sign_extend(bits(value), 24));
}

template<class Read, class Writes>
class Handler {
    const Read& read_;
    Writes& writes_;
    Registers& registers_;
    hdi::Port& port_;
    const std::uint64_t epoch_;

    Word readRAM(unsigned address) noexcept {
        if (!result) return 0;
        const auto key = canonical_bus::key(Space::x, address);
        if (!key || address >= canonical_bus::peripheralBegin) {
            result.status = Status::invalidAddress;
            return 0;
        }
        auto value = writes_.latest(*key);
        if (!value) value = read_(Space::x, address);
        if (value && wave_cache::word(*value)) return *value;
        result.status = Status::missingWord;
        return 0;
    }

    void store(unsigned address, Word value, bool io = false) noexcept {
        if (!result) return;
        const auto key = canonical_bus::key(Space::x, address);
        if (!key || (address >= canonical_bus::peripheralBegin && !io)) result.status = Status::invalidAddress;
        else if (!writes_.stage(*key, value)) result.status = Status::capacity;
    }

    void step(unsigned reg, dsp_lab::runtime::AddressDirection direction) noexcept {
        if (!result) return;
        const auto next = dsp_lab::runtime::advanceDsp56300Address24(registers_.r[reg], 1,
                                                                   registers_.m[reg], direction);
        if (next) registers_.r[reg] = *next;
        else result.status = Status::invalidAddress;
    }

    bool record(const hdi::Access& access) noexcept {
        if (access.status == hdi::Status::applied) {
            result.accesses[result.accessCount++] = access;
            return true;
        }
        result.status = Status::peripheral;
        result.peripheralStatus = access.status;
        return false;
    }

    Word readHost(hdi::RxRead mode, unsigned offset) noexcept {
        if (!result) return 0;
        const auto access = port_.read(Space::x, hdi::horx, epoch_ + offset, mode);
        return record(access) ? *access.value : 0;
    }

    void writeHost(unsigned address, Word value) noexcept {
        if (!result) return;
        if (record(port_.write(Space::x, address, value, epoch_ + 20))) store(address, value, true);
    }

    void pushScratch(Word value) noexcept {
        store(registers_.r[4], value);
        step(4, dsp_lab::runtime::AddressDirection::add);
    }

    Word popScratch() noexcept {
        const auto value = readRAM(registers_.r[4]);
        step(4, dsp_lab::runtime::AddressDirection::subtract);
        return value;
    }

public:
    BodyResult result{Status::applied};

    Handler(const Read& read, Writes& writes, Registers& registers, hdi::Port& port,
            std::uint64_t epoch) noexcept
        : read_(read), writes_(writes), registers_(registers), port_(port), epoch_(epoch) {}

    // P5237D peeks bit 7 before moving the same word into one of two X rings.
    void receive() noexcept {
        const bool shortRing = bits(readHost(hdi::RxRead::bitTest, 1)) & 0x80u;
        result.kind = shortRing ? Kind::receiveShort : Kind::receiveLong;
        result.instructions = 15;
        result.cycles = shortRing ? 27 : 29;
        store(0x1d, word(registers_.r[0]));
        store(0x1e, word(registers_.m[0]));
        const unsigned pointer = shortRing ? 0x25 : 0x27;
        registers_.r[0] = bits(readRAM(pointer));
        registers_.m[0] = shortRing ? 0x7f : 0x1ff;
        const auto received = readHost(hdi::RxRead::pop, 10);
        store(registers_.r[0], received);
        step(0, dsp_lab::runtime::AddressDirection::add);
        store(pointer, word(registers_.r[0]));
        registers_.r[0] = bits(readRAM(0x1d));
        registers_.m[0] = bits(readRAM(0x1e));
    }

    // P523A1 saves the caller, then P52396 drains one word or clears HTIE.
    void transmit() noexcept {
        store(0x1d, word(registers_.m[4]));
        store(0x1e, word(registers_.r[4]));
        registers_.r[4] = 0x1f;
        registers_.m[4] = 0xffffff;
        const auto accumulator = std::uint64_t(registers_.a);
        pushScratch(Word(dsp_lab::sign_extend((accumulator >> 48) & 0xffu, 8)));
        pushScratch(word(accumulator >> 24));
        pushScratch(word(accumulator));
        pushScratch(registers_.x0);
        pushScratch(word(registers_.r[0]));
        store(registers_.r[4], word(registers_.m[0]));

        const auto tail = readRAM(0x2a);
        const auto head = readRAM(0x29);
        registers_.r[0] = bits(tail);
        registers_.m[0] = 0x27f;
        if (tail == head) {
            result.kind = Kind::transmitEmpty;
            result.instructions = 31;
            result.cycles = 51;
            writeHost(hdi::hcr, word(bits(port_.snapshot().control) & ~2u));
        } else {
            result.kind = Kind::transmitData;
            result.instructions = 32;
            result.cycles = 53;
            const auto value = readRAM(registers_.r[0]);
            writeHost(hdi::hotx, value);
            step(0, dsp_lab::runtime::AddressDirection::add);
            store(0x2a, word(registers_.r[0]));
        }

        registers_.m[0] = bits(popScratch());
        registers_.r[0] = bits(popScratch());
        registers_.x0 = popScratch();
        const auto a0 = bits(popScratch());
        const auto a1 = bits(popScratch());
        const auto a2 = bits(popScratch()) & 0xffu;
        registers_.a = dsp_lab::sign_extend((std::uint64_t(a2) << 48) | (std::uint64_t(a1) << 24) | a0, 56);
        registers_.r[4] = bits(readRAM(registers_.r[4]));
        registers_.m[4] = bits(readRAM(0x1d));
    }
};

template<class Read, class ReadP, class Writes>
BodyResult executeBody(Registers& registers, hdi::Port& port, unsigned vector,
                       std::uint64_t instructions, const Read& read, const ReadP& readP,
                       Writes& writes, std::uint64_t budget) noexcept {
    const auto jsr = readP(vector);
    const auto body = readP(vector + 1);
    if (!jsr || !body || !wave_cache::word(*jsr) || !wave_cache::word(*body)) return {Status::missingWord};
    const bool receive = vector == hdi::rxVector;
    if (bits(*jsr) != 0x0bf080u || bits(*body) != (receive ? 0x5237du : 0x523a1u)) return {Status::unknownCode};
    if ((receive ? 10u : 20u) > std::numeric_limits<std::uint64_t>::max() - instructions)
        return {Status::clockOverflow};
    for (unsigned i = 0; i < registers.r.size(); ++i)
        if (registers.r[i] > 0xffffffu || registers.n[i] > 0xffffffu || registers.m[i] > 0xffffffu) return {};
    for (auto value : {registers.x0, registers.x1, registers.y0, registers.y1})
        if (!wave_cache::word(value)) return {};
    constexpr std::int64_t accumulatorLimit = std::int64_t(1) << 55;
    if (registers.a < -accumulatorLimit || registers.a >= accumulatorLimit ||
        registers.b < -accumulatorLimit || registers.b >= accumulatorLimit) return {};

    Handler<Read, Writes> handler{read, writes, registers, port, instructions};
    if (receive) handler.receive();
    else handler.transmit();
    auto result = handler.result;
    if (!result) {
        BodyResult failure{result.status};
        failure.peripheralStatus = result.peripheralStatus;
        return failure;
    }
    if (result.instructions > budget) return {Status::budget};
    if (result.instructions > std::numeric_limits<std::uint64_t>::max() - instructions)
        return {Status::clockOverflow};
    result.returnedRTI = result.prevented = true;
    return result;
}

template<class Read, class ReadP, class Writes>
Result execute(Registers& registers, hdi::Port& port, const Admission& entry,
               const Read& read, const ReadP& readP, Writes& writes, std::uint64_t budget) noexcept {
    const auto& caller = entry.caller;
    if (!caller.prepared || !entry.ordinary || entry.prevented || !port.snapshot().prepared ||
        caller.pc > 0xffffffu || caller.status > 0xffffffu) return {};
    if (((caller.status >> 8) & 3u) == 3u) return {{Status::masked}};
    if (!supported(entry.vector)) return {{Status::unsupportedSource}};
    if (!caller.safeStack) return {{Status::unknownStack}};
    if (!caller.knownFixedBodies) return {{Status::unknownCode}};
    if (!caller.hostStableThroughReturn) return {{Status::unknownHostHistory}};
    if ((caller.status & ~0x038c00u) & 0x326c00u) return {{Status::unsupportedMode}};
    Result result{executeBody(registers, port, entry.vector, entry.instructions, read, readP, writes, budget)};
    if (result) {
        result.returnedPC = caller.pc;
        result.returnedStatus = caller.status;
    }
    return result;
}
} // namespace detail

// The caller authenticates the fixed body, safe stack and stable host
// ingress through RTI. Return the ordered concrete access effects for the
// caller to publish once. A failed path leaves all three owners untouched.
template<class Read, class ReadP, class Writes>
Result process(Registers& registers, hdi::Port& port, const Admission& entry,
               const Read& read, const ReadP& readP, Writes& writes, std::uint64_t budget) noexcept {
    auto nextRegisters = registers;
    auto nextPort = port;
    auto nextWrites = writes;
    const auto result = detail::execute(nextRegisters, nextPort, entry, read, readP, nextWrites, budget);
    if (result) {
        registers = nextRegisters;
        port = nextPort;
        writes = nextWrites;
    }
    return result;
}

enum class DispatchStatus { applied, invalidInput, notAdmitted, otherSource, arbitration, handler, overflow };
template<class Return>
struct DispatchOutcome {
    DispatchStatus status = DispatchStatus::invalidInput;
    irq::Decision decision{};
    Return handler{};
    clock::Counters counters{};
    irq::Context context{};
    std::optional<std::uint64_t> earliestWake{};
};
using DispatchResult = DispatchOutcome<Result>;
using OpaqueDispatchResult = DispatchOutcome<OpaqueResult>;

namespace detail {
template<class Return, std::size_t Capacity, class Writes, class Execute>
DispatchOutcome<Return> dispatchAdmitted(Registers& registers, hdi::Port& port,
                                        irq::Arbiter<Capacity, irq::PeripheralSources>& arbiter,
                                        const clock::Counters& counters, const irq::Context& context,
                                        Writes& writes, const Execute& execute) noexcept {
    DispatchOutcome<Return> result;
    if (!counters.prepared || counters.instructions != context.instructions) return result;
    auto nextArbiter = arbiter;
    result.decision = nextArbiter.before(context);
    if (result.decision.status != irq::Status::admit) {
        switch (result.decision.status) {
        case irq::Status::runPeripherals: case irq::Status::masked: case irq::Status::prevented:
        case irq::Status::handlerRequired: case irq::Status::ordinaryRequired:
            result.status = DispatchStatus::notAdmitted;
            break;
        default: result.status = DispatchStatus::arbitration; break;
        }
        return result;
    }
    if (!supported(result.decision.vector)) {
        result.status = DispatchStatus::otherSource;
        return result;
    }
    if (nextArbiter.admit(result.decision) != irq::Status::handlerRequired) {
        result.status = DispatchStatus::arbitration;
        return result;
    }

    auto nextRegisters = registers;
    auto nextPort = port;
    auto nextWrites = writes;
    result.handler = execute(nextRegisters, nextPort, nextWrites, result.decision.vector);
    if (!result.handler) {
        result.status = DispatchStatus::handler;
        return result;
    }
    if (result.handler.cycles > std::numeric_limits<std::uint64_t>::max() - counters.cycles) {
        result.status = DispatchStatus::overflow;
        return result;
    }
    result.counters = {counters.instructions + result.handler.instructions,
                       counters.cycles + result.handler.cycles, true, false};
    result.context = {result.counters.instructions, {context.mode.arithmetic, context.mode.mask,
                      irq::Processing::ordinary, result.handler.prevented}, true, true};
    if (nextArbiter.completeHandler(result.decision.vector, result.context) != irq::Status::ready) {
        result.status = DispatchStatus::arbitration;
        return result;
    }
    result.earliestWake = result.handler.accesses[0].wakeAt;
    registers = nextRegisters;
    port = nextPort;
    writes = nextWrites;
    arbiter = nextArbiter;
    result.status = DispatchStatus::applied;
    return result;
}
} // namespace detail

// Admit the actual FIFO head, finish the selected HDI body and preserve the
// real following RTI inhibition. The board applies the returned wake hint to
// its existing deadline and publishes the successful access effects.
template<std::size_t Capacity, class Read, class ReadP, class Writes>
DispatchResult dispatch(Registers& registers, hdi::Port& port,
                        irq::Arbiter<Capacity, irq::PeripheralSources>& arbiter,
                        const clock::Counters& counters, const irq::Context& context, const Caller& caller,
                        const Read& read, const ReadP& readP, Writes& writes, std::uint64_t budget) noexcept {
    if (!caller.prepared || !caller.requestsCompleteThroughReturn ||
        context.mode.arithmetic != (caller.status & 0x326c00u) ||
        context.mode.mask != ((caller.status >> 8) & 3u)) return {};
    const auto execute = [&](Registers& next, hdi::Port& host, Writes& pending, unsigned vector) noexcept {
        const Admission entry{vector, counters.instructions, caller,
                              context.mode.processing == irq::Processing::ordinary, context.mode.prevented};
        return detail::execute(next, host, entry, read, readP, pending, budget);
    };
    return detail::dispatchAdmitted<Result>(registers, port, arbiter, counters, context, writes, execute);
}

// The retained caller owns its interrupted continuation and saved status.
// Fixed-body RTI preserves both. Only the actual mask and a zero arithmetic
// projection enter this path, and no numerical PC or status is synthesized.
template<std::size_t Capacity, class Read, class ReadP, class Writes>
OpaqueDispatchResult dispatchOpaque(Registers& registers, hdi::Port& port,
                                    irq::Arbiter<Capacity, irq::PeripheralSources>& arbiter,
                                    const clock::Counters& counters, const irq::Context& context,
                                    const OpaqueCaller& caller, const Read& read, const ReadP& readP,
                                    Writes& writes, std::uint64_t budget) noexcept {
    if (!caller.prepared || !caller.requestsCompleteThroughReturn ||
        !context.prepared || context.mode.arithmetic || context.mode.mask > 3) return {};
    const auto execute = [&](Registers& next, hdi::Port& host, Writes& pending, unsigned vector) noexcept -> OpaqueResult {
        if (!host.snapshot().prepared) return {};
        if (!caller.safeStack) return {{Status::unknownStack}};
        if (!caller.knownFixedBodies) return {{Status::unknownCode}};
        if (!caller.hostStableThroughReturn) return {{Status::unknownHostHistory}};
        return {detail::executeBody(next, host, vector, counters.instructions, read, readP, pending, budget)};
    };
    auto result = detail::dispatchAdmitted<OpaqueResult>(registers, port, arbiter, counters, context, writes, execute);
    if (result.status == DispatchStatus::applied) result.handler.continuationPreserved = result.handler.statusPreserved = true;
    return result;
}
} // namespace virion::ti2::canonical_hdi_interrupt
