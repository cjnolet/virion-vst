#pragma once
#include "ti2_control_smooth.hpp"
#include "ti2_control_cadence.hpp"
#include <dsp_lab/words.hpp>
#include <array>
#include <cstdint>
#include <istream>
#include <optional>

namespace virion::ti2_control_receivers {
inline constexpr unsigned count=512,modeOrdinal=153;
inline constexpr std::uint32_t valueBase=0x47b51,specialDescriptor=0x4fc0b;

struct Binding {
    // The original queue keys the HANDLER descriptor cell, not its contents.
    // Different descriptors sharing a callback remain independent receivers.
    std::uint32_t descriptor=0,callback=0;
    bool eligible=false;
    constexpr bool specialZeroContext(std::int32_t partYMinusTwo)const noexcept {
        return descriptor==specialDescriptor && partYMinusTwo==0;
    }
};

// Immutable, setup-time private-data adapter. It contains no original code.
// Eligibility is the callback's first P-word !=0 at the extracted image state.
// A loader image is not a claim that later self-modifying callback changes are
// impossible: a caller observing such a change must publish the matching map
// outside processing. Resource provenance/authentication belongs to its owner.
class Metadata final {
public:
    inline static constexpr std::array<std::uint32_t,8> header{{
        0x52544356,1,count,valueBase,modeOrdinal,specialDescriptor,0x7f0000,0}};
    static constexpr std::size_t byteSize=32+count*8;
    static std::optional<Metadata> parse(const std::uint8_t* bytes,std::size_t size) {
        if(!bytes || size!=byteSize)return std::nullopt;
        constexpr dsp_lab::WordFormat format{4,32,dsp_lab::ByteOrder::little};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(bytes,size,i,format)!=header[i])return std::nullopt;
        Metadata candidate;
        for(unsigned i=0;i<count;++i) {
            const auto callback=std::uint32_t(dsp_lab::read_unsigned_word(bytes,size,8+2*i,format));
            const auto flags=std::uint32_t(dsp_lab::read_unsigned_word(bytes,size,9+2*i,format));
            if(!callback || callback>0xfffff || flags>1)return std::nullopt;
            candidate.callbacks_[i]=callback;candidate.eligible_[i]=flags!=0;
        }
        // This format describes the recovered OS5.1.7 Single receiver table.
        // A153's leading NOP makes it direct; its body changes scheduler mode.
        if(candidate.callbacks_[modeOrdinal]!=0x51afb || candidate.eligible_[modeOrdinal])
            return std::nullopt;
        candidate.valid_=true;
        return candidate;
    }
    bool valid()const noexcept {return valid_;}
    std::optional<Binding> binding(unsigned ordinal)const noexcept {
        if(!valid_ || ordinal>=count)return std::nullopt;
        return Binding{valueBase+2*ordinal+1,callbacks_[ordinal],eligible_[ordinal]};
    }
    static constexpr std::optional<unsigned> ordinal(std::uint32_t descriptor)noexcept {
        if(descriptor<valueBase+1 || descriptor>valueBase+2*count-1 ||
           (descriptor-valueBase-1)%2)return std::nullopt;
        return unsigned((descriptor-valueBase-1)/2);
    }
private:
    std::array<std::uint32_t,count> callbacks_{};
    std::array<bool,count> eligible_{};
    bool valid_=false;
};

inline std::optional<Metadata> loadMetadata(std::istream& input) {
    std::array<std::uint8_t,Metadata::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size()) ||
       input.peek()!=std::char_traits<char>::eof() || input.bad())return std::nullopt;
    return Metadata::parse(bytes.data(),bytes.size());
}

struct ReceiverWord {
    unsigned ordinal;
    Binding binding;
    std::int32_t rawWord; // Original unexpanded Y0, NOT callback A/stored Hz.
    unsigned owner=0;
    bool hasOrdinal=true; // false only for explicitly bound pre-512 descriptors
 // Actual R1 for retained-owner service; never a voice index.
};
enum class Status { applied,missingMetadata,invalidMetadata,invalidOrdinal,invalidWord,invalidMode,invalidOwner,invalidShift };
struct ReceiveResult {Status status;bool queued=false;};

