#pragma once
#include "ti2_control_receivers.hpp"
#include "ti2_control_cadence.hpp"

namespace virion::ti2_control_runtime {
namespace receivers=ti2_control_receivers;
namespace smooth=ti2_control_smooth;
enum class Status {
    applied,missingMetadata,invalidMetadata,invalidMode,invalidOrdinal,invalidWord,
    unboundReceiver,busy,invalidLayout,unsupportedRate,externalServiceRequired
};
using Consumer=void(*)(void*,receivers::ReceiverWord) noexcept;
struct Coverage {
    unsigned eligible=0,boundEligible=0,bound=0;
    bool metadataAvailable=false;
    bool complete()const noexcept {return metadataAvailable && eligible==boundEligible;}
};
struct ReceiveResult {Status status;bool queued=false;};

// Single-owner orchestration of the independently checked original ingress,
// primary service and working-bank replay. This class never guesses a physical
// transfer law: an unregistered receiver is explicitly rejected before queueing.
// The A153 mode is the sole built-in receiver. Consumer/context publication and
// fresh initialization are setup operations, synchronized by the owner.
class Runtime final {
public:
    explicit Runtime(unsigned owner=0x10000)noexcept:owner_(owner),ingress_(owner) {}
    bool configured()const noexcept {return ingress_.ready();}
    unsigned mode()const noexcept {return mode_;}
    std::uint64_t frames()const noexcept {return frames_;}
    unsigned phase()const noexcept {return unsigned(frames_%globalFrames);}
    unsigned untilPrimary()const noexcept {return globalFrames-phase();}
    std::uint64_t primaryServices()const noexcept {return services_;}
    const receivers::Ingress& ingress()const noexcept {return ingress_;}
    bool adoptQueueStore(unsigned address,std::int32_t value)noexcept {return ingress_.adoptQueueStore(address,value);}

    bool lastPrimaryWorked()const noexcept {return primaryWorked_;}
    static constexpr unsigned globalFrames=64;

