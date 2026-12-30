#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace virion::ti2::voice_work {
using Word=std::int32_t;
inline Word word24(std::int64_t v) noexcept {
    const auto bits=std::uint32_t(v)&0xffffffu;
    return Word(bits&0x800000u?std::int64_t(bits)-0x1000000:bits);
}
// Physical DSP storage: R0=$50+i*$32, i=0..54. This identity is never a
// native Engine voice/lane index, and never a second DSP assignment.
constexpr std::size_t physicalCount=55;
constexpr Word freeState=-0x40000;
struct PhysicalVoice {
    Word part=0;              // X:voice+2C
    Word state=freeState;     // Y:voice+2C
    Word serial=0;            // X:voice+2D
    Word note=0,velocity=0;   // X:voice+2E,+2F
    Word offVelocity=0;       // Y:voice+2F
    Word pair=0,spread=0;     // X/Y:voice+30, original address/word
};
struct PhysicalPool {
    std::array<PhysicalVoice,physicalCount> voices{};
    Word serial=0;           // X49235, low-word increment (not saturated)
    // P5340B..418. No steal policy is inferred when all55 are occupied.
    std::optional<std::size_t> firstFree() const noexcept {
        for(std::size_t i=0;i<voices.size();++i)if(voices[i].state==freeState)return i;
        return std::nullopt;
    }
    // P5342B..450 metadata for the fresh singleton branch P533D5.
    // Velocity is the exact P1B9 result (byte velocity*66052), not float.
    // The caller still runs P5305F/55FE5/564CB kernels; no source state,
    // graph, descriptor or phase is fabricated by this metadata operation.
    std::optional<std::size_t> admitSingleton(Word part,Word note,Word velocity) noexcept {
        const auto index=firstFree();if(!index)return std::nullopt;
        auto& voice=voices[*index];
        if(voice.pair)for(auto& peer:voices)if(address(&peer-&voices[0])==voice.pair){peer.pair=0;peer.spread=0;break;}
        voice.part=part;voice.note=note;voice.velocity=voice.offVelocity=velocity;
        serial=word24(std::int64_t(serial)+1);voice.serial=serial;
        voice.state=0x10000;voice.pair=0;voice.spread=0;
        return index;
    }
    static constexpr Word address(std::size_t index) noexcept {return Word(0x50+index*0x32);}
    // P53570..599 AFTER the optional part callback at P5356B. count is the
    // original X49236 high-water scan count, not native polyphony.
    // partPedal is X(part+117). releaseVelocity is X4923B, cleared afterward
    // by the original event producer; zero deliberately preserves Yvoice2F.
    bool noteOff(Word part,Word note,Word partPedal,Word releaseVelocity,
                 std::size_t count) noexcept {
        if(count>physicalCount)return false;
        const Word threshold=partPedal==0?-0x10000:0;
        for(std::size_t i=0;i<count;++i) {
            auto& voice=voices[i];
            if(voice.part!=part||voice.note!=note||voice.state<=threshold||voice.state==0x50000)continue;
            if(voice.state==0x30000)voice.state=0x20000;
            else {voice.state=threshold;if(releaseVelocity)voice.offVelocity=releaseVelocity;}
        }
        return true;
    }
    // P535AA..5C1 non-arp pedal-up scan, entered only when Xpart117=0.
    bool pedalUp(Word part,std::size_t count) noexcept {
        if(count>physicalCount)return false;
        for(std::size_t i=0;i<count;++i)if(voices[i].part==part&&voices[i].state==0)voices[i].state=-0x10000;
        return true;
    }
};
// P5441B/54426/5442F copy/zero $15 HEX words, X1F77..1F8B inclusive.
// Preserve links and opaque resource words as well as known controls. The
// bank is copied by value for caller-owned storage and exact context swaps.
struct Saved {
    std::array<Word,0x15> x{};
    Word& at(unsigned address) noexcept {return x[address-0x1f77];}
    Word at(unsigned address) const noexcept {return x[address-0x1f77];}
    Word fade() const noexcept {return at(0x1f86);}
    bool releasesEnvelopes() const noexcept {return at(0x1f84)!=0;}
};
inline Saved activate(Word owner,Word note,Word velocity,Word unity,Word randomWord) noexcept {
    Saved bank;bank.at(0x1f77)=owner;bank.at(0x1f80)=note;bank.at(0x1f81)=velocity;
    bank.at(0x1f7e)=0x40000;bank.at(0x1f83)=1;bank.at(0x1f87)=-1;
    bank.at(0x1f86)=unity;bank.at(0x1f85)=randomWord;
    return bank;
}
inline Saved prepareSilent(Word owner) noexcept {
    Saved bank;bank.at(0x1f77)=owner;bank.at(0x1f80)=0x540000;bank.at(0x1f81)=0x7f0000;
    bank.at(0x1f7e)=0x40000;bank.at(0x1f7f)=0x50000;bank.at(0x1f83)=1;bank.at(0x1f87)=-1;
    return bank;
}
// P56517..51F, entered with the actual physical voice's expanded X33
// work binding. The external backing allocation aliases X/Y; Saved holds
// the copied X bank. The part counter is the original descriptor X(part+4).
inline bool releaseWork(Saved& bank,Word& partVoiceCount) noexcept {
    if(bank.at(0x1f7e)<=0x20000)return false;
    partVoiceCount=word24(std::int64_t(partVoiceCount)-1);
    bank.at(0x1f7e)=0x20000;return true;
}
// P564B8..4CA original admitted retrigger work update, BEFORE P564CB's
// note initialization. A released work regains its part voice count and clears
// its envelope-release marker; a held work preserves that marker. The init
// trigger X49238 (negative/preserve/reset) remains the event selector's word.
inline void retriggerWork(Saved& bank,Word& partVoiceCount) noexcept {
    bank.at(0x1f87)=-1;
    if(bank.at(0x1f7e)<=0x20000) {
        partVoiceCount=word24(std::int64_t(partVoiceCount)+1);bank.at(0x1f84)=0;
    }
    if(bank.at(0x1f7f)<0x40000)bank.at(0x1f7f)=0x40000;
    bank.at(0x1f7e)=0x40000;
}
// P53632..644 must be called in the original pending-note-off scan phase.
// The caller passes the saved bank reached through this physical voice's
// original expanded X33 binding, not an Engine index-derived work address.
inline bool servicePendingRelease(PhysicalVoice& physical,Saved& work,
                                  Word& partVoiceCount) noexcept {
    if(physical.state!=-0x10000)return false;
    physical.state=-0x20000;
    releaseWork(work,partVoiceCount);return true;
}
enum class Dispatch { graph,fadeGraph,rebuildGraph };
struct Visit {
    Dispatch dispatch=Dispatch::graph;
    unsigned graphAdaptiveShift=0; // temporary P181 profile for graph visit
    unsigned restoreAdaptiveShift=0;
};
// PF51/P543D0..43FF. X1F7E and X1F7F are original Q16 state words.
// Fade occurs when current==$010000 AND current!=previous.
// It executes once per scheduler graph visit, never once per native sample.
inline std::optional<Visit> beginVisit(Saved& bank,unsigned adaptiveY2B) noexcept {
    if(adaptiveY2B>23)return std::nullopt;
    const Word current=bank.at(0x1f7e),previous=bank.at(0x1f7f);
    Visit result{Dispatch::graph,adaptiveY2B,adaptiveY2B};
    if(current==previous)return result;
    if(current==0x10000) {
        const auto shift=adaptiveY2B<6?adaptiveY2B:6;
        const auto next=std::int64_t(bank.fade())-(std::int64_t{0x20000}<<shift);
        bank.at(0x1f86)=Word(next<0?0:next);
        result.dispatch=Dispatch::fadeGraph;result.graphAdaptiveShift=shift;
    } else if(previous>0x40000) {
        // P54400 sets previous=4 then constructs a new graph from the
        // executing program's original template; the caller owns that bank.
        bank.at(0x1f7f)=0x40000;result.dispatch=Dispatch::rebuildGraph;
    } else {
        bank.at(0x1f7f)=current;
        if(current==0x20000)bank.at(0x1f84)=word24(std::int64_t(bank.at(0x1f84))+1);
    }
    return result;
}
// PEF1..F00, pre-graph ring position. Original work ring modulus is $600;
// original Y22 is the executing adaptive vector length, not host block size.
inline std::optional<Word> advanceRing(Saved& bank,Word originalY22) noexcept {
    const auto old=bank.at(0x1f89);
    if(old<0||old>=0x600||originalY22<0||originalY22>0x600)return std::nullopt;
    auto next=old+originalY22;if(next>=0x600)next-=0x600;
    bank.at(0x1f89)=next;return old; // X54139 receives old
}
// Native storage capacity is deliberately caller selected. Entries retire
// ONLY on an observed original P5457D action. No sample countdown, amplitude
// threshold, noteOff or fade==0 invents an original retirement decision.
template<std::size_t Capacity> struct Storage {
    struct Entry {bool occupied=false;std::uint32_t generation=0;Saved saved{};};
    std::array<Entry,Capacity> entries{};
    std::optional<std::size_t> store(const Saved& saved) noexcept {
        for(std::size_t i=0;i<Capacity;++i)if(!entries[i].occupied) {
            auto& entry=entries[i];entry.occupied=true;++entry.generation;entry.saved=saved;return i;
        }
        return std::nullopt;
    }
    bool retireObserved(std::size_t i,std::uint32_t generation) noexcept {
        if(i>=Capacity||!entries[i].occupied||entries[i].generation!=generation)return false;
        entries[i].occupied=false;return true;
    }
};
// Caller-owned association of actual physical identities to native storage.
// Binding is explicit at admitted P55FE5/Xexpanded+33 installation. A stale
// or absent binding blocks service instead of redirecting another voice.
// Counters point to stable original program descriptors (agent021's owner).
template<std::size_t Capacity> struct EventBindings {
    struct Binding {std::size_t entry=Capacity;std::uint32_t generation=0;Word* partVoiceCount=nullptr;};
    struct ServiceResult {std::size_t released=0;bool blocked=false;};
    Storage<Capacity> storage{};
    std::array<Binding,physicalCount> physical{};
    bool bind(std::size_t voice,std::size_t entry,Word& originalPartVoiceCount) noexcept {
        if(voice>=physicalCount||entry>=Capacity||!storage.entries[entry].occupied)return false;
        physical[voice]={entry,storage.entries[entry].generation,&originalPartVoiceCount};return true;
    }
    ServiceResult servicePending(PhysicalPool& pool,std::size_t originalScanCount) noexcept {
        ServiceResult result;if(originalScanCount>physicalCount){result.blocked=true;return result;}
        for(std::size_t i=0;i<originalScanCount;++i) {
            if(pool.voices[i].state!=-0x10000)continue;
            const auto& binding=physical[i];
            if(binding.entry>=Capacity||!binding.partVoiceCount){result.blocked=true;return result;}
            auto& entry=storage.entries[binding.entry];
            if(!entry.occupied||entry.generation!=binding.generation){result.blocked=true;return result;}
            servicePendingRelease(pool.voices[i],entry.saved,*binding.partVoiceCount);++result.released;
        }
        return result;
    }
};
} // namespace virion::ti2::voice_work
