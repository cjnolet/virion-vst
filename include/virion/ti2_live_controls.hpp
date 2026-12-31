#pragma once
#include "ti2_control_runtime.hpp"
#include "ti2_canonical_note_flush.hpp"
#include "ti2_wave_cache_producer.hpp"
#include "ti2_live_parameter_bindings.hpp"
#include "ti2_performance_controllers.hpp"
#include "virus_import.hpp"
#include <cmath>
#include <type_traits>

namespace virion::ti2::live_controls {
namespace cr=ti2_control_receivers;
namespace ct=ti2_control_runtime;
using Word=std::int32_t;
using Space=wave_cache::Space;
using Journal=dsp_lab::runtime::IndexedWriteJournal<Word,unsigned,8192>;
enum class Status {applied,uninitialized,invalidCarrier,invalidInput,unsupportedReceiver,
    runtimeRejected,receiverRejected};
struct Result {
    Status status=Status::applied;
    ct::Status runtime=ct::Status::applied;
    bool queued=false;
    explicit operator bool()const noexcept{return status==Status::applied;}
};
// Compatibility with the initial callback-bank contract, which required an
// Expanded view on every visit. The maintained CB4 bank explicitly declares
// false once it limits reads to the original receiver's actual scope.
template<class Receiver,class=void>struct RequiresExpanded:std::true_type {};
template<class Receiver>struct RequiresExpanded<Receiver,std::void_t<decltype(Receiver::requiresExpanded)>>:
    std::integral_constant<bool,Receiver::requiresExpanded> {};

template<class Receiver,class=void>struct HasPerformanceDescriptors:std::false_type {};
template<class Receiver>struct HasPerformanceDescriptors<Receiver,std::void_t<decltype(std::declval<const Receiver&>().performanceBinding(0u))>>:std::true_type {};

template<class Receiver,class=void>struct CallbackContext {
 static constexpr bool supported=false;using Type=note_flush::Registers;
};
template<class Receiver>struct CallbackContext<Receiver,std::void_t<typename Receiver::CallbackRegisters>> {
 static constexpr bool supported=true;using Type=typename Receiver::CallbackRegisters;
};

// Single DSP/part live-control owner. Receiver is the maintained canonical
// callback bank, not a captured set of part/voice/source/FX controls. Each
// synchronous operation reads the bank anew, forwards earlier journal stores,
// and publishes Runtime history and stores together only after every callback
// succeeds. No borrowed pointer survives an operation or a value copy.
template<class Receiver> class Owner final {
public:
    using CallbackRegisters=typename CallbackContext<Receiver>::Type;
    Owner()noexcept=default;
    Owner(const Owner& other)noexcept:runtime_(other.runtime_),receiver_(other.receiver_),
        carrier_(other.carrier_),working_(other.working_),part_(other.part_),expanded_(other.expanded_),
        initialized_(other.initialized_) {runtime_.relocateConsumerContext(&other,this);}
    Owner& operator=(const Owner& other)noexcept {
        if(this!=&other){runtime_=other.runtime_;receiver_=other.receiver_;carrier_=other.carrier_;
            working_=other.working_;part_=other.part_;expanded_=other.expanded_;initialized_=other.initialized_;
            runtime_.relocateConsumerContext(&other,this);active_=nullptr;dispatch_=nullptr;callback_=nullptr;}
        return *this;
    }
    // Fresh owner setup only. Program switching/allocation/rebuild must first
    // publish the actual new part/expanded identities; it is never simulated
    // by resetting a held part's queues here.
    bool initialize(const Receiver& receiver,const cr::Metadata& metadata,
                    unsigned part,unsigned expanded,const VirusSingle& rawCarrier)noexcept {
        if(initialized_||!metadata.valid()||part<0x20040||part>0xbffff-0x291||
           (RequiresExpanded<Receiver>::value&&(expanded<0x20000||expanded>0xbffff-0x3a))||!validCarrier(rawCarrier))return false;
        Owner next(*this);next.runtime_=ct::Runtime(part);next.receiver_=receiver;next.carrier_=rawCarrier;
        next.working_=canonicalTIParameterView(rawCarrier);next.part_=part;next.expanded_=expanded;
        for(unsigned ordinal=0;ordinal<cr::count;++ordinal)if(receiver.supports(ordinal))
            if(next.runtime_.setConsumer(ordinal,accept,&next)!=ct::Status::applied)return false;
        if(next.runtime_.configureFresh(metadata)!=ct::Status::applied||
           next.runtime_.setMode(next.working_.parameters[cr::modeOrdinal])!=ct::Status::applied)return false;
        if constexpr(HasPerformanceDescriptors<Receiver>::value)for(unsigned descriptor:{0x47b4eu,0x47b50u})if(const auto binding=receiver.performanceBinding(descriptor))
            if(next.runtime_.setPerformanceConsumer(*binding,accept,&next)!=ct::Status::applied)return false;
        next.initialized_=true;*this=next;return true;
    }
    bool initialized()const noexcept{return initialized_;}
    const ct::Runtime& runtime()const noexcept{return runtime_;}
    const VirusSingle& carrier()const noexcept{return carrier_;}
    const VirusSingle& workingCarrier()const noexcept{return working_;}
    unsigned part()const noexcept{return part_;}
    unsigned expanded()const noexcept{return expanded_;}
    bool supports(unsigned ordinal)const noexcept {
        return ordinal==cr::modeOrdinal||receiver_.supports(ordinal);
    }
    Result updateMetadata(const Receiver& receiver,const cr::Metadata& metadata)noexcept {
        if(!initialized_)return {Status::uninitialized};
        // An executing image update may replace callback bodies/eligibility,
        // while queued descriptor identities and histories remain fixed. A
        // different consumer set needs a separately coordinated fresh owner.
        for(unsigned i=0;i<cr::count;++i)if(receiver_.supports(i)!=receiver.supports(i))
            return {Status::runtimeRejected,ct::Status::busy};
        if constexpr(HasPerformanceDescriptors<Receiver>::value)for(unsigned descriptor:{0x47b4eu,0x47b50u}){
            const auto old=receiver_.performanceBinding(descriptor),replacement=receiver.performanceBinding(descriptor);
            if(bool(old)!=bool(replacement)||(old&&(old->callback!=replacement->callback||old->eligible!=replacement->eligible)))return {Status::runtimeRejected,ct::Status::busy};
        }
        auto next=*this;const auto status=next.runtime_.updateMetadata(metadata);
        if(status!=ct::Status::applied)return {Status::runtimeRejected,status};
        next.receiver_=receiver;*this=next;return {};
    }
    // Live DSP parameter byte ingress after the host has selected this part.
    // Merely storing/importing a Single buffer is not a receiver invocation.
    template<class Read> Result editByte(unsigned ordinal,unsigned byte,const Read& read,Journal& writes)noexcept {
        if(ordinal>=cr::count||byte>127)return {Status::invalidInput};
        const auto context=partContext(read,writes);if(!context)return {initialized_?Status::receiverRejected:Status::uninitialized};
        return transaction(read,writes,[&](Owner& next,const auto&){
            auto result=next.runtime_.receive(ordinal,Word(byte<<16),*context);
            // Imported wire bytes remain immutable, including legacy layouts.
            // Edited canonical v12 bytes are exported from workingCarrier().
            if(result.status==ct::Status::applied)next.working_.parameters[ordinal]=std::uint8_t(byte);
            return Result{Status::applied,result.status,result.queued};
        },ordinal,Word(byte<<16));
    }
    // Exact unexpanded Y0/Q16 ingress, including fractional automation. Never
    // divide by127 or convert through a float; sub-65536 source selectors keep
    // the original direct-index law in the canonical receiver bank.
    template<class Read> Result editQ16(unsigned ordinal,Word q,const Read& read,Journal& writes)noexcept {
        const auto context=partContext(read,writes);if(!context)return {initialized_?Status::receiverRejected:Status::uninitialized};
        return transaction(read,writes,[&](Owner& next,const auto&){const auto result=next.runtime_.receive(ordinal,q,*context);
            return Result{Status::applied,result.status,result.queued};},ordinal,q);
    }
    // Original controller/source-table identities are independently checked by
    // check_performance_controller_bindings.py. MIDI changes performance state,
    // never the program-dump byte carrier. Bank/panic/all-notes events have
    // different original owners and are not reinterpreted as parameter edits.
    template<class Read> Result midiControllerByte(unsigned controller,unsigned byte,
                const Read& read,Journal& writes)noexcept {
        if(controller>127||byte>127)return {Status::invalidInput};
        bool recognized=controller==7;
        for(auto cc:performanceMatrixControllers)recognized|=cc==controller;
        if(!recognized)return {Status::unsupportedReceiver};
        return editQ16(controller,Word(byte<<16),read,writes);
    }
    template<class Read> Result performanceDescriptorQ16(unsigned descriptor,Word q,const Read& read,Journal& writes)noexcept {
        if constexpr(!HasPerformanceDescriptors<Receiver>::value)return {Status::unsupportedReceiver};
        else {
            if(!receiver_.performanceBinding(descriptor))return {Status::unsupportedReceiver};
            return transaction(read,writes,[&](Owner& next,const auto&){const auto result=next.runtime_.receiveDescriptor(descriptor,q);return Result{Status::applied,result.status,result.queued};},cr::count,q,descriptor);
        }
    }
    template<class Read> Result midiPitchBendBytes(unsigned lsb,unsigned msb,const Read& read,Journal& writes)noexcept {
        if(lsb>127||msb>127)return {Status::invalidInput};
        return performanceDescriptorQ16(0x47b50,(Word(msb)-64)*131072+Word(lsb)*1024,read,writes);
    }
    template<class Read> Result midiChannelPressureByte(unsigned byte,const Read& read,Journal& writes)noexcept {
        if(byte>127)return {Status::invalidInput};return performanceDescriptorQ16(0x47b4e,Word(byte<<16),read,writes);
    }
    // Only for a host control whose declared plain domain IS a TI raw byte.
    // Physical Hz/dB/time controls require their recovered per-field inverse;
    // applying this conversion to such a parameter is outside this API.
    template<class Read> Result editNativeByte(unsigned ordinal,double plain,const Read& read,Journal& writes)noexcept {
        if(!std::isfinite(plain)||plain<0||plain>127||plain!=std::floor(plain))return {Status::invalidInput};
        return editByte(ordinal,unsigned(plain),read,writes);
    }
    template<class Read> Result editNativeParameter(std::string_view stableId,double plain,
                const Read& read,Journal& writes)noexcept {
        const auto* binding=parameterBinding(stableId);if(!binding)return {Status::unsupportedReceiver};
        const auto byte=parameterByte(*binding,plain);if(!byte)return {Status::invalidInput};
        return editByte(binding->ordinal,*byte,read,writes);
    }
    template<class Read> Result primary(const Read& read,Journal& writes)noexcept {
        return transaction(read,writes,[](Owner& next,const auto& current){
            const auto mode=[&](unsigned owner){return current(Space::x,owner+0xb1);};
            return Result{Status::applied,next.runtime_.beginPrimaryOwned(mode)};});
    }
    template<class Read> Result noteOn(const Read& read,Journal& writes)noexcept {
        return transaction(read,writes,[](Owner& next,const auto&){return Result{Status::applied,next.runtime_.noteOn()};});
    }
    // P51AA9 is entered only after the actual caller selected this service.
    // Its sweep is unconditional here; ordinary noteOn() retains its prior
    // mode30000 convenience contract. Both use this same Runtime queue.
    template<class Read> Result noteOnCanonical(note_flush::Registers& registers,const Read& read,Journal& writes)noexcept {
        if(!initialized_)return {Status::uninitialized};
        if(registers.r1!=part_)return {Status::invalidInput};
        auto returned=registers;
        const auto result=transaction(read,writes,[&](Owner& next,const auto& current,Journal& pending){
            const auto adopt=[&](){
                for(unsigned i=0;i<112;++i){const auto value=current(Space::x,0x49951+i);if(!value||!next.runtime_.adoptQueueStore(0x49951+i,*value))return false;}
                const auto sequence=current(Space::y,0x481a1);return sequence&&next.runtime_.adoptSequenceWord(*sequence);
            };
            if(!adopt())return Result{Status::receiverRejected};
            const auto continuation=[&](note_flush::Registers& actual,unsigned descriptor,const auto&,Journal& local){
                // The wrapper kernel and callback dispatcher are nested atomic
                // transactions. Share the same provisional stores at the call.
                pending=local;if(!adopt())return false;
                ct::Status dispatched;
                if constexpr(CallbackContext<Receiver>::supported){
                    CallbackRegisters endpoint;endpoint.r1=actual.r1;endpoint.r4=actual.r4;
                    endpoint.r3=actual.r3;endpoint.r6=actual.r6;endpoint.m0=actual.m0;endpoint.m1=actual.m1;
                    endpoint.m4=actual.m4?std::optional<Word>(Word(dsp_lab::sign_extend(*actual.m4,24))):std::nullopt;
                    endpoint.m5=Word(dsp_lab::sign_extend(actual.m5,24));endpoint.m6=actual.m6;
                    next.callback_=&endpoint;
                    dispatched=next.runtime_.dispatchCanonicalWorking(actual.r1,descriptor,actual.y0);
                    next.callback_=nullptr;
                    actual.r1=endpoint.r1;actual.r4=endpoint.r4;actual.r3=endpoint.r3;actual.r6=endpoint.r6;
                    actual.m0=endpoint.m0;actual.m1=endpoint.m1;actual.m6=endpoint.m6;
                }else dispatched=next.runtime_.dispatchCanonicalWorking(actual.r1,descriptor,actual.y0);
                // No bank endpoint promises the actual scratch R2 return.
                actual.r2.reset();local=pending;return dispatched==ct::Status::applied;
            };
            if(note_flush::process(returned,current,pending,continuation)!=note_flush::Status::applied||!adopt())return Result{Status::receiverRejected};
            return Result{};
        });
        if(result)registers=returned;return result;
    }
    // Structural continuation for note_owner::Call. Only registers actually
    // produced by this wrapper are published; an unknown entryR2 stays absent.
    template<class Call,class Read>bool noteOnCanonicalCall(Call& call,const Read& read,Journal& writes)noexcept {
        if(call.entry!=0x51aa9||!call.context.m5||!wave_cache::word(*call.context.m5))return false;
        note_flush::Registers actual;actual.r1=call.part;actual.r4=call.partY;
        actual.y1=call.pitch;actual.y0=call.velocity;actual.m5=unsigned(*call.context.m5)&0xffffffu;
        if(call.context.m4){if(!wave_cache::word(*call.context.m4))return false;actual.m4=unsigned(*call.context.m4)&0xffffffu;}
        if constexpr(CallbackContext<Receiver>::supported){
            actual.r3=call.context.r3;actual.r6=call.context.r6;actual.m0=call.context.m0;
            actual.m1=call.context.m1;actual.m6=call.context.m6;
        }
        if(!noteOnCanonical(actual,read,writes))return false;
        call.part=actual.r1;call.partY=actual.r4;call.pitch=actual.y1;call.velocity=actual.y0;
        call.context.r5=Word(actual.r5);call.context.n5=Word(actual.n5);return true;
    }
    template<class Read> Result musical(ti2_control_smooth::MusicalClockWords clock,const Read& read,Journal& writes)noexcept {
        return transaction(read,writes,[&](Owner& next,const auto&){return Result{Status::applied,next.runtime_.musical(clock)};});
    }
    ct::Status elapse(unsigned frames)noexcept{return initialized_?runtime_.elapse(frames):ct::Status::missingMetadata;}
    std::optional<ti2_control_smooth::ReplayBank> replay(ti2_control_smooth::BlockLayout layout)const noexcept {
        return runtime_.replayOwned(layout);
    }
    template<class Read> Result replayNext(ti2_control_smooth::ReplayBank& bank,Word gate,
                                          const Read& read,Journal& writes,
                                          ti2_control_smooth::ReplayStep& step)noexcept {
        auto pending=bank;auto pendingStep=ti2_control_smooth::ReplayStep::unavailable;
        const auto result=transaction(read,writes,[&](Owner& next,const auto& current){
            const auto mode=[&](unsigned owner){return current(Space::x,owner+0xb1);};
            pendingStep=next.runtime_.replayNextOwned(pending,gate,mode);
            return Result{Status::applied,pendingStep==ti2_control_smooth::ReplayStep::unavailable?
                ct::Status::invalidLayout:ct::Status::applied};});
        if(result){bank=pending;step=pendingStep;}return result;
    }
    // Called only after the actual program/part allocator has published the
    // next part. Retained records keep their old owner identities and global
    // service epoch. Neither note admission nor rebuilding is fabricated here.
    template<class Read> Result selectPart(unsigned part,const VirusSingle& carrier,
                                          const Read& read,const Journal& writes)noexcept {
        if(!initialized_)return {Status::uninitialized};
        if(!validCarrier(carrier)||part<0x20040||part>0xbffff-0x291)return {Status::invalidCarrier};
        const auto current=[&](Space space,unsigned at){const auto v=writes.latest(wave_cache::key(space,at));return v?v:read(space,at);};
        const auto mode=current(Space::x,part+0xb1),countdown=current(Space::y,part+0x21a);
        std::optional<Word> expanded=0;
        if constexpr(RequiresExpanded<Receiver>::value)expanded=current(Space::y,2);
        const auto working=canonicalTIParameterView(carrier);ti2_control_smooth::Controller check(part);
        if(!mode||!countdown||!expanded||(RequiresExpanded<Receiver>::value&&(*expanded<0x20000||*expanded>0xbffff-0x3a))||
           !check.setMode(working.parameters[153])||check.modeWord()!=*mode)return {Status::invalidInput};
        auto next=*this;const auto status=next.runtime_.selectPart(part,working.parameters[153],*countdown);
        if(status!=ct::Status::applied)return {Status::runtimeRejected,status};
        next.part_=part;next.expanded_=unsigned(*expanded);next.carrier_=carrier;next.working_=working;*this=next;return {};
    }
    template<class Read> Result retirePart(unsigned part,const Read& read,Journal& writes)noexcept {
        return transaction(read,writes,[&](Owner& next,const auto&){return Result{Status::applied,next.runtime_.retirePart(part)};});
    }
    template<class Read> Result invalidatePartReceiver(unsigned part,unsigned ordinal,const Read& read,Journal& writes)noexcept {
        return transaction(read,writes,[&](Owner& next,const auto&){return Result{Status::applied,next.runtime_.invalidatePartReceiver(part,ordinal)};});
    }
private:
    template<class Read>bool dispatchWords(cr::ReceiverWord word,unsigned expanded,const Read& read,Journal& writes)const noexcept {
        if(word.hasOrdinal)return receiver_.receive(word,word.owner?word.owner:part_,expanded,read,writes);
        if constexpr(HasPerformanceDescriptors<Receiver>::value)return receiver_.receiveDescriptor(word.binding.descriptor,word.rawWord,word.owner?word.owner:part_,expanded,read,writes);
        return false;
    }
    template<class Read> std::optional<Word> partContext(const Read& read,const Journal& writes)const noexcept {
        if(!initialized_)return {};
        const auto staged=writes.latest(wave_cache::key(Space::y,part_+0x167));
        const auto word=staged?staged:read(Space::y,part_+0x167);
        return word&&wave_cache::word(*word)?word:std::nullopt;
    }
    static bool validCarrier(const VirusSingle& source)noexcept {
        if(source.parameterCount!=512||source.device>0x10||source.bank>127||source.program>127)return false;
        for(auto byte:source.parameters)if(byte>127)return false;return true;
    }
    static void accept(void* context,cr::ReceiverWord word)noexcept {
        auto& owner=*static_cast<Owner*>(context);if(owner.dispatch_)owner.dispatch_(owner.active_,owner,word);
    }
    template<class Read,class Operation> Result transaction(const Read& read,Journal& writes,Operation operation,
                unsigned authoredOrdinal=cr::count,Word authoredWord=0,unsigned authoredDescriptor=0)noexcept {
        if(!initialized_)return {Status::uninitialized};
        Owner next(*this);auto pending=writes;
        const auto store=[&](Space space,unsigned address,Word value)noexcept {
            const auto key=wave_cache::key(space,address);
            const auto previous=pending.latest(key);const auto current=previous?previous:read(space,address);
            return current&&(*current==value||pending.stage(key,value));
        };
        // P51A12 stores the incoming authored value BEFORE Smooth can replace
        // Y0 by an older current value. Callback CB4 observes this same bank.
        if(authoredDescriptor&&!store(Space::x,authoredDescriptor-1,authoredWord))return {Status::receiverRejected};
        if(authoredOrdinal<cr::count&&!store(Space::x,cr::valueBase+2*authoredOrdinal,authoredWord))return {Status::receiverRejected};
        struct Context {const Read& read;Journal& writes;bool valid=true;};
        Context context{read,pending};next.active_=&context;
        next.dispatch_=[](void* opaque,Owner& owner,cr::ReceiverWord word)noexcept {
            auto& context=*static_cast<Context*>(opaque);if(!context.valid)return;
            const auto current=[&](Space space,unsigned address)->std::optional<Word>{
                if(const auto value=context.writes.latest(wave_cache::key(space,address)))return value;
                return context.read(space,address);
            };
            // The scheduler has already stored its current record before the
            // callback. Publish that state before canonical P51ADD can read it.
            const auto stage=[&](unsigned address,Word value){const auto old=current(Space::x,address);return old&&(*old==value||context.writes.stage(address,value));};
            const auto& scheduler=owner.runtime_.ingress().scheduler();
            for(unsigned index=0;index<scheduler.records().size();++index){const auto& r=scheduler.records()[index];
                const std::array<Word,7> words{{r.active,r.sequence,r.owner,r.receiver,r.current,r.target,r.increment}};
                for(unsigned i=0;i<7;++i)if(!stage(0x49951+7*index+i,words[i])){context.valid=false;return;}
            }
            const auto sequence=current(Space::y,0x481a1);
            if(!sequence||(*sequence!=scheduler.sequence()&&!context.writes.stage(0x481a1,scheduler.sequence()))){context.valid=false;return;}
            const auto callbackBegin=context.writes.size();
            std::optional<Word> expanded=0;
            if constexpr(RequiresExpanded<Receiver>::value)expanded=current(Space::y,2);
            context.valid=expanded&&(!RequiresExpanded<Receiver>::value||(*expanded>=0x20000&&*expanded<=0xbffff-0x3a));
            if(context.valid){
                if constexpr(CallbackContext<Receiver>::supported){
                    if(owner.callback_){
                        if(word.hasOrdinal)context.valid=owner.receiver_.receive(word,*owner.callback_,unsigned(*expanded),current,context.writes);
                        else if constexpr(HasPerformanceDescriptors<Receiver>::value)context.valid=owner.receiver_.receiveDescriptor(word.binding.descriptor,word.rawWord,*owner.callback_,unsigned(*expanded),current,context.writes);
                        else context.valid=false;
                    }else context.valid=owner.dispatchWords(word,unsigned(*expanded),current,context.writes);
                }else context.valid=owner.dispatchWords(word,unsigned(*expanded),current,context.writes);
            }
            if(context.valid)for(auto i=callbackBegin;i<context.writes.size();++i){const auto* entry=context.writes.at(i);
                if(entry->address>=0x49951&&entry->address<0x49951+16*7)
                    if(!owner.runtime_.adoptQueueStore(entry->address,entry->value)){context.valid=false;return;}
            }
        };
        const auto current=[&](Space space,unsigned at){const auto v=pending.latest(wave_cache::key(space,at));return v?v:read(space,at);};
        auto result=[&](){
            if constexpr(std::is_invocable_v<Operation,Owner&,decltype(current),Journal&>)return operation(next,current,pending);
            else return operation(next,current);
        }();next.active_=nullptr;next.dispatch_=nullptr;
        if(result.runtime!=ct::Status::applied){result.status=result.runtime==ct::Status::unboundReceiver?
            Status::unsupportedReceiver:Status::runtimeRejected;return result;}
        if(!context.valid)return {Status::receiverRejected};
        if(result.status!=Status::applied)return result;
        // P51AFC and P51A8B own these actual PART words. The external X/Y
        // aliases are addressed through their distinct consecutive segments.
        const auto& scheduler=next.runtime_.ingress().scheduler();
        if(!store(Space::x,part_+0xb1,scheduler.modeWord())||
           !store(Space::y,part_+0x21a,scheduler.countdown())||
           !store(Space::y,0x481a1,scheduler.sequence()))return {Status::receiverRejected};
        // The global16-record bank is shared by retained parts. Publishing it
        // alongside the callbacks keeps later canonical readers on that same
        // queue, rather than a second per-program snapshot.
        for(unsigned index=0;index<scheduler.records().size();++index){const auto& r=scheduler.records()[index];
            const std::array<Word,7> words{{r.active,r.sequence,r.owner,r.receiver,r.current,r.target,r.increment}};
            for(unsigned i=0;i<words.size();++i)if(!store(Space::x,0x49951+7*index+i,words[i]))return {Status::receiverRejected};
        }
        *this=next;writes=pending;return result;
    }
    ct::Runtime runtime_;
    Receiver receiver_{};
    VirusSingle carrier_{},working_{};
    unsigned part_=0,expanded_=0;
    bool initialized_=false;
    CallbackRegisters* callback_=nullptr;
    void* active_=nullptr;
    void(*dispatch_)(void*,Owner&,cr::ReceiverWord)noexcept=nullptr;
};
} // namespace virion::ti2::live_controls
