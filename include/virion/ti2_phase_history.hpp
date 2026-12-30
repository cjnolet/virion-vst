#pragma once
#include <dsp_lab/words.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2::phase_history {
using Word=std::int32_t;
inline bool word(Word v) noexcept {return v>=-8388608&&v<=8388607;}
struct PhaseWords {
    Word xPhysical1A=0,yPhysical20=0,xExpanded5=0;
    bool valid()const noexcept{return word(xPhysical1A)&&word(yPhysical20)&&word(xExpanded5);}
};
// P4FE7E reads the actual shared noise state. No seed, independent clock or
// substitute OscillatorRandom sequence is implied. Other original noise
// kernels also update X4C000/1; the backend must preserve that shared ownership.
struct RandomState {
    Word current4C000,increment4C001,output46AC3;
    RandomState()=delete;
    constexpr RandomState(Word current,Word increment,Word output)noexcept
        :current4C000(current),increment4C001(increment),output46AC3(output) {}
    bool valid()const noexcept{return word(current4C000)&&word(increment4C001)&&word(output46AC3);}
    std::optional<Word> advance()noexcept {
        if(!valid())return std::nullopt;
        const auto bits=std::uint64_t(std::int64_t(current4C000)+increment4C001)&0xffffffu;
        // Original MOVE A1 bypasses accumulator transfer saturation.
        current4C000=output46AC3=Word(dsp_lab::sign_extend(bits,24));
        return current4C000;
    }
};
struct Record {
    Word timestamp=0,part=0;
    PhaseWords phase{};
    bool valid()const noexcept{return word(timestamp)&&word(part)&&phase.valid();}
};
struct Result {
    bool applied=false;
    // Null on random admission or on release to the caller's original R4
    // destination; these cases are distinguished by the called operation.
    std::optional<unsigned> record;
};
// Original16x5 words X49A62..49AB1 plus serial X49A61. Restore all these
// words together. Native note numbers, host samples and native voice age are
// not substitutes for this timestamp/part ownership.
struct Cache {
    std::array<Record,16> records{};
    Word serial=0;
    // P5308D clears exactly80 cache words and serial, not the random owner.
    void reset()noexcept {records={};serial=0;}
    bool valid()const noexcept {
        if(!word(serial))return false;
        for(const auto& r:records)if(!r.valid())return false;
        return true;
    }
    // P53045. Equal minima retain the first selected record. If no timestamp
    // is strictly less than0x7F0000 the original keeps incoming R4 and writes
    // there instead. Supply that actual five-word destination explicitly;
    // without it this operation rejects before changing any native state.
    Result release(Word part,PhaseWords phase,Record* originalR4=nullptr)noexcept {
        if(!valid()||!word(part)||!phase.valid())return {};
        Word minimum=0x7f0000;std::optional<unsigned> selected;
        for(unsigned i=0;i<records.size();++i)if(records[i].timestamp<minimum) {
            minimum=records[i].timestamp;selected=i;
        }
        if(!selected&&!originalR4)return {};
        serial=Word(std::clamp<std::int64_t>(std::int64_t(serial)-1,-8388608,8388607));
        auto& destination=selected?records[*selected]:*originalR4;
        destination={serial,part,phase};return {true,selected};
    }
    // P5305F. Only strictly positive matching timestamps qualify; equal
    // maxima retain the earlier record. The selected timestamp is cleared,
    // while its stored part/phase remain. Misses use three actual P4FE7E
    // calls. Serial increments even on hits and transfers with saturation.
    // Invalid state rejects atomically, including random/phase output.
    Result admit(Word part,PhaseWords& phase,RandomState& random)noexcept {
        if(!valid()||!word(part))return {};
        Word maximum=0;std::optional<unsigned> selected;
        for(unsigned i=0;i<records.size();++i)if(records[i].part==part&&records[i].timestamp>maximum) {
            maximum=records[i].timestamp;selected=i;
        }
        if(!selected&&!random.valid())return {};
        serial=Word(std::clamp<std::int64_t>(std::int64_t(serial)+2,-8388608,8388607));
        if(selected) {auto& record=records[*selected];record.timestamp=0;phase=record.phase;}
        else phase={*random.advance(),*random.advance(),*random.advance()};
        return {true,selected};
    }
};
} // namespace virion::ti2::phase_history