// Single-mode raw ingress only. Native-unit inversion, original callback
// transfer laws, bulk-load ordering and service cadence belong to integration.
// No missing resource is replaced by an inferred "continuous parameter" map.
// configure/clearMetadata are synchronized setup operations for a fresh owner;
// they must NOT be used for ordinary live mode/preset changes. Processing never
// allocates, locks, performs I/O or executes firmware. Apply must not reenter.
class Ingress final {
public:
    explicit Ingress(unsigned owner=0x10000)noexcept:owner_(owner),scheduler_(owner) {}
    Status configure(const Metadata& metadata)noexcept {
        if(!owner_ || owner_>0x7fffff)return Status::invalidOwner;
        if(!metadata.valid())return Status::invalidMetadata;
        metadata_=metadata;resetFresh();return Status::applied;
    }
    // A separately observed runtime callback-map change must not masquerade
    // as a fresh instance. Descriptor identities and all histories stay fixed.
    // Synchronization/provenance of the new map remain the caller's setup job.
    Status updateMetadata(const Metadata& metadata)noexcept {
        if(!metadata_)return Status::missingMetadata;
        if(!metadata.valid())return Status::invalidMetadata;
        metadata_=metadata;return Status::applied;
    }
    void clearMetadata()noexcept {metadata_.reset();resetFresh();}
    bool ready()const noexcept {return bool(metadata_);}
    static std::optional<unsigned> performanceIndex(unsigned descriptor)noexcept {
        if(descriptor==0x47b4e)return 0;if(descriptor==0x47b50)return 1;return {};
    }
    bool configurePerformanceBinding(Binding binding)noexcept {
        const auto index=performanceIndex(binding.descriptor);
        if(!metadata_||!index||binding.callback!=(*index==0?0x519b5u:0x4fbb7u))return false;
        for(const auto& r:scheduler_.records())if(r.active)return false;
        performance_[*index]=binding;return true;
    }
    std::optional<Binding> performanceBinding(unsigned descriptor)const noexcept {
        const auto index=performanceIndex(descriptor);return index?performance_[*index]:std::nullopt;
    }
    template<class Apply> ReceiveResult receiveDescriptor(unsigned descriptor,std::int32_t word,Apply&& apply,std::int32_t partYMinusTwo=0)noexcept {
        if(const auto ordinal=Metadata::ordinal(descriptor))return receive(*ordinal,word,apply,partYMinusTwo);
        if(!metadata_)return {Status::missingMetadata};const auto binding=performanceBinding(descriptor);if(!binding)return {Status::invalidOrdinal};
        const auto result=scheduler_.receivePerformanceDescriptor(descriptor,word,binding->eligible);if(!result)return {Status::invalidWord};
        dispatch(descriptor,result->value,apply);return {Status::applied,result->queued};
    }

    std::optional<Binding> binding(unsigned ordinal)const noexcept {
        return metadata_?metadata_->binding(ordinal):std::nullopt;
    }
    std::optional<std::int32_t> authored(unsigned ordinal)const noexcept {
        return ordinal<count && authoredKnown_[ordinal]?std::optional<std::int32_t>(authored_[ordinal]):std::nullopt;
    }
    std::optional<std::int32_t> dispatched(unsigned ordinal)const noexcept {
        return ordinal<count && dispatchedKnown_[ordinal]?std::optional<std::int32_t>(dispatched_[ordinal]):std::nullopt;
    }
    const ti2_control_smooth::Controller& scheduler()const noexcept {return scheduler_;}
    bool adoptQueueStore(unsigned address,std::int32_t value)noexcept {return scheduler_.adoptQueueStore(address,value);}

