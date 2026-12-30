#include <virion/ti2_phaser_control_words.hpp>
#include "allocation_probe.hpp"
#include <algorithm>
#include <cassert>
#include <iostream>
#include <limits>
#include <utility>

namespace ti = virion::ti2_phaser_control_words;
constexpr std::int64_t unit = 16777216;
// Independent synthetic-fixture oracle, ordinary signed division/remainder.
static std::int64_t floorDiv(std::int64_t a, std::int64_t b) {
    return a / b - (a % b < 0);
}
static std::int64_t sat(std::int64_t a) {
    return std::max<std::int64_t>(-8388608, std::min<std::int64_t>(8388607, a));
}
static ti::Tick oracle(std::int32_t& phase, int increment, int f, int d,
                       const ti::WaveformTable& table) {
    auto p = (std::int64_t(phase) + increment / 2 + unit) % unit;
    if (p >= unit / 2) p -= unit;
    phase = static_cast<std::int32_t>(p);
    std::int64_t wave = 0;
    if (p) {
        const auto u = p * (unit / 2) + 4194304 * unit;
        const auto v = floorDiv(p < 0 ? u : 8388608 * unit - u, unit);
        const auto gain = p < 0 ? floorDiv(std::int64_t(table[7]) * unit
            + 2 * (std::int64_t(table[8]) - table[7]) * 8388592, unit) : table[8];
        wave = (sat(floorDiv(2 * gain * v * 65536, unit)) - 4194304) * unit;
    }
    const auto left = std::int64_t(f) * unit + 2 * sat(floorDiv(wave, unit) + 4194304) * d;
    return {wave, {left, (sat(floorDiv(left, unit)) + 131072) * unit}};
}
static void equal(const ti::Tick& a, const ti::Tick& b) {
    assert(a.lfo56 == b.lfo56);
    assert(a.effective.left56 == b.effective.left56);
    assert(a.effective.right56 == b.effective.right56);
}
int main() {
    static_assert(noexcept(ti::advanceFree48k(std::declval<std::int32_t&>(),78,0,0,
                                             std::declval<const ti::WaveformTable&>())));
    const std::array<ti::WaveformTable, 4> tables{{
        {{1,3,5,7,11,13,17,100,201,303}},
        {{-8,-7,-6,-5,-4,-3,-2,-1,-19,-57}},
        {{0,0,0,0,0,0,0,8388607,-8388608,0}},
        {{0,0,0,0,0,0,0,-8388608,8388607,0}}
    }};
    std::size_t cases = 0;
    allocation_probe::allocations = 0;
    allocation_probe::trackAllocations = true;
    for (const auto& table : tables) {
        const auto original = table;
        for (int increment : {78,79,6621,2240000}) {
            const int delta = increment / 2;
            for (int phase : {-8388608,-8388607,-4194305,-4194304,-4194303,-2,-1,0,1,2,
                             4194303,4194304,4194305,8388606,8388607,
                             -delta-1,-delta,-delta+1,8388607-delta,8388608-delta,8388609-delta}) {
                for (int f : {-8388608,0,5898240,8388607})
                    for (int d : {-8388608,0,1556479,8388607}) {
                        auto p = phase, q = phase;
                        equal(ti::advanceFree48k(p,increment,f,d,table),oracle(q,increment,f,d,table));
                        assert(p == q); ++cases;
                    }
            }
        }
        // Explicit caller reset reproduces a stream; interleaving another
        // instance and another table cannot affect the first state.
        std::int32_t a=12345,b=-54321,c=a;
        for(int n=0;n<10000;++n) {
            const auto x=ti::advanceFree48k(a,6621,5898240,1556479,table);
            (void)ti::advanceFree48k(b,2240000,123,456,tables[0]);
            equal(x,ti::advanceFree48k(c,6621,5898240,1556479,table));
            assert(a==c);
        }
        a=12345; c=12345;
        equal(ti::advanceFree48k(a,78,0,0,table),ti::advanceFree48k(c,78,0,0,table));
        assert(table==original);
    }
    // Center is a distinct branch even for a non-ideal synthetic table.
    std::int32_t center=-39;
    const auto z=ti::advanceFree48k(center,78,123,456,tables[0]);
    assert(center==0 && z.lfo56==0);
    // Right channel transfers/clamps before offset; it retains no left tail.
    const auto x=ti::effectiveCoordinates(-1,8388607,8388607);
    assert(x.left56 % unit != 0);
    assert(x.right56 == (8388607LL+131072)*unit);
    allocation_probe::trackAllocations=false;
    assert(allocation_probe::allocations==0);
    std::cout << cases << " synthetic boundaries; 4x10000 independent ticks; zero allocations\n";
}
