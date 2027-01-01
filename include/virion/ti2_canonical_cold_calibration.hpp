#pragma once

#include "ti2_canonical_frame_service.hpp"
#include "ti2_canonical_global_reset.hpp"
#include "ti2_canonical_voice_initialization.hpp"

namespace virion::ti2::canonical_cold_calibration {
using Registers = canonical_registers::State;
using ReturnStack = canonical_registers::ReturnStack;
using Word = wave_cache::Word;
using I = wave_cache::I;
using Space = wave_cache::Space;
using Status = canonical_clock::Status;
using Journal = program_context::Journal;

enum class Entry : unsigned {
    start = 0x52e1d,
    restart = 0x52e29,
    samplePoll = 0x52e58,
    evaluate = 0x52e5e,
    alignmentPoll = 0x52e8a,
    initializePanel = 0x52e95,
    disablePanel = 0x52e73,
};
struct Result {
    unsigned continuation = 0;
    unsigned settlingToggles = 0;
    bool waiting = false;
    bool complete = false;
};
struct InterruptReturn { unsigned pc = 0, savedStatus = 0; };

namespace detail {
using canonical_clock::detail::bits;
using canonical_clock::detail::raw;
using canonical_clock::detail::transfer;
using canonical_clock::detail::unit;
using canonical_clock::detail::wrap;

struct RejectReset {
    template<class Read, class Writes>
    canonical_global_reset::Status operator()(unsigned, Registers&, const Read&, Writes&) const noexcept {
        return canonical_global_reset::Status::unsupportedCall;
    }
};

template<class Read, class Writes>
struct Machine {
    Registers& r;
    canonical_clock::detail::IO<Read, Writes> io;
    Result result{};