    bool adoptSequenceWord(std::int32_t value)noexcept{return scheduler_.adoptSequenceWord(value);}

    Status selectOwner(unsigned owner,unsigned mode,std::int32_t countdown)noexcept {
        if(!metadata_)return Status::missingMetadata;
        if(!scheduler_.selectOwner(owner,mode,countdown))return Status::invalidOwner;
        if(owner_!=owner){authored_={};dispatched_={};authoredKnown_={};dispatchedKnown_={};}
        owner_=owner;return Status::applied;
    }
    Status retireOwner(unsigned owner)noexcept {
        if(!metadata_)return Status::missingMetadata;
        return scheduler_.clearOwner(owner)?Status::applied:Status::invalidOwner;
    }
    Status invalidateReceiver(unsigned owner,unsigned ordinal)noexcept {
        if(!metadata_)return Status::missingMetadata;
        const auto binding=metadata_->binding(ordinal);if(!binding)return Status::invalidOrdinal;
        return scheduler_.clearReceiver(owner,binding->descriptor)?Status::applied:Status::invalidOwner;
    }
    template<class ReadMode,class Apply>
    std::optional<bool> servicePrimaryOwned(ti2_control_smooth::BlockLayout layout,const ReadMode& readMode,Apply&& apply)noexcept {
        if(!metadata_)return {};
        const auto checked=ti2_control_smooth::globalBlockLayout(layout.spanFrames,layout.spanExponent);
        if(!checked||layout.extraSpans||layout.totalMask!=layout.spanMask||layout.controlShift!=checked->controlShift||
           layout.spanMask!=checked->spanMask||layout.halfSpan!=checked->halfSpan)return {};
        bool worked=false;
        if(!scheduler_.ordinaryTickOwned(layout.controlShift,0,readMode,[&](unsigned owner,unsigned receiver,std::int32_t word){
            worked=true;dispatch(receiver,word,apply,owner);
        }))return {};
        return worked;
    }
    template<class Apply> Status dispatchWorkingOwned(unsigned owner,unsigned descriptor,std::int32_t word,Apply&& apply)noexcept {
        if(!metadata_)return Status::missingMetadata;
        if(!owner||owner>0x7fffff)return Status::invalidOwner;
        const auto ordinal=Metadata::ordinal(descriptor);if(!ordinal&&!performanceBinding(descriptor))return Status::invalidOrdinal;
        if(word< -0x800000||word>0x7fffff||(word<0&&descriptor!=0x47b50))return Status::invalidWord;
        if(ordinal&&*ordinal==modeOrdinal)return Status::invalidMode;
        dispatch(descriptor,word,apply,owner);return Status::applied;
    }

    // Join an independently serviced original working-copy receiver back to
    // its audible callback. This never advances the primary queue/history or
    // replaces the authored target. The external working policy owns timing.
    template<class Apply>
    Status dispatchWorkingCurrent(unsigned descriptor,std::int32_t word,Apply&& apply)noexcept {
        if(!metadata_)return Status::missingMetadata;
        const auto ordinal=Metadata::ordinal(descriptor);
        if(!ordinal&&!performanceBinding(descriptor))return Status::invalidOrdinal;
        if(word< -0x800000 || word>0x7fffff || (word<0&&descriptor!=0x47b50))return Status::invalidWord;
        // The mode receiver is ineligible and cannot occur in a valid queue.
        if(ordinal&&*ordinal==modeOrdinal)return Status::invalidMode;
        dispatch(descriptor,word,apply);return Status::applied;
    }