    // Only an explicitly fresh owner/epoch may use this operation. A live
    // preset edit uses setMode/receive, never configureFresh/reset. Frame zero
    // defines a native service epoch; the absolute firmware instruction/sample
    // phase remains an external coordinator qualification, not recovered here.
    Status configureFresh(const receivers::Metadata& metadata)noexcept {
        const auto status=ingress_.configure(metadata);
        if(status!=receivers::Status::applied)return translate(status);
        frames_=services_=0;serviced_=primaryWorked_=false;
        return setMode(mode_);
    }
    Status updateMetadata(const receivers::Metadata& metadata)noexcept {
        return translate(ingress_.updateMetadata(metadata));
    }
    Status selectPart(unsigned owner,unsigned mode,std::int32_t countdown)noexcept {
        const auto status=ingress_.selectOwner(owner,mode,countdown);
        if(status!=receivers::Status::applied)return translate(status);
        owner_=owner;mode_=mode;return Status::applied;
    }
    Status retirePart(unsigned owner)noexcept {return translate(ingress_.retireOwner(owner));}
    Status invalidatePartReceiver(unsigned owner,unsigned ordinal)noexcept {return translate(ingress_.invalidateReceiver(owner,ordinal));}
    Status setConsumer(unsigned ordinal,Consumer consume,void* context)noexcept {
        if(ordinal>=receivers::count)return Status::invalidOrdinal;
        for(const auto& record:ingress_.scheduler().records())if(record.active)return Status::busy;
        consumers_[ordinal]={consume,context};return Status::applied;
    }
    // Value-owned coordinators relocate their callback context when copied for
    // a transaction. This changes no receiver, callback or queued record and
    // therefore must not use setConsumer's fresh-binding/busy operation.
    void relocateConsumerContext(const void* previous,void* replacement)noexcept {
        for(auto& target:consumers_)if(target.context==previous)target.context=replacement;
        for(auto& target:performance_)if(target.context==previous)target.context=replacement;
    }
    Status setPerformanceConsumer(receivers::Binding binding,Consumer consume,void* context)noexcept {
        const auto index=receivers::Ingress::performanceIndex(binding.descriptor);
        if(!index||!ingress_.configurePerformanceBinding(binding))return Status::invalidMetadata;
        performance_[*index]={consume,context};return Status::applied;
    }
    ReceiveResult receiveDescriptor(unsigned descriptor,std::int32_t word,std::int32_t partYMinusTwo=0)noexcept {
        if(const auto ordinal=receivers::Metadata::ordinal(descriptor))return receive(*ordinal,word,partYMinusTwo);
        if(!configured())return {Status::missingMetadata};const auto index=receivers::Ingress::performanceIndex(descriptor);
        if(!index||!performance_[*index].consume)return {Status::unboundReceiver};
        const auto result=ingress_.receiveDescriptor(descriptor,word,[&](auto receiver){dispatch(receiver);},partYMinusTwo);
        return {translate(result.status),result.queued};
    }
    bool bound(unsigned ordinal)const noexcept {
        return ordinal<receivers::count && (ordinal==receivers::modeOrdinal || consumers_[ordinal].consume);
    }
    Coverage coverage()const noexcept {
        Coverage result;result.metadataAvailable=configured();
        for(unsigned i=0;i<receivers::count;++i) {
            const auto b=ingress_.binding(i);if(!b)continue;
            result.bound+=bound(i);
            if(b->eligible){++result.eligible;result.boundEligible+=bound(i);}
        }
        return result;
    }
    Status setMode(unsigned mode)noexcept {
        if(mode>20)return Status::invalidMode;
        mode_=mode; // Authored target survives a missing resource.
        if(!configured())return Status::missingMetadata;
        return receive(receivers::modeOrdinal,std::int32_t(mode<<16)).status;
    }
    ReceiveResult receive(unsigned ordinal,std::int32_t word,
                          std::int32_t partYMinusTwo=0)noexcept {
        if(ordinal>=receivers::count)return {Status::invalidOrdinal};
        if(word<0 || word>0x7f0000)return {Status::invalidWord};
        if(ordinal==receivers::modeOrdinal && ((word&0xffff) || word>(20<<16)))return {Status::invalidMode};
        if(ordinal==receivers::modeOrdinal)mode_=unsigned(word)>>16;
        if(!configured())return {Status::missingMetadata};
        if(!bound(ordinal))return {Status::unboundReceiver};
        const auto result=ingress_.receive(ordinal,word,[&](auto receiver){dispatch(receiver);},partYMinusTwo);
        return {translate(result.status),result.queued};
    }
    std::optional<std::int32_t> authored(unsigned ordinal)const noexcept {
        if(ordinal==receivers::modeOrdinal)return std::int32_t(mode_<<16);
        return ingress_.authored(ordinal);
    }
    std::optional<std::int32_t> dispatched(unsigned ordinal)const noexcept {return ingress_.dispatched(ordinal);}

