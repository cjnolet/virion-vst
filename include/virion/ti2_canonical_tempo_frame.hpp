#pragma once

#include "ti2_canonical_clock.hpp"
#include "ti2_canonical_esai_clock.hpp"
#include <dsp_lab/runtime_accumulator_flags.hpp>
#include <algorithm>
#include <limits>
#include <utility>

namespace virion::ti2::canonical_tempo_frame {
using Registers = canonical_registers::State;
using ReturnStack = canonical_registers::ReturnStack;
using Counters = canonical_esai_clock::Counters;
using Space = wave_cache::Space;
using Word = wave_cache::Word;
using I = wave_cache::I;

inline constexpr unsigned entry = 0x53842;
inline constexpr unsigned terminal = 0x53107;
inline constexpr unsigned pulseEntry = 0x53109;
inline constexpr unsigned pulseTerminal = 0x5310b;

struct Cursor {
    Registers registers;
    ReturnStack returns;
    Counters counters;
    unsigned status = 0;
    unsigned pc = entry;
    // Status words pushed by the two calls owned by this span. The enclosing
    // frame retains the lower halves of its older return frames separately.
    std::optional<unsigned> outerStatus;
    std::optional<unsigned> tempoStatus;
};

enum class Status { applied, complete, invalidContext, eventBoundary, missingWord,
                    unsupportedSelector, capacity, clockOverflow };

namespace detail {
using namespace canonical_clock::detail;
namespace dsp = dsp_lab::runtime;
inline constexpr auto mask = 0xffffffffffffffULL;

inline std::uint64_t raw56(I value) noexcept { return std::uint64_t(value) & mask; }
inline I aligned(Word value) noexcept { return I(value) * unit; }
inline I lowInto(I value, Word low) noexcept { return wrap((value & ~I(0xffffff)) + bits(low)); }
inline bool less(unsigned status) noexcept { return bool(status & 8u) != bool(status & 2u); }

inline void push(ReturnStack& returns, unsigned continuation) noexcept {
    auto first = returns.top.begin();
    std::move_backward(first, first + returns.size, first + returns.size + 1);
    ++returns.size;
    returns.top[0] = continuation;
}

inline void pop(ReturnStack& returns) noexcept {
    --returns.size;
    std::move(returns.top.begin() + 1, returns.top.begin() + returns.size + 1,
              returns.top.begin());
}
} // namespace detail

// Retire a single original tempo operation after the board/IRQ owner admits
// this boundary. The reciprocal's REP is one retirement group: a deadline
// inside it remains pending until the group finishes. This code accepts only
// the internal-clock selector bodies and the subsequent P5319C pulse
// producer. It reads no executable image and supplies no peripheral events.
template<class Read, class Writes>
Status step(Cursor& current, const Read& read, Writes& writes, bool ordinaryAdmitted) noexcept {
    using canonical_clock::detail::bits;
    using canonical_clock::detail::raw;
    using canonical_clock::detail::wrap;
    using namespace detail;

    if (!current.counters.prepared || current.status > 0xffffffu ||
        (current.status & 0x326c00u) || !current.returns.valid() ||
        current.outerStatus.value_or(0) > 0xffffffu || current.tempoStatus.value_or(0) > 0xffffffu)
        return Status::invalidContext;
    if (current.pc == terminal || current.pc == pulseTerminal) return Status::complete;
    if (!ordinaryAdmitted) return Status::eventBoundary;
    auto next = current;
    auto& r = next.registers;
    constexpr I accumulatorLimit = I(1) << 55;
    if (r.a < -accumulatorLimit || r.a >= accumulatorLimit ||
        r.b < -accumulatorLimit || r.b >= accumulatorLimit ||
        !wave_cache::word(r.x0) || !wave_cache::word(r.x1) ||
        !wave_cache::word(r.y0) || !wave_cache::word(r.y1)) return Status::invalidContext;
    auto& sr = next.status;
    auto& stack = next.returns;
    unsigned retired = 1;
    unsigned cycles = 1;
    Status result = Status::applied;
    std::optional<std::pair<unsigned, Word>> store;
    const auto getY = [&](unsigned address) -> Word {
        const auto key = wave_cache::key(Space::y, address);
        const auto staged = writes.latest(key);
        const auto value = staged ? staged : read(Space::y, address);
        if (!value || !wave_cache::word(*value)) { result = Status::missingWord; return 0; }
        return *value;
    };
    const auto put = [&](Space space, unsigned address, Word value) {
        store.emplace(wave_cache::key(space, address), value);
    };
    const auto putY = [&](unsigned address, Word value) { put(Space::y, address, value); };
    const auto transfer = [&](I accumulator) {
        const auto conditions = dsp::classifyDsp56300Accumulator56(raw56(accumulator),
                                                                    dsp::Dsp56300Scaling::none);
        if (conditions->extension) sr |= 0x40u;
        return wave_cache::transfer(accumulator);
    };
    const auto apply = [&](I& accumulator, std::optional<dsp::Dsp56300Accumulator56> change) {
        if (!change) { result = Status::invalidContext; return; }
        accumulator = wrap(I(change->accumulator));
        sr = change->status;
    };
    const auto add = [&](I& a, I value) {
        apply(a, dsp::addDsp56300Accumulator56({raw56(a), sr}, raw56(value)));
    };
    const auto subtract = [&](I& a, I value) {
        apply(a, dsp::subtractDsp56300Accumulator56({raw56(a), sr}, raw56(value)));
    };
    const auto compare = [&](I value, I operand) { subtract(value, operand); };
    const auto shiftRight = [&](I& a, unsigned amount) {
        apply(a, dsp::shiftRightDsp56300Accumulator56({raw56(a), sr}, amount));
    };
    const auto shiftLeft = [&](I& a, unsigned amount) {
        apply(a, dsp::shiftLeftDsp56300Accumulator56({raw56(a), sr}, amount));
    };
    const auto multiplyAdd = [&](I& a, bool negative) {
        apply(a, dsp::multiplyDsp56300Fractional24({raw56(a), sr}, r.y0, r.x0, true, negative));
    };
    const auto longWord = [&] { next.pc = current.pc + 2; cycles = 3; };
    const auto accumulatorReturn = [&] {
        next.pc = stack.top[0];
        cycles = 3;
        pop(stack);
        next.tempoStatus.reset();
    };

    if (current.pc != entry && (!next.outerStatus || !stack.size)) return Status::invalidContext;
    const bool pulse = current.pc >= 0x5319c && current.pc <= 0x531ba;
    if (current.pc != entry && current.pc != 0x53105 && current.pc != pulseEntry &&
        (!next.tempoStatus || stack.size < 2 || stack.top[0] != (pulse ? pulseTerminal : terminal) ||
         stack.top[1] != 0x53844))
        return Status::invalidContext;
    next.pc = current.pc + 1;
    switch (current.pc) {
    case entry:
        if (stack.size > 61 || next.outerStatus || next.tempoStatus) return Status::invalidContext;
        next.outerStatus = sr;
        push(stack, 0x53844);
        next.pc = 0x53105; cycles = 4;
        break;
    case 0x53105:
        if (stack.size >= 63 || stack.top[0] != 0x53844 || next.tempoStatus) return Status::invalidContext;
        next.tempoStatus = sr;
        push(stack, terminal);
        next.pc = 0x53ed0; cycles = 4;
        break;
    case pulseEntry:
        if (stack.size >= 63 || stack.top[0] != 0x53844 || next.tempoStatus) return Status::invalidContext;
        next.tempoStatus = sr;
        push(stack, pulseTerminal);
        next.pc = 0x5319c; cycles = 4;
        break;
    case 0x5319c: r.a = aligned(getY(0x53eb7)); longWord(); break;
    case 0x5319e: r.a = lowInto(r.a, getY(0x53eb8)); longWord(); break;
    case 0x531a0: r.y0 = getY(0x53ec0); longWord(); break;
    case 0x531a2: r.x0 = getY(0x5586b); longWord(); break;
    case 0x531a4:
        apply(r.b, dsp::multiplyDsp56300Fractional24({raw56(r.b), sr}, r.y0, r.x0, false));
        break;
    case 0x531a5: shiftRight(r.b, 7); break;
    case 0x531a6: add(r.a, r.b); break;
    case 0x531a7: r.b = aligned(getY(0x48574)); longWord(); break;
    case 0x531a9: {
        constexpr auto phaseBit = std::uint64_t{1} << 46;
        sr = (sr & ~1u) | unsigned(bool(raw56(r.a) & phaseBit));
        r.a = wrap(I(raw56(r.a) & ~phaseBit));
        cycles = 2;
        break;
    }
    case 0x531aa: shiftLeft(r.a, 1); break;
    case 0x531ab: r.x0 = getY(0x16); break;
    case 0x531ac: subtract(r.b, aligned(r.x0)); break;
    case 0x531ad: compare(r.a, r.b); break;
    case 0x531ae: if (less(sr)) r.b = r.a; break;
    case 0x531af:
    case 0x531b0: if (!less(sr)) r.b = wrap(r.b + aligned(r.x0)); break;
    case 0x531b1: compare(r.a, r.b); break;
    case 0x531b2: if (!less(sr)) r.b = r.a; break;
    case 0x531b3: r.a = aligned(r.x0); break;
    case 0x531b4: if (less(sr)) r.b = wrap(r.b - aligned(r.x0)); break;
    case 0x531b5: if (less(sr)) r.a = 0; break;
    case 0x531b6: putY(0x48574, transfer(r.b)); longWord(); break;
    case 0x531b8: put(Space::x, 0xb54, transfer(r.a)); longWord(); break;
    case 0x531ba: accumulatorReturn(); break;
    case 0x53ed0: r.a = aligned(getY(0x53eb7)); longWord(); break;
    case 0x53ed2: r.a = lowInto(r.a, getY(0x53eb8)); longWord(); break;
    case 0x53ed4: r.b = aligned(getY(0x53eb5)); longWord(); break;
    case 0x53ed6: r.b = lowInto(r.b, getY(0x53eb6)); longWord(); break;
    case 0x53ed8: subtract(r.b, r.a); r.y1 = getY(0x53ebf); longWord(); break;
    case 0x53eda: shiftLeft(r.b, 21); break;
    case 0x53edb: compare(r.b, aligned(r.y1)); break;
    case 0x53edc: if (!less(sr) && !(sr & 4u)) r.b = aligned(r.y1); break;
    case 0x53edd: add(r.b, aligned(r.y1)); break;
    case 0x53ede: if (less(sr)) r.b = 0; break;
    case 0x53edf: break;
    case 0x53ee0: putY(0x53ec0, transfer(r.b)); longWord(); break;
    case 0x53ee2: shiftRight(r.b, 24); break;
    case 0x53ee3: add(r.a, r.b); break;
    case 0x53ee4: if (sr & 0x20u) r.a = 0; break;
    case 0x53ee5: break;
    case 0x53ee6: putY(0x53eb7, transfer(r.a)); longWord(); break;
    case 0x53ee8: putY(0x53eb8, raw(r.a)); longWord(); break;
    case 0x53eea: r.a = aligned(getY(0x53eb5)); longWord(); break;
    case 0x53eec: r.a = lowInto(r.a, getY(0x53eb6)); r.b = aligned(r.y1); longWord(); break;
    case 0x53eee: shiftRight(r.b, 24); break;
    case 0x53eef: add(r.a, r.b); break;
    case 0x53ef0: if (sr & 0x20u) r.a = 0; break;
    case 0x53ef1: r.x0 = 0x10000; break;
    case 0x53ef2: putY(0x53eb5, transfer(r.a)); longWord(); break;
    case 0x53ef4: putY(0x53eb6, raw(r.a)); longWord(); break;
    case 0x53ef6: r.a = aligned(getY(0x53ebb)); longWord(); break;
    case 0x53ef8: add(r.a, unit); break;
    case 0x53ef9: compare(r.a, aligned(r.x0)); r.r[5] = bits(getY(0x53ecc)); longWord(); break;
    case 0x53efb: if (!less(sr) && !(sr & 4u)) r.a = aligned(r.x0); break;
    case 0x53efc: break;
    case 0x53efd: putY(0x53ebb, transfer(r.a)); longWord(); break;
    case 0x53eff:
        if (r.r[5] != 0x101 && r.r[5] != 0x53f00 && r.r[5] != 0x53f1a) return Status::unsupportedSelector;
        next.pc = r.r[5]; cycles = 3;
        break;
    case 0x53f00: r.x0 = 0x53f1a; longWord(); break;
    case 0x53f02: putY(0x53ecc, r.x0); longWord(); break;
    case 0x53f04: r.a = aligned(getY(0x53ec1)); longWord(); break;
    case 0x53f06: r.x1 = getY(0x53ebf); longWord(); break;
    case 0x53f08: subtract(r.a, aligned(r.x1)); r.x0 = 0x20000; break;
    case 0x53f09:
        // This difference is between two sign-extended 24-bit values.
        compare(r.a < 0 ? -r.a : r.a, aligned(r.x0));
        break;
    case 0x53f0a:
        if (less(sr)) next.pc = 0x53f1a;
        cycles = 4;
        break;
    case 0x53f0b: r.a = 0; sr = (sr & ~0x2au) | 0x14u; r.x0 = getY(0x53ebf); longWord(); break;
    case 0x53f0d: putY(0x53ec1, r.x0); longWord(); break;
    case 0x53f0f: putY(0x53ec2, transfer(r.a)); longWord(); break;
    case 0x53f11: putY(0x53ec3, r.x0); longWord(); break;
    case 0x53f13: r.x0 = getY(0x53ebd); longWord(); break;
    case 0x53f15: putY(0x53ec4, r.x0); longWord(); break;
    case 0x53f17: putY(0x46d93, r.x0); longWord(); break;
    case 0x53f1a: r.y0 = 0x8000; longWord(); break;
    case 0x53f1c: r.x0 = getY(0x53ec3); longWord(); break;
    case 0x53f1e: r.b = aligned(r.x0); break;
    case 0x53f1f: multiplyAdd(r.b, true); r.x0 = getY(0x53ebf); longWord(); break;
    case 0x53f21: multiplyAdd(r.b, false); r.x0 = getY(0x53ec1); longWord(); break;
    case 0x53f23: r.a = aligned(r.x0); break;
    case 0x53f24: r.a = lowInto(r.a, getY(0x53ec2)); longWord(); break;
    case 0x53f26: multiplyAdd(r.a, true); r.x0 = transfer(r.b); break;
    case 0x53f27: multiplyAdd(r.a, false); putY(0x53ec3, transfer(r.b)); longWord(); break;
    case 0x53f29: break;
    case 0x53f2a: putY(0x53ec1, transfer(r.a)); longWord(); break;
    case 0x53f2c: putY(0x53ec2, raw(r.a)); longWord(); break;
    case 0x53f2e: r.y0 = transfer(r.a); break;
    case 0x53f2f: r.a = aligned(getY(0x16)); break;
    case 0x53f30: shiftLeft(r.a, 15); break;
    case 0x53f31: sr &= ~1u; cycles = 3; break;
    case 0x53f32: {
        const auto divided = dsp::nonRestoringDivide56x24({raw56(r.a), bool(sr & 1u),
                                                          bool(sr & 2u), bool(sr & 0x40u)}, r.y0, 24);
        if (!divided) return Status::invalidContext;
        r.a = wrap(I(divided->accumulator));
        sr = (sr & ~0x43u) | (divided->carry ? 1u : 0u) | (divided->overflow ? 2u : 0u) |
             (divided->stickyOverflow ? 0x40u : 0u);
        next.pc = 0x53f34; retired = 25; cycles = 29;
        break;
    }
    case 0x53f34: break;
    case 0x53f35: putY(0x53ec4, raw(r.a)); longWord(); break;
    case 0x101:
    case 0x53f19:
    case 0x53f37: accumulatorReturn(); break;
    default: return Status::invalidContext;
    }

    if (result != Status::applied) return result;
    constexpr auto limit = std::numeric_limits<std::uint64_t>::max();
    if (next.counters.instructions > limit - retired || next.counters.cycles > limit - cycles)
        return Status::clockOverflow;
    if (store && !writes.stage(store->first, store->second))
        return Status::capacity;
    next.counters.instructions += retired;
    next.counters.cycles += cycles;
    next.counters.actualReset = false;
    current = next;
    return current.pc == terminal || current.pc == pulseTerminal ? Status::complete : Status::applied;
}
} // namespace virion::ti2::canonical_tempo_frame