    template<class Apply>
    ReceiveResult receive(unsigned ordinal,std::int32_t word,Apply&& apply,
                          std::int32_t partYMinusTwo=0)noexcept {
        if(!metadata_)return {Status::missingMetadata};
        const auto binding=metadata_->binding(ordinal);
        if(!binding)return {Status::invalidOrdinal};
        if(word<0 || word>0x7f0000)return {Status::invalidWord};
        // The public mode receiver is discrete. Fractional/undefined modes are
        // outside this adapter's stated domain, rather than silently rounded.
        if(ordinal==modeOrdinal && ((word&0xffff)!=0 || word>(20<<16)))return {Status::invalidMode};
        authored_[ordinal]=word;authoredKnown_[ordinal]=true; // P51A12 precedes queuing.
        const auto result=scheduler_.receive(binding->descriptor,word,binding->eligible,
                                             binding->specialZeroContext(partYMinusTwo));
        if(!result)return {Status::invalidOwner}; // impossible after valid configure.
        dispatch(binding->descriptor,result->value,apply);
        return {Status::applied,result->queued};
    }
    // Typed joins to the recovered global/replay cadence; keep mutable
    // scheduler access inside the raw ingress ownership boundary.
    template<class Apply>
    std::optional<bool> servicePrimary(ti2_control_smooth::BlockLayout layout,Apply&& apply)noexcept {
        if(!metadata_)return std::nullopt;
        return ti2_control_smooth::primaryService(scheduler_,layout,
            [&](unsigned receiver,std::int32_t word){dispatch(receiver,word,apply);});
    }
    template<class Apply>
    bool serviceMusical(ti2_control_smooth::MusicalClockWords clock,Apply&& apply)noexcept {
        if(!metadata_)return false;
        return ti2_control_smooth::musicalService(scheduler_,clock,
            [&](unsigned receiver,std::int32_t word){dispatch(receiver,word,apply);});
    }
    template<class Apply>
    Status ordinaryTick(unsigned shift,Apply&& apply)noexcept {
        if(!metadata_)return Status::missingMetadata;
        if(shift>8)return Status::invalidShift;
        scheduler_.ordinaryTick(shift,[&](unsigned receiver,std::int32_t word){dispatch(receiver,word,apply);});
        return Status::applied;
    }
    template<class Apply>
    Status musicalTick(bool pulse,bool primary,bool secondary,Apply&& apply)noexcept {
        if(!metadata_)return Status::missingMetadata;
        scheduler_.musicalTick(pulse,primary,secondary,[&](unsigned receiver,std::int32_t word){dispatch(receiver,word,apply);});
        return Status::applied;
    }
    template<class Apply>
    Status noteOn(Apply&& apply)noexcept {
        if(!metadata_)return Status::missingMetadata;
        scheduler_.noteOn([&](unsigned receiver,std::int32_t word){dispatch(receiver,word,apply);});
        return Status::applied;
    }
private:
    void resetFresh()noexcept {
        scheduler_=ti2_control_smooth::Controller(owner_);
        authored_={};dispatched_={};authoredKnown_={};dispatchedKnown_={};
    }
    template<class Apply>
    void dispatch(unsigned descriptor,std::int32_t word,Apply& apply,unsigned dispatchOwner=0)noexcept {
        const auto ordinal=Metadata::ordinal(descriptor);
        if(!ordinal){const auto binding=performanceBinding(descriptor);if(!binding)return;
            apply(ReceiverWord{0,*binding,word,dispatchOwner?dispatchOwner:owner_,false});return;
        }
        const auto binding=metadata_->binding(*ordinal);
        if(*ordinal==modeOrdinal)scheduler_.setMode(unsigned(word)>>16);
        if(!dispatchOwner)dispatchOwner=owner_;
        if(dispatchOwner==owner_){dispatched_[*ordinal]=word;dispatchedKnown_[*ordinal]=true;}
        apply(ReceiverWord{*ordinal,*binding,word,dispatchOwner});
    }
    unsigned owner_;
    ti2_control_smooth::Controller scheduler_;
    std::optional<Metadata> metadata_;
    std::array<std::optional<Binding>,2> performance_{};
    std::array<std::int32_t,count> authored_{},dispatched_{};
    std::array<bool,count> authoredKnown_{},dispatchedKnown_{};
};
} // namespace virion::ti2_control_receivers
