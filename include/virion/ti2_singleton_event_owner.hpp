#pragma once
#include "ti2_voice_admission.hpp"
#include "ti2_voice_vector_context.hpp"

namespace virion::ti2::singleton_event {
using voice_work::Word;
// Specialized composition of the recovered original fresh-singleton branch.
// Not a general MIDI scheduler: transport supplies ORIGINAL X55868 timestamps
// and calls globalService at the established original global64 service phase.
// Capacity is a native storage budget, never a claimed original polyphony.
enum class Status { applied,ignored,invalid,physicalFull,storageFull,
    unsupportedProgram,unsupportedPending,missingOriginalKernel,
    unsupportedRetirement,unsupportedGraph };
struct Startup {
    Word part=0;unsigned midiChannel=0;
    voice_admission::PhysicalScan scan{};
    voice_admission::Budget budget{};
    Word originalY17=0;
    Word originalX548D5=0; // private original graph-cost coefficient
    // Private P5CCEB..5CCFA resource plus ORIGINAL X5CCEA cursor (0..16).
    // P5CCDB wraps BEFORE the next read when the pointer exceeds $5CCFA.
    std::array<Word,16> activationWords{};
    unsigned activationCursor=0;
    unsigned graphExponent=0,voiceExponentLimit=0;
    Word pedal=0;
    bool freshSingletonSupported=false;
};
struct WorkVisit {
    std::size_t physical=0;
    voice_work::Saved* saved=nullptr;
    voice_vector::Context context{};
    unsigned ring=0,sourceOffset=0;
};
// OriginalKernels contract (all methods return bool/optional; no fallback):
// supports(program), preparePhysical(index,PhysicalVoice),
// initializeFresh(index, PhysicalVoice, saved, X49238),
// cacheReleasePhase(physical), beforeReleaseScan(Budget&), afterReleaseScan(Budget&),
// rebuild(physical,saved), visit(WorkVisit)->optional<Word> graphPeak,
// setControl(cc,value), and releaseVelocity(raw)->original X4923B word.
// These MUST run actual recovered graph/source/matrix kernels. In particular
// preparePhysical is P5305F; initializeFresh includes P52F8A/P564CB
// (P52F8A selects a resource word for Yphysical2E; it is not assumed pitch),
// cacheReleasePhase is P53045,
// and visit performs real source/AMP/matrix production (Y7/YC), not stored
// native floats or externally armed engine_word_bus::Visit objects.
// afterReleaseScan must also run the remaining actual global services through
// P548EA and update Budget from that owner before program graph dispatch.
// This header does not replace P548EA's dynamic profiler with host CPU load.
// Kernel capability is checked before note storage is admitted. A consumer
// without those original kernels gets unsupportedProgram, never substitute
// oscillators, constant gain, fabricated phase or a silent success.
template<std::size_t Capacity,class OriginalKernels> class FreshSingletonOwner {
public:
    FreshSingletonOwner(const Startup& startup,OriginalKernels& kernels)
        : startup_(startup),kernels_(kernels),budget_(startup.budget),scan_(startup.scan),
          pedal_(startup.pedal),cursor_(startup.activationCursor) {}
    struct Entry {bool occupied=false;std::size_t physical=0;voice_work::Saved saved{};
        std::size_t previous=Capacity,next=Capacity;};
    const voice_work::PhysicalPool& physical()const noexcept{return pool_;}
    const std::array<Entry,Capacity>& works()const noexcept{return entries_;}
    const voice_admission::Budget& budget()const noexcept{return budget_;}
    Word partVoiceCount()const noexcept{return partVoiceCount_;}
    // Actual MIDI note and controller events; channel filtering is explicit.
    // Original event transport/readback owns timestamp conversion and routing.
    Status midi(unsigned status,unsigned first,unsigned second,Word originalTimestamp) noexcept {
        if(status>255||first>127||second>127||originalTimestamp< -0x800000||originalTimestamp>0x7fffff)return Status::invalid;
        if((status&15)!=startup_.midiChannel)return Status::ignored;
        switch(status&0xf0) {
        case 0x90:if(second)return noteOn(first,second,originalTimestamp);[[fallthrough]];
        case 0x80:return noteOff(first,second);
        case 0xb0:
            // Original controller dispatcher performs its own transfer/flags.
            // It returns the exact new Xpart117 word for CC64; other CCs
            // update the live original control owner through the same call.
            {if(!ready())return Status::unsupportedProgram;
             const auto value=kernels_.setControl(first,second);if(!value)return Status::missingOriginalKernel;
             if(first==64){const auto old=pedal_;pedal_=*value;if(old!=0&&pedal_==0)pool_.pedalUp(startup_.part,std::size_t(scan_.count));}
             return Status::applied;}
        default:return Status::ignored;
        }
    }
    // P5588B increments the epoch BEFORE draining timestamped MIDI groups.
    // The caller invokes this at the established P5588B point, then midi(),
    // then globalService() at P5630A. Host frame zero is not that phase.
    Status beginEventService() noexcept {
        if(!ready())return Status::unsupportedProgram;
        voice_admission::advanceEpoch(budget_.epoch);return Status::applied;
    }
    // Call from P53840's global service after P5586E has drained admitted
    // timestamp groups. P5630A/P5632C/P5632E precede P56330's release scan;
    // P523CD/P530B6 and remaining physical services follow it. The hooks retain
    // this ordering and the phase cache; they do not invent a service deadline.
    Status globalService() noexcept {
        if(!ready())return Status::unsupportedProgram;
        if(!kernels_.beforeReleaseScan(budget_))return Status::missingOriginalKernel;
        for(std::size_t i=0;i<std::size_t(scan_.count);++i) {
            auto& p=pool_.voices[i];if(p.state!=-0x10000)continue;
            auto* e=entryFor(i);if(!e)return Status::missingOriginalKernel;
            if(!kernels_.cacheReleasePhase(i))return Status::missingOriginalKernel;
            voice_work::servicePendingRelease(p,e->saved,partVoiceCount_);
        }
        if(!kernels_.afterReleaseScan(budget_))return Status::missingOriginalKernel;
        return Status::applied;
    }
    // Invoke from the ordinary program's actual P5443D graph dispatch.
    // It is independent of host callback geometry; Y22 is the adaptive span.
    // The circular anchor's next work is visited first. No pending promotion
    // or original retirement is inferred from storage capacity or note-off.
    Status visitProgram(Word originalRetirementThreshold) noexcept {
        if(!ready())return Status::unsupportedProgram;
        if(!activeCount_)return Status::applied;
        auto index=entries_[anchor_].next;
        for(std::size_t n=0;n<activeCount_;++n) {
            auto& e=entries_[index];index=e.next;
            if(voice_admission::retiresInVisit(e.saved.at(0x1f87),originalRetirementThreshold))return Status::unsupportedRetirement;
            auto prospective=e.saved;
            const auto ring=voice_work::advanceRing(prospective,budget_.span);
            const auto dispatch=voice_work::beginVisit(prospective,startup_.graphExponent);
            if(!ring||!dispatch)return Status::unsupportedGraph;
            if(dispatch->dispatch==voice_work::Dispatch::rebuildGraph && !kernels_.rebuild(e.physical,prospective))return Status::missingOriginalKernel;
            const auto context=voice_vector::prepare(1u<<dispatch->graphAdaptiveShift,
                dispatch->graphAdaptiveShift,startup_.voiceExponentLimit);
            if(!context)return Status::unsupportedGraph;
            e.saved=prospective;
            Word peak=0;
            for(unsigned offset=0;offset<=context->sourceModulo;offset+=context->frames) {
                const auto result=kernels_.visit(WorkVisit{e.physical,&e.saved,*context,unsigned(*ring),offset});
                if(!result)return Status::missingOriginalKernel;
                // Original graph peak callback owns accumulation across passes.
                peak=*result;
            }
            e.saved.at(0x1f87)=voice_admission::nextActivity(e.saved.fade(),peak,e.saved.at(0x1f87));
        }
        return Status::applied;
    }
private:
    bool ready()const noexcept {
        return startup_.freshSingletonSupported && startup_.midiChannel<16 &&
            startup_.activationCursor<=16 && scan_.count>=1&&scan_.count<=55 &&
            startup_.graphExponent>=6 && startup_.graphExponent<=9 &&
            budget_.span==(1<<startup_.graphExponent) &&
            startup_.voiceExponentLimit>=2 && startup_.voiceExponentLimit<=7 &&
            voice_admission::valid(budget_) && kernels_.supports(startup_);
    }
    Entry* entryFor(std::size_t physical) noexcept {
        for(auto& e:entries_)if(e.occupied&&e.physical==physical)return &e;
        return nullptr;
    }
    Status noteOff(unsigned note,unsigned velocity) noexcept {
        if(!ready())return Status::unsupportedProgram;
        const auto release=kernels_.releaseVelocity(velocity);
        if(!release)return Status::missingOriginalKernel;
        return pool_.noteOff(startup_.part,Word(note*65536),pedal_,*release,std::size_t(scan_.count))?Status::applied:Status::invalid;
    }
    Status noteOn(unsigned note,unsigned velocity,Word timestamp) noexcept {
        if(!ready())return Status::unsupportedProgram;
        const auto physical=pool_.firstFree();if(!physical)return Status::physicalFull;
        std::size_t slot=0;while(slot<Capacity&&entries_[slot].occupied)++slot;
        if(slot==Capacity)return Status::storageFull;
        auto admission=budget_;admission.timestamp=timestamp;
        const auto decision=voice_admission::decide(admission);if(!decision)return Status::invalid;
        // P54714 promotion and P5474D's random overdue-time correction need
        // their real background/resource owner. Do not emulate them as FIFO.
        if(decision->placement==voice_admission::Placement::pending)return Status::unsupportedPending;
        const Word expanded=Word(velocity*66052);
        auto nextPool=pool_;
        const auto admitted=nextPool.admitSingleton(startup_.part,Word(note*65536),expanded);
        if(!admitted)return Status::physicalFull;
        if(!kernels_.preparePhysical(*physical,nextPool.voices[*physical]))return Status::missingOriginalKernel;
        auto nextCursor=cursor_;
        const auto activation=voice_admission::activationWord(startup_.activationWords,nextCursor);
        if(!activation)return Status::invalid;
        auto saved=voice_work::activate(startup_.part,Word(note*65536),expanded,
            startup_.originalY17,*activation);
        saved.at(0x1f7f)=decision->previous;saved.at(0x1f89)=decision->ring;
        // Fresh singleton work/source init executes before any graph visit.
        if(!kernels_.initializeFresh(*physical,nextPool.voices[*physical],saved,0x10000))return Status::missingOriginalKernel;
        pool_=nextPool;
        scan_.admitted(*admitted);cursor_=nextCursor;
        entries_[slot]={true,*admitted,saved,slot,slot};++partVoiceCount_;
        // P544BD inserts between the old anchor.previous and old anchor.
        // Immediate makes new work the anchor. P54790 delayed restores the
        // old anchor; P54419 starts at anchor.next. Inserting three immediate
        // works A/B/C therefore visits B,A,C, not FIFO or reverse FIFO.
        const auto oldAnchor=anchor_;
        if(activeCount_) {
            const auto previous=entries_[oldAnchor].previous;
            entries_[slot].previous=previous;entries_[slot].next=oldAnchor;
            entries_[previous].next=slot;entries_[oldAnchor].previous=slot;
        }
        if(!activeCount_||decision->placement==voice_admission::Placement::immediate)anchor_=slot;
        if(decision->placement==voice_admission::Placement::immediate)
            budget_.busy=voice_admission::addGraphCost(budget_.busy,budget_.cost,startup_.originalX548D5);
        else budget_.extra=voice_admission::addGraphCost(budget_.extra,budget_.cost,startup_.originalX548D5);
        ++activeCount_;budget_.timestamp=timestamp;
        return Status::applied;
    }
    Startup startup_;OriginalKernels& kernels_;voice_admission::Budget budget_;
    voice_admission::PhysicalScan scan_;Word pedal_=0,partVoiceCount_=0;unsigned cursor_=0;
    voice_work::PhysicalPool pool_{};
    std::array<Entry,Capacity> entries_{};
    std::size_t anchor_=Capacity,activeCount_=0;
};
} // namespace virion::ti2::singleton_event
