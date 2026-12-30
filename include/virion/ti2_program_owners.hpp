#pragma once
#include "ti2_character_lifecycle.hpp"
#include "ti2_insert_bus.hpp"
#include <algorithm>
#include <array>
#include <cstdint>

namespace virion::ti2::owners {
using Word=std::int32_t;
template<std::size_t Frames> using WordVector=std::array<character::WordStereo,Frames>;
using Vector=WordVector<64>;
inline Word limit(std::int64_t v) noexcept {
    return Word(std::clamp<std::int64_t>(v,-8388608,8388607));
}
// Original descriptor fields relative to X1F38. Counts are raw integer words;
// only state uses the encoded #short immediate (one state = 0x10000).
struct State {
    Word identity=0;       // +02
    Word state=0x80000;    // +03: queued construction
    Word voices=0;        // +04
    Word scheduled=0;     // +06
    Word reload=0;        // +10 / X1F48
    Word deadline=0;      // +11 / X1F49
    Word activity=0;      // +12 / X1F4A
    Word releaseGain=0;   // +13 / X1F4B
    Word commonEnabled=0; // +35 / X1F6D
};
enum class Service { skip, audio, retire, releaseStarted, idleStarted,
                     reconstructSuccessor };
// One PDE0 list visit, ending before original graph calls or deallocation.
// globalHold is X1FAB; unity is the caller's original Y17 word.
inline Service service(State& s,Word globalHold,Word unity) noexcept {
    if(s.state>=0x70000)return Service::skip;
    if(s.state==0x60000) {
        s.deadline=std::max<Word>(0,s.deadline-64);
        return s.deadline>0?Service::skip:Service::reconstructSuccessor;
    }
    if(s.state==0x10000)return Service::retire;
    if(s.state==0x30000 && s.voices<=0) {
        s.state=0x20000;s.releaseGain=unity;s.deadline=0x89d;
        return Service::releaseStarted;
    }
    if(s.deadline!=0)return Service::audio;
    if(s.state<=0x40000)return Service::retire;
    if(std::int64_t(s.voices)+s.scheduled>0 || globalHold!=0)return Service::audio;
    s.state=0x60000;s.deadline=0x204cc;
    return Service::idleStarted;
}
struct Visit { Service action;bool runAudio; };
// PDEF additionally suppresses graph execution for current descriptor X54132
// equal to X545FB. It does not undo preceding state/releasing-count changes.
inline Visit visit(State& s,Word globalHold,Word unity,
                   bool selectedAsConstructionOwner) noexcept {
    const auto action=service(s,globalHold,unity);
    return {action,!selectedAsConstructionOwner &&
        (action==Service::audio || action==Service::releaseStarted)};
}
// P5419E. A newly completed state7 owner retires matching older cohorts via
// P541C4; state6 resumes without that scan. Caller performs scan before this.
inline bool admit(State& s) noexcept {
    s.deadline=s.reload;
    if(s.state<0x60000 || s.state>=0x80000)return false;
    s.state=0x50000;s.reload=s.deadline=0x33ae;return true;
}
inline void markOlder(State& s,Word identity) noexcept {
    if(s.identity==identity && s.state>=0x40000)s.state=0x30000;
}
// P5CB83, after Character in the Single main graph. This observes only the
// first stereo word, not an RMS/peak over the vector. Y28 is an explicit raw
// countdown decrement; Y44 is the original rate-dependent release resource.
// P5CBA9..C5 is the state2 forced-release branch, including its per-sample
// convergent transfers. No nominal milliseconds or fitted tail is used.
template<std::size_t Frames>
inline bool tail(State& s,WordVector<Frames>& v,Word decrement,Word releaseOwners,
                 Word releaseRate) noexcept {
    static_assert(Frames>0 && Frames<=512,"Supply the actual nonzero Y22 span");
    using character::sampleWord;
    for(const auto& x:v)if(!sampleWord(x[0])||!sampleWord(x[1]))return false;
    for(auto x:{s.identity,s.state,s.voices,s.scheduled,s.reload,s.deadline,
                s.activity,s.releaseGain,s.commonEnabled,decrement,releaseOwners,releaseRate})
        if(!sampleWord(x))return false;
    if(decrement<0)return false;
    if(std::int64_t(s.voices)+s.scheduled>0 || s.commonEnabled!=0)return true;
    const auto magnitude=[](Word x){return x<0?-std::int64_t(x):std::int64_t(x);};
    const auto level=magnitude(v[0][0])+magnitude(v[0][1]);
    const auto change=level-s.activity;s.activity=limit(level);
    s.deadline=change>64 || change< -64?s.reload:Word(std::max<std::int64_t>(0,std::int64_t(s.deadline)-decrement));
    if(s.state!=0x20000)return true;
    const auto square=limit(std::int64_t(releaseOwners)*releaseOwners);
    const auto low=std::uint32_t(std::int64_t(square)*0x37f*2)&0xffffffu;
    const Word signedLow=low&0x800000u?Word(std::int64_t(low)-0x1000000):Word(low);
    namespace rt=dsp_lab::runtime;
    const auto step=rt::roundShiftEvenClampI64x2<23,24,rt::IntegerTransferBackend::portable>({std::int64_t(signedLow)*releaseRate,0})[0];
    std::int64_t coefficient=s.releaseGain;
    for(auto& x:v) {
        const auto word=limit(coefficient);
        x=rt::roundShiftEvenClampI64x2<23,24,rt::IntegerTransferBackend::portable>({std::int64_t(x[0])*word,std::int64_t(x[1])*word});
        coefficient=std::int64_t(word)-step;
    }
    s.releaseGain=limit(coefficient);
    if(coefficient<=0)s.deadline=0;
    return true;
}

// Native storage budget, NOT a recovered firmware pool size. Firmware P5432C
// allocates 0x3f descriptor words (+2 allocator words) through P53B71. Its
// P53B0F exhaustion path is DEBUGGE, not a proven voice-steal fallback.
// Stable caller-owned slots keep voice bindings and full old graph histories.
// The list is newest first, as P542FF; reclaimed slot choice is native policy.
template<std::size_t Capacity> class Pool final {
public:
    struct Owner {
        State words{};
        character::FixedRuntime character{};
        std::array<insert_bus::Ring,2> bus{};
        Owner* next=nullptr;
        bool allocated=false;
        bool releaseCounted=false;
        bool retirementReady=false;
    };
    struct Voice { Owner* owner=nullptr; };
    // Call on actual received program/selector events, including equal writes.
    // Demotion precedes allocation in P541FE; on exhaustion retain that proven
    // demotion and return failure without fabricating a replacement graph.
    Owner* receive(Word identity) noexcept {
        if(!character::sampleWord(identity))return nullptr;
        if(current_)current_->words.state=character::oldOwnerStateAfterUpdate(current_->words.state);
        for(auto& slot:slots_)if(!slot.allocated) {
            slot=Owner{};slot.allocated=true;slot.words.identity=identity;
            slot.next=head_;head_=&slot;current_=&slot;failedReceive_=false;return &slot;
        }
        failedReceive_=true;return nullptr;
    }
    // Construct the supplied runtime with validated resources before publish.
    // X1F6D or queued-voice X1F47 controls immediate admission at P54259.
    bool constructed(Owner& owner,const character::FixedRuntime& runtime,
                     Word commonEnabled,bool queuedVoice) noexcept {
        if(!contains(&owner)||owner.words.state!=0x80000 || !character::sampleWord(commonEnabled)||
           runtime.status()!=character::FixedRuntime::Status::ready || runtime.graph().active())return false;
        owner.character=runtime;owner.words.commonEnabled=commonEnabled;
        owner.words.state=0x70000;
        if(commonEnabled || queuedVoice)activate(owner);
        return true;
    }
    bool latch(Voice& voice) noexcept {
        if(voice.owner || failedReceive_ || !current_ || current_->words.state>=0x80000)return false;
        if(current_->words.voices==0x7fffff)return false;
        activate(*current_);
        voice.owner=current_;++current_->words.voices;return true;
    }
    // Call when the associated original voice cohort finishes, not MIDI off.
    bool release(Voice& voice) noexcept {
        if(!contains(voice.owner)||voice.owner->words.voices<=0)return false;
        --voice.owner->words.voices;voice.owner=nullptr;return true;
    }
    // Only after service returns retire. Existing voices cannot be orphaned.
    bool retire(Owner& owner) noexcept {
        if(!contains(&owner)||!owner.retirementReady||owner.words.voices>0||owner.words.scheduled>0)return false;
        Owner** p=&head_;while(*p!=&owner)p=&(*p)->next;
        *p=owner.next;if(current_==&owner)current_=nullptr;
        if(owner.releaseCounted)--releasing_;
        owner=Owner{};return true;
    }
    Service serviceOwner(Owner& owner,Word globalHold,Word unity) noexcept {
        if(!contains(&owner))return Service::skip;
        const auto result=service(owner.words,globalHold,unity);
        if(result==Service::releaseStarted){++releasing_;owner.releaseCounted=true;}
        owner.retirementReady=result==Service::retire;
        return result;
    }
    Visit visitOwner(Owner& owner,Word globalHold,Word unity,
                     bool selectedAsConstructionOwner) noexcept {
        const auto result=serviceOwner(owner,globalHold,unity);
        return {result,!selectedAsConstructionOwner &&
            (result==Service::audio || result==Service::releaseStarted)};
    }
    Word releaseOwners()const noexcept{return releasing_;}
    // Main-graph seam: input has already passed this owner's insert highpass,
    // common gain and preceding main-graph nodes. The optional branch between
    // Character and P5CB83 must be disabled; otherwise run that branch between
    // separate Character/tail calls. Output still needs later main nodes.
    // Never feed the calibrated global native floating sum.
    // Transactional complete-vector composition at Character -> P5CB83.
    bool characterVector(Owner& owner,Vector& vector,Word decrement,
                         Word releaseOwners,Word releaseRate) noexcept {
        if(!contains(&owner)||owner.character.graph().active()||
           owner.character.status()!=character::FixedRuntime::Status::ready)return false;
        auto runtime=owner.character;auto words=owner.words;auto output=vector;
        for(auto& x:output) {
            const auto next=runtime.process(x);if(!next)return false;x=*next;
        }
        if(!tail(words,output,decrement,releaseOwners,releaseRate))return false;
        owner.character=runtime;owner.words=words;vector=output;return true;
    }
    Owner* head() noexcept{return head_;}
    Owner* current() noexcept{return current_;}
private:
    bool contains(const Owner* p)const noexcept {
        for(const auto& slot:slots_)if(&slot==p)return slot.allocated;
        return false;
    }
    void activate(Owner& owner) noexcept {
        if(owner.words.state==0x70000)
            for(auto* old=head_;old;old=old->next)if(old!=&owner)markOlder(old->words,owner.words.identity);
        admit(owner.words);
    }
    std::array<Owner,Capacity> slots_{};
    Owner* head_=nullptr;Owner* current_=nullptr;
    Word releasing_=0;
    bool failedReceive_=false;
};
} // namespace virion::ti2::owners