    Word x(unsigned at) noexcept { return io.get(Space::x, at); }
    void sx(unsigned at, Word value) noexcept { io.put(Space::x, at, value); }
    void move(unsigned index) noexcept {
        if (io.status != Status::applied) return;
        const auto next = dsp_lab::runtime::advanceDsp56300Address24(
            r.r[index], 1, r.m[index], dsp_lab::runtime::AddressDirection::add);
        if (next) r.r[index] = *next;
        else io.status = Status::invalidAddress;
    }
    template<class Program>
    void copyCode(const Program& code, unsigned source, unsigned destination) noexcept {
        if (io.status != Status::applied) return;
        auto value = io.writes.latest(*canonical_memory::Owner::key(canonical_memory::Area::p, source));
        if (!value) value = code(source);
        if (!value || !wave_cache::word(*value)) {
            io.status = Status::missingWord;
            return;
        }
        r.x0 = *value;
        if (!io.writes.stage(*canonical_memory::Owner::key(canonical_memory::Area::p, destination), r.x0))
            io.status = Status::capacity;
    }
    bool seed() noexcept {
        namespace voice = canonical_voice_initialization;
        voice::Reject calls;
        const auto seeded = voice::process(0x922, r, io.original, io.writes, calls);
        if (seeded) return true;
        using S = voice::Status;
        switch (seeded.status) {
        case S::missingWord: io.status = Status::missingWord; break;
        case S::invalidAddress: io.status = Status::invalidAddress; break;
        case S::capacity: io.status = Status::capacity; break;
        default: io.status = Status::invalidInput; break;
        }
        return false;
    }
    template<class Program>
    void start(const Program& code, bool first) noexcept {
        if (first) {
            r.x0 = 1; sx(0x483d7, r.x0);
            r.x0 = 0x48380; sx(0x2b, r.x0);
            r.x0 = 0x1f; sx(0x483d0, r.x0);
        }
        sx(0xffff8f, raw(bits(x(0xffff8f)) & ~2u));
        r.x0 = 0x48380; sx(0x2b, r.x0);
        r.x0 = 0x483c0; sx(0x2c, r.x0);
        sx(0xffff90, 0x183); sx(0xffff91, 0x41);
        if (io.status != Status::applied || !seed()) return;
        r.a = dsp_lab::runtime::detail::floorShiftI64<21>(I(io.get(Space::y, 0x46ac3)) * unit);
        if (r.a < 0) r.a = -r.a;
        result.settlingToggles = unsigned(transfer(r.a));
        // Each pair of HCKR writes brackets an original 70-iteration delay.
        // The peripheral owner schedules those delays and delivers events.
        for (unsigned i = 0; i < result.settlingToggles; ++i) {
            sx(0xffff90, 0x183); sx(0xffff90, 0x181);
        }
        sx(0xffff90, 0x183); sx(0xffff91, 0x41);
        sx(0xffff8f, raw(bits(x(0xffff8f)) | 2u));
        copyCode(code, 0x4f1bf, 0x4f1be);
        copyCode(code, 0x4f1c1, 0x293);
        result.continuation = unsigned(Entry::samplePoll);
    }
    void samplePoll() noexcept {
        r.a = I(x(0x2b)) * unit;
        r.x0 = 0x4839e;
        result.waiting = r.a < I(r.x0) * unit;
        result.continuation = unsigned(result.waiting ? Entry::samplePoll : Entry::evaluate);
    }
    void evaluate() noexcept {
        r.r[0] = 0x48381;
        r.b = 0;
        r.x0 = raw(0x800000);
        for (unsigned i = 0; i < 29 && io.status == Status::applied; ++i) {
            r.a = I(x(r.r[0])) * unit;
            move(0);
            r.b = wrap(r.b + r.a);
            if (r.a == I(r.x0) * unit) {
                r.a = I(raw(r.r[0])) * unit;
                r.x0 = 0x48382;
                r.b = I(x(0x2b)) * unit;
                r.a = wrap(r.a - I(r.x0) * unit);
                r.b = wrap(r.b - r.a);
                sx(0x2b, transfer(r.b));
                result.continuation = unsigned(Entry::alignmentPoll);
                return;
            }
        }
        r.a = wrap(I(x(0x483d7)) * unit + unit);
        if (r.a > 100 * unit) r.b = 0;
        sx(0x483d7, transfer(r.a));
        result.continuation = unsigned(r.b ? Entry::restart : Entry::disablePanel);
    }
    void alignmentPoll() noexcept {
        r.a = I(x(0x2b)) * unit;
        r.x0 = 0x48386;
        if (r.a != I(r.x0) * unit) {
            result.waiting = true;
            result.continuation = unsigned(Entry::alignmentPoll);
            return;
        }
        r.a = I(x(0x48380)) * unit;
        result.continuation = unsigned(r.a == I(raw(0xa90000)) * unit ? Entry::initializePanel : Entry::restart);
    }
    template<class Program>
    void disable(const Program& code) noexcept {
        sx(0x483d7, transfer(r.b));
        sx(0xffff91, 0);
        sx(0xffff8f, raw(bits(x(0xffff8f)) & ~2u));
        copyCode(code, 0x4f1c0, 0x4f1be);
        copyCode(code, 0x4f1c2, 0x293);
        if (io.status != Status::applied) return;
        // P52EC7 emits the original disabled-panel notification through the
        // same MIDI queue as the adjacent P52ED2 and P52EE0 cases.
        r.x0 = 0x50000;
        io.put(Space::y, 0x482ec, r.x0);
        io.status = canonical_frame_service::process(0x52548, r, io.original, io.writes);
        for (auto value : {Word(0), Word(0x7f0000)}) {
            if (io.status != Status::applied) return;
            r.y0 = value;
            const auto at = dsp_lab::runtime::advanceDsp56300Address24(
                r.r[0], 1, r.m[0], dsp_lab::runtime::AddressDirection::subtract);
            if (!at) { io.status = Status::invalidAddress; return; }
            r.r[0] = *at;
            sx(r.r[0], r.y0);
        }
        if (io.status == Status::applied)
            io.status = canonical_frame_service::process(0x52551, r, io.original, io.writes);
        result.complete = true;
    }
    void initialize() noexcept {
        namespace reset = canonical_global_reset;
        // P52E95 does not call an external body, but the shared reset owner
        // uses the same callback type for controller replay.
        RejectReset calls;
        reset::Result resetResult;
        const auto status = reset::process(reset::Entry::frontpanel52E95, r, io.original,
                                           io.writes, calls, resetResult);
        if (status != reset::Status::applied) {
            using S = reset::Status;
            io.status = status == S::missingWord ? Status::missingWord :
                        status == S::invalidAddress ? Status::invalidAddress :
                        status == S::capacity ? Status::capacity : Status::invalidInput;
            return;
        }
        result.complete = true;
    }
    void interrupt() noexcept {
        sx(0x2d, raw(r.r[0])); sx(0x2e, raw(r.r[1]));
        sx(0x2f, raw(r.m[0])); sx(0x30, raw(r.m[1]));
        r.r[0] = bits(x(0x2c)); r.m[0] = 0xf;
        r.r[1] = bits(x(0x2b)); r.m[1] = bits(x(0x483d0));
        const auto sent = x(r.r[0]);
        move(0); sx(0xffff93, sent);
        const auto received = x(0xffff94);
        sx(r.r[1], received); move(1);
        sx(0x2c, raw(r.r[0])); sx(0x2b, raw(r.r[1]));
        r.r[0] = bits(x(0x2d)); r.r[1] = bits(x(0x2e));
        r.m[0] = bits(x(0x2f)); r.m[1] = bits(x(0x30));
    }
};
} // namespace detail

// The native P52E1D/P52E29 sequence stops at the original polling boundaries.
// Neither advancing the ADC cursor nor a successful probe is inferred.
// Port writes and code-vector copies stay ordered in the caller's journal.
template<class Read, class Program, class Writes = Journal>
Status process(Entry entry, Registers& registers, unsigned actualStatus, const Read& read,
               const Program& code, Writes& writes, Result& result) noexcept {
    // S0/S1, SC and SA have a different transfer/zero-DO contract.
    if (actualStatus > 0xffffffu || (actualStatus & 0x022c00u)) return Status::invalidInput;
    auto next = registers;
    auto pending = writes;
    const auto valid = canonical_clock::process(0x101, next, read, pending);
    if (valid != Status::applied) return valid;
    detail::Machine<Read, Writes> machine{next, {read, pending}};
    switch (entry) {
    case Entry::start: case Entry::restart: machine.start(code, entry == Entry::start); break;
    case Entry::samplePoll: machine.samplePoll(); break;
    case Entry::evaluate: machine.evaluate(); break;
    case Entry::alignmentPoll: machine.alignmentPoll(); break;
    case Entry::initializePanel: machine.initialize(); break;
    case Entry::disablePanel: machine.disable(code); break;
    default: return Status::unsupportedEntry;
    }
    if (machine.io.status != Status::applied) return machine.io.status;
    registers = next; writes = pending; result = machine.result;
    return Status::applied;
}

// CPU body for an admitted SHI ADC interrupt. The original RTI retains the
// caller's exact frame. The read supplies the already-admitted HRX word.
template<class Read, class Writes = Journal>
Status interrupt(Registers& registers, const Read& read, Writes& writes,
                 const ReturnStack& stack, unsigned savedStatus,
                 InterruptReturn& returned) noexcept {
    if (!stack.valid() || !stack.size) return Status::missingStack;
    if (savedStatus > 0xffffffu || (savedStatus & 0x322c00u)) return Status::invalidInput;
    auto next = registers;
    auto pending = writes;
    const auto valid = canonical_clock::process(0x101, next, read, pending);
    if (valid != Status::applied) return valid;
    detail::Machine<Read, Writes> machine{next, {read, pending}};
    machine.interrupt();
    if (machine.io.status != Status::applied) return machine.io.status;
    registers = next; writes = pending; returned = {stack.top[0], savedStatus};
    return Status::applied;
}
} // namespace virion::ti2::canonical_cold_calibration