    // Call once before rendering the first frame of each observed global
    // 64-frame span. Repeated calls at the same boundary are idempotent.
    // It runs even in Off and silence: retired/queued history is not erased.
    Status beginPrimary()noexcept {
        if(!configured())return Status::missingMetadata;
        if(phase()!=0 || serviced_)return Status::applied;
        const auto graph=*smooth::globalBlockLayout(globalFrames,6);
        const auto result=ingress_.servicePrimary(graph,[&](auto receiver){dispatch(receiver);});
        if(!result)return Status::invalidLayout;
        primaryWorked_=*result;serviced_=true;++services_;return Status::applied;
    }
    template<class ReadMode> Status beginPrimaryOwned(const ReadMode& readMode)noexcept {
        if(!configured())return Status::missingMetadata;
        if(phase()!=0||serviced_)return Status::applied;
        const auto result=ingress_.servicePrimaryOwned(*smooth::globalBlockLayout(globalFrames,6),readMode,
            [&](auto receiver){dispatch(receiver);});
        if(!result)return Status::invalidLayout;
        primaryWorked_=*result;serviced_=true;++services_;return Status::applied;
    }
    // Audio owns elapsed time. Never consume across an unserviced primary
    // boundary; the host block size cannot alter the original graph layout.
    Status elapse(unsigned frames)noexcept {
        if(!configured())return Status::missingMetadata;
        if(!serviced_ || frames>untilPrimary())return Status::invalidLayout;
        frames_+=frames;if(phase()==0)serviced_=false;return Status::applied;
    }
    Status musical(smooth::MusicalClockWords clock)noexcept {
        if(!configured())return Status::missingMetadata;
        return ingress_.serviceMusical(clock,[&](auto receiver){dispatch(receiver);})?
            Status::applied:Status::invalidWord;
    }
    // Actual canonical callback continuation, after its shared queue stores
    // have been adopted. This is working dispatch, not authored parameter ingress.
    Status dispatchCanonicalWorking(unsigned owner,unsigned descriptor,std::int32_t value)noexcept {
        if(!configured())return Status::missingMetadata;
        const auto ordinal=receivers::Metadata::ordinal(descriptor);
        if(ordinal){if(!consumers_[*ordinal].consume)return Status::unboundReceiver;}
        else {const auto index=receivers::Ingress::performanceIndex(descriptor);if(!index||!performance_[*index].consume)return Status::unboundReceiver;}
        return translate(ingress_.dispatchWorkingOwned(owner,descriptor,value,[&](auto word){dispatch(word);}));
    }
    bool adoptSequenceWord(std::int32_t value)noexcept{return ingress_.adoptSequenceWord(value);}
    Status noteOn()noexcept {
        return translate(ingress_.noteOn([&](auto receiver){dispatch(receiver);}));
    }
    std::optional<smooth::ReplayBank> replay(smooth::BlockLayout layout)const noexcept {
        if(!configured() || !serviced_)return std::nullopt;
        smooth::ReplayBank bank;
        if(!bank.begin(ingress_.scheduler(),owner_,layout,primaryWorked_))return std::nullopt;
        return bank;
    }
    std::optional<smooth::ReplayBank> replayOwned(smooth::BlockLayout layout)const noexcept {
        if(!configured()||!serviced_)return {};
        smooth::ReplayBank bank;if(!bank.begin(ingress_.scheduler(),owner_,layout,primaryWorked_,true))return {};return bank;
    }
    template<class ReadMode> smooth::ReplayStep replayNextOwned(smooth::ReplayBank& bank,std::int32_t gate,const ReadMode& readMode)noexcept {
        if(!configured())return smooth::ReplayStep::unavailable;
        return bank.nextOwned(gate,readMode,[&](unsigned owner,unsigned receiver,std::int32_t word){
            ingress_.dispatchWorkingOwned(owner,receiver,word,[&](auto value){dispatch(value);});
        });
    }
    smooth::ReplayStep replayNext(smooth::ReplayBank& bank,std::int32_t serviceGate)noexcept {
        if(!configured())return smooth::ReplayStep::unavailable;
        return bank.next(serviceGate,[&](unsigned receiver,std::int32_t word){
            ingress_.dispatchWorkingCurrent(receiver,word,[&](auto value){dispatch(value);});
        });
    }
private:
    static Status translate(receivers::Status value)noexcept {
        switch(value) {
        case receivers::Status::applied:return Status::applied;
        case receivers::Status::missingMetadata:return Status::missingMetadata;
        case receivers::Status::invalidMetadata:return Status::invalidMetadata;
        case receivers::Status::invalidMode:return Status::invalidMode;
        case receivers::Status::invalidOrdinal:return Status::invalidOrdinal;
        case receivers::Status::invalidWord:return Status::invalidWord;
        default:return Status::invalidLayout;
        }
    }
    void dispatch(receivers::ReceiverWord word)noexcept {
        if(!word.hasOrdinal){const auto index=receivers::Ingress::performanceIndex(word.binding.descriptor);if(!index)return;const auto& target=performance_[*index];if(target.consume)target.consume(target.context,word);return;}
        const auto& target=consumers_[word.ordinal];
        if(target.consume)target.consume(target.context,word);
    }
    struct Target {Consumer consume=nullptr;void* context=nullptr;};
    unsigned owner_,mode_=0;
    receivers::Ingress ingress_;
    std::array<Target,receivers::count> consumers_{};
    std::array<Target,2> performance_{};
    std::uint64_t frames_=0,services_=0;
    bool serviced_=false,primaryWorked_=false;
};
} // namespace virion::ti2_control_runtime
