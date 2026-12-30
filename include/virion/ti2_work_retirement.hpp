#pragma once
#include "ti2_voice_admission.hpp"
#include "ti2_program_owners.hpp"
#include "ti2_resource_completion.hpp"
#include <dsp_lab/runtime_integer.hpp>
#include <utility>

namespace virion::ti2::work_retirement {
using voice_work::Word;
using Address=std::uint32_t;
inline Address address(Word w)noexcept{return Address(w)&0xffffffu;}
inline Word pointer(Address a)noexcept{return voice_work::word24(a);}
inline bool word(Word w)noexcept{return w>=-8388608&&w<=8388607;}
// Native capacity and generation are storage guards, not original allocator
// policy. Every identity/link below is an actual original DSP address.
struct Handle {Address identity=0;std::uint64_t generation=0;};
struct Program {
    Address identity=0;
    std::array<Word,0x3f> x{}; // original X1F38..1F76 context
};
struct PhysicalPart {
    Address identity=0,program126=0;
    Word active118=0,gateD=0;
};
struct ResourceBlock {Address identity=0,next=0;Word length=0;};
enum class Status {applied,unchanged,invalidState,missingIdentity,staleHandle,
    unsupportedResourceCompletion,unsupportedResourceDma};
struct Result {Status status=Status::invalidState;Address identity=0;bool retired=false;};
struct PromotionInputs {
    Word load=0,epoch=0,governor=0,rebuilding=0,background=0,target=0;
    Word coefficient548D5=0;
};
// P54714 pressure test has no admission program/load/pending early gates.
inline std::optional<bool> promotionAllowed(const voice_admission::Budget& b)noexcept {
    if(!voice_admission::valid(b))return std::nullopt;
    const auto combined=std::int64_t(b.busy)*8+std::min<Word>(b.cost,0x2a0000);
    const auto half=voice_admission::asr(combined,1);
    auto burden=combined*2+half*4;
    if(std::int64_t(b.rebuilding)+(b.governor<0x300000?0x300000:0))burden+=half*4;
    auto available=std::max<std::int64_t>(std::int64_t(b.load)-b.background,b.target)-0x400000;
    if(available>0)available*=2;
    available+=0x400000;
    return (available+b.extra)*4+burden+std::int64_t(b.cost)*b.retired<std::int64_t(0x7f0000)*4;
}
// P54744..54762, including the actual TWO original Y4A/Y4B shared random
// stores when a request is overdue. No native random source or time is used.
struct PromotionRing {Word ring=0,random4A=0,random4B=0;};
inline std::optional<PromotionRing> promotionRing(Word timestamp,Word epoch,
        Word base,Word original4A,Word original4B)noexcept {
    if(!word(timestamp)||!word(epoch)||!word(original4A)||!word(original4B)||base<0||base>=1536)return std::nullopt;
    PromotionRing r{0,original4A,original4B};
    std::int64_t numerator=voice_work::word24(std::int64_t(timestamp)-epoch),denominator=1024;
    if(numerator<0) {
        const auto sum=std::int64_t(original4A)+original4B;
        r.random4A=voice_work::word24(sum);
        r.random4B=voice_work::word24(sum+voice_admission::asr(original4B,1));
        numerator=sum<0?-sum:sum;denominator=0x40000;
    }
    if(numerator>1536*denominator)numerator=0;
    numerator+=std::int64_t(base)*denominator;
    if(numerator>=1536*denominator)numerator-=1536*denominator;
    r.ring=owners::limit(numerator/denominator);return r;
}
inline Word graphCost(Word previous,Word cost,Word coefficient)noexcept {
    const auto accumulator=std::int64_t(previous)*0x1000000+std::int64_t(cost)*0x200000+
        2*voice_admission::asr(cost,3)*coefficient;
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>({accumulator,accumulator})[0];
}
template<std::size_t WorkCapacity,std::size_t ProgramCapacity,
         std::size_t PartCapacity,std::size_t ResourceCapacity> class Owner final {
public:
    struct Entry {
        Address identity=0;std::uint64_t generation=0;bool occupied=false;
        voice_work::Saved saved{};
    };
    struct State {
        std::array<Entry,WorkCapacity> works{};
        std::array<Program,ProgramCapacity> programs{};
        std::array<PhysicalPart,PartCapacity> parts{};
        std::array<ResourceBlock,ResourceCapacity> resources{};
        voice_work::PhysicalPool physical{};
        voice_admission::PhysicalScan scan{};
        Word count5412E=0,pending54141=0,fading54142=0,mode5413C=0;
        Address head54134=0,activeWork54135=0,selected54132=0,loaded54133=0;
        Word programWord54136=0;
        Word reconstruct548D9=0,retired548DA=0,busy548D8=0,extra548DB=0;
        Address resourceHead53B09=0,resourceTail53B0A=0;
        Address resourceBusy53B0B=0,resourceCursor53B0C=0;
        resource_completion::State resourceManager;
        Word y16=0,y17=0,random4A=0,random4B=0;
        voice_work::Saved loadedWork{};
    };
    explicit Owner(State original):state_(std::move(original)) {}
    const State& state()const noexcept{return state_;}
    // Supply complete original snapshots while rendering is stopped. No
    // guessed physical source, allocator seed or original boot state is made.
    State& originalStateForSetup()noexcept{return state_;}
    // Publish real resource call-site cells; this never configures a missing
    // allocator or invents a DMA completion event.
    bool publishResourceContext(Address originalR3,Word sourceY4D)noexcept {
        if(originalR3>0xffffff||!word(sourceY4D))return false;
        state_.resourceManager.originalR3=originalR3;
        state_.resourceManager.sourceY4D=sourceY4D;return true;
    }
    resource_completion::Status serviceResources()noexcept {
        auto next=state_;const auto result=resource_completion::service(next);
        if(result==resource_completion::Status::applied)state_=next;return result;
    }
    resource_completion::Status completeResourceDma(resource_completion::DmaToken event)noexcept {
        auto next=state_;const auto result=resource_completion::complete(next,event);
        if(result==resource_completion::Status::applied)state_=next;return result;
    }
    resource_completion::Allocation allocateResource(Word payloadCount,Word originalChain)noexcept {
        auto next=state_;const auto result=resource_completion::allocate(next,payloadCount,originalChain);
        if(result.status==resource_completion::Status::applied)state_=next;return result;
    }
    std::optional<resource_completion::DmaToken> resourceDmaToken()const noexcept {
        return state_.resourceManager.dma.token();
    }
    std::optional<Handle> handle(Address identity)const noexcept {
        const auto* e=findWork(state_,identity);if(!e)return std::nullopt;
        return Handle{identity,e->generation};
    }
    Result retire(Handle h)noexcept {
        auto next=state_;auto* e=checked(next,h);
        if(!e)return {hasIdentity(state_,h.identity)?Status::staleHandle:Status::missingIdentity};
        auto* p=program(next,address(e->saved.at(0x1f77)));if(!p)return {Status::missingIdentity};
        select(next,*p);next.loaded54133=p->identity;next.activeWork54135=e->identity;
        next.loadedWork=e->saved;
        const auto status=retireLoaded(next,*e,*p);
        if(status==Status::applied){state_=next;return {status,h.identity,true};}
        return {status,h.identity};
    }
    // P54453..54456 uses the original signed activity and original X543CE
    // threshold BEFORE the next graph visit. Native silence is not consulted.
    Result retireInVisit(Handle h,Word originalThreshold)noexcept {
        if(!word(originalThreshold))return {Status::invalidState,h.identity};
        const auto* e=findWork(state_,h.identity);
        if(!e||e->generation!=h.generation)return {Status::staleHandle,h.identity};
        if(!voice_admission::retiresInVisit(e->saved.at(0x1f87),originalThreshold))return {Status::unchanged,h.identity};
        return retire(h);
    }
    // P54546, including optional P55FF7 and full immediate P54579/P5457D.
    Result steal(Handle h)noexcept {
        auto next=state_;auto* e=checked(next,h);
        if(!e)return {hasIdentity(state_,h.identity)?Status::staleHandle:Status::missingIdentity};
        auto* p=program(next,address(e->saved.at(0x1f77)));if(!p)return {Status::missingIdentity};
        select(next,*p);
        if(e->saved.at(0x1f7e)==0x10000){state_=next;return {Status::unchanged,h.identity};}
        const auto prior=e->saved.at(0x1f7e);
        // ASR3 retains its fraction until the final saturated accumulator store.
        next.reconstruct548D9=dsp_lab::runtime::floorShiftClampI64x2<3,24>(
            {std::int64_t(state_.reconstruct548D9)*8+p->x[0x23],std::int64_t(state_.reconstruct548D9)*8+p->x[0x23]})[0];
        if(prior>0x20000)p->x[4]=owners::limit(std::int64_t(p->x[4])-next.y16);
        p->x[5]=owners::limit(std::int64_t(p->x[5])-1);
        next.fading54142=owners::limit(std::int64_t(next.fading54142)+1);
        e->saved.at(0x1f84)=owners::limit(std::int64_t(e->saved.at(0x1f84))+0x10000);
        e->saved.at(0x1f7e)=0x10000;
        const auto previous=e->saved.at(0x1f7f);
        const bool immediate=previous>=0x50000;
        if(previous==0x50000) {
            const auto difference=std::int64_t(p->x[8])-0x10000;
            // The conditional ALU omits .u: it preserves the preceding
            // CMP flags. BGE observes previous>=5, not this subtraction.
            p->x[8]=owners::limit(difference);
        }
        Status status=Status::applied;
        if(immediate) {
            next.loaded54133=p->identity;next.activeWork54135=e->identity;next.loadedWork=e->saved;
            status=retireLoaded(next,*e,*p);
        } else {
            const auto* loaded=program(next,next.loaded54133);if(!loaded)return {Status::missingIdentity,h.identity};
            if(loaded->x[2]>=0x100000)status=markPhysical(next,*e);
        }
        if(status!=Status::applied)return {status,h.identity};
        state_=next;return {Status::applied,h.identity,immediate};
    }
    // Real P544EE selection followed by the above state mutation, preserving
    // actual global-chain order. A missing candidate is an observed null.
    std::optional<bool> stealOne()noexcept {
        auto scan=state_;
        scan.loadedWork.at(0x1f7d)=pointer(scan.head54134);
        std::array<voice_admission::Candidate,WorkCapacity> candidates{};
        std::size_t count=0;Address current=scan.head54134;bool activityOnly=false;
        while(current) {
            if(count==WorkCapacity)return std::nullopt;
            const auto* e=findWork(scan,current);if(!e)return std::nullopt;
            const auto* p=program(scan,address(e->saved.at(0x1f77)));if(!p)return std::nullopt;
            const auto status=e->saved.at(0x1f7e),activity=e->saved.at(0x1f87);
            candidates[count++]={pointer(current),status,activity,p->x[0xa]};
            if(status!=0x10000&&!activityOnly) {
                if(activity>0&&activity<0x100000)activityOnly=true;
                else select(scan,*p); // P113 is an observable scan side effect.
            }
            current=address(e->saved.at(0x1f7d));
        }
        const auto chosen=voice_admission::selectSteal(candidates.data(),count,scan.y17);
        if(!chosen){state_=scan;return false;}
        Owner selected(std::move(scan));const auto h=selected.handle(address(*chosen));if(!h)return std::nullopt;
        const auto done=selected.steal(*h);
        if(done.status!=Status::applied&&done.status!=Status::unchanged)return std::nullopt;
        state_=selected.state_;return true;
    }
    // P547BD. This is actual list removal, not an event asking another owner
    // to manufacture retirement or a FIFO policy.
    Status removePending(Handle h)noexcept {
        auto next=state_;auto* e=checked(next,h);if(!e)return Status::staleHandle;
        if(e->saved.at(0x1f7f)!=0x70000)return Status::invalidState;
        auto* p=program(next,address(e->saved.at(0x1f77)));if(!p)return Status::missingIdentity;
        const auto done=removePending(next,e->saved,*p);if(done==Status::applied)state_=next;return done;
    }
    // P5473E..54764 promotes the actual pending HEAD once admitted by the
    // exact pressure test. All list/cost/ring/previous words are updated here.
    Result promoteHead(Address programIdentity,const PromotionInputs& in)noexcept {
        if(!word(in.coefficient548D5))return {Status::invalidState};
        auto next=state_;auto* p=program(next,programIdentity);if(!p)return {Status::missingIdentity};
        const auto id=address(p->x[0xf]);if(!id)return {Status::unchanged};
        auto* e=findWork(next,id);if(!e)return {Status::missingIdentity};
        voice_admission::Budget b;b.load=in.load;b.epoch=in.epoch;b.governor=in.governor;
        b.rebuilding=in.rebuilding;b.background=in.background;b.target=in.target;
        b.busy=next.busy548D8;b.extra=next.extra548DB;b.cost=p->x[0x23];b.retired=next.fading54142;
        const auto allowed=promotionAllowed(b);if(!allowed)return {Status::invalidState,id};
        if(!*allowed)return {Status::unchanged,id};
        const auto ring=promotionRing(e->saved.at(0x1f89),in.epoch,p->x[0x1a],next.random4A,next.random4B);
        if(!ring)return {Status::invalidState,id};
        select(next,*p);next.loaded54133=p->identity;next.activeWork54135=id;next.loadedWork=e->saved;
        auto done=removePending(next,next.loadedWork,*p);if(done!=Status::applied)return {done,id};
        next.loadedWork.at(0x1f89)=ring->ring;next.random4A=ring->random4A;next.random4B=ring->random4B;
        next.busy548D8=graphCost(next.busy548D8,p->x[0x23],in.coefficient548D5);
        next.loadedWork.at(0x1f7f)=0x50000;
        p->x[6]=owners::limit(std::int64_t(p->x[6])+1);
        p->x[8]=owners::limit(std::int64_t(p->x[8])+0x10000);
        done=insertActive(next,next.loadedWork,*p,id);if(done!=Status::applied)return {done,id};
        e->saved=next.loadedWork;state_=next;return {Status::applied,id};
    }
    // P54765..54769 repeats against the NEW pending head and updated busy
    // accounting. It stops on an original pressure rejection or empty chain.
    std::optional<std::size_t> promoteReady(Address programIdentity,const PromotionInputs& in)noexcept {
        std::size_t count=0;
        for(std::size_t attempts=0;attempts<=WorkCapacity;++attempts) {
            const auto done=promoteHead(programIdentity,in);
            if(done.status==Status::unchanged)return count;
            if(done.status!=Status::applied)return std::nullopt;
            ++count;
        }
        return std::nullopt; // invalid cyclic native binding, never spin
    }
private:
    static bool hasIdentity(const State& s,Address id)noexcept {for(const auto& e:s.works)if(e.identity==id)return true;return false;}
    static Entry* findWork(State& s,Address id)noexcept {for(auto& e:s.works)if(e.occupied&&e.identity==id)return &e;return nullptr;}
    static const Entry* findWork(const State& s,Address id)noexcept {for(const auto& e:s.works)if(e.occupied&&e.identity==id)return &e;return nullptr;}
    static Entry* checked(State& s,Handle h)noexcept {auto* e=findWork(s,h.identity);return e&&e->generation==h.generation?e:nullptr;}
    static Program* program(State& s,Address id)noexcept {if(id==0x1f38)id=s.loaded54133;for(auto& p:s.programs)if(id&&p.identity==id)return &p;return nullptr;}
    static const Program* program(const State& s,Address id)noexcept {if(id==0x1f38)id=s.loaded54133;for(const auto& p:s.programs)if(id&&p.identity==id)return &p;return nullptr;}
    static PhysicalPart* part(State& s,Address id)noexcept {for(auto& p:s.parts)if(id&&p.identity==id)return &p;return nullptr;}
    static ResourceBlock* resource(State& s,Address id)noexcept {for(auto& b:s.resources)if(id&&b.identity==id)return &b;return nullptr;}
    static void select(State& s,const Program& p)noexcept {s.selected54132=p.identity;}
    static std::optional<std::size_t> physicalIndex(Address id)noexcept {
        if(id<0x50||(id-0x50)%0x32)return std::nullopt;
        const auto i=(id-0x50)/0x32;if(i>=55)return std::nullopt;return i;
    }
    static Status markPhysical(State& s,const Entry& e)noexcept {
        const auto i=physicalIndex(address(e.saved.at(0x1f8b)));if(!i)return Status::missingIdentity;
        s.physical.voices[*i].state=-0x30000;return Status::applied;
    }
    static Status freePhysical(State& s,const Entry& e,const Program& executing)noexcept {
        const auto index=physicalIndex(address(e.saved.at(0x1f8b)));if(!index)return Status::missingIdentity;
        auto& voice=s.physical.voices[*index];auto* p=part(s,address(voice.part));if(!p)return Status::missingIdentity;
        if(!part(s,address(executing.x[0x3e])))return Status::missingIdentity;
        if(voice.pair) {
            const auto peer=physicalIndex(address(voice.pair));if(!peer)return Status::missingIdentity;
            s.physical.voices[*peer].pair=0;s.physical.voices[*peer].spread=0;
        }
        voice.pair=voice.spread=0;
        if(voice_work::PhysicalPool::address(*index)==s.scan.lastAddress) {
            if(s.scan.count<1||s.scan.count>55)return Status::invalidState;
            auto scan=*index;auto count=s.scan.count;
            while(count>1) {
                --count;
                if(scan==0)return Status::invalidState;
                --scan;
                if(s.physical.voices[scan].state!=voice_work::freeState)break;
            }
            s.scan.lastAddress=voice_work::PhysicalPool::address(scan);s.scan.count=count;
        }
        const auto prior=voice.state;voice.part=voice.state=voice_work::freeState;
        if(prior> -0x30000) {
            p->active118=owners::limit(std::int64_t(p->active118)-0x10000);
            if(!p->active118)p->gateD=std::max<Word>(p->gateD,0);
        }
        if(p->program126) {
            auto* restored=program(s,p->program126);if(!restored)return Status::missingIdentity;
            select(s,*restored);s.programWord54136=restored->x[2];
        } // P24C null program returns without changing X54132.
        return Status::applied;
    }
    static Status removePending(State& s,const voice_work::Saved& saved,Program& p)noexcept {
        const auto before=address(saved.at(0x1f7a)),after=address(saved.at(0x1f7b));
        if(before) {auto* e=findWork(s,before);if(!e)return Status::missingIdentity;e->saved.at(0x1f7b)=pointer(after);}
        else p.x[0xf]=pointer(after);
        if(after) {auto* e=findWork(s,after);if(!e)return Status::missingIdentity;e->saved.at(0x1f7a)=pointer(before);}
        else p.x[0xe]=pointer(before);
        s.pending54141=owners::limit(std::int64_t(s.pending54141)-1);return Status::applied;
    }
    static Status insertActive(State& s,voice_work::Saved& saved,Program& p,Address id)noexcept {
        const auto old=address(p.x[0xc]);
        if(old) {
            auto* anchor=findWork(s,old);if(!anchor)return Status::missingIdentity;
            const auto before=address(anchor->saved.at(0x1f7a));auto* previous=findWork(s,before);if(!previous)return Status::missingIdentity;
            saved.at(0x1f7a)=pointer(before);saved.at(0x1f7b)=pointer(old);
            previous->saved.at(0x1f7b)=pointer(id);anchor->saved.at(0x1f7a)=pointer(id);
        } else saved.at(0x1f7a)=saved.at(0x1f7b)=pointer(id);
        p.x[0xc]=pointer(id);return Status::applied;
    }
    static Status deferResources(State& s,Word& chain)noexcept {
        if(s.resourceManager.configured) {
            const auto result=resource_completion::defer(s,chain,0x1f8a);
            if(result==resource_completion::Status::applied)return Status::applied;
            if(result==resource_completion::Status::missingIdentity)return Status::missingIdentity;
            return Status::invalidState;
        }

        // Actual P53C24 returns immediately only for no queue or a head equal
        // to its in-flight block. Native allocator/DMA completion is separate.
        if(s.resourceHead53B09&&s.resourceHead53B09!=s.resourceBusy53B0B)return Status::unsupportedResourceCompletion;
        const auto head=address(chain);if(!head){chain=0;return Status::applied;}
        auto current=head;Address last=0;
        for(std::size_t n=0;current;++n) {
            if(n==ResourceCapacity)return Status::invalidState;
            auto* b=resource(s,current);if(!b||b->length<1)return Status::missingIdentity;
            if(!s.resourceTail53B0A&&b->length>=3)return Status::unsupportedResourceDma;
            last=current;current=b->next;
        }
        if(s.resourceTail53B0A) {
            auto* tail=resource(s,s.resourceTail53B0A);if(!tail)return Status::missingIdentity;
            tail->next=head;if(!s.resourceCursor53B0C)s.resourceCursor53B0C=head;
        } else {s.resourceHead53B09=head;s.resourceBusy53B0B=0;}
        s.resourceTail53B0A=last;chain=0;return Status::applied;
    }
    static Status retireLoaded(State& s,Entry& e,Program& p)noexcept {
        auto& saved=s.loadedWork;const auto current=saved.at(0x1f7e);
        s.count5412E=owners::limit(std::int64_t(s.count5412E)-1);
        if(current==0x10000)s.fading54142=owners::limit(std::int64_t(s.fading54142)-s.y16);
        else {
            if(current>0x20000)p.x[4]=owners::limit(std::int64_t(p.x[4])-s.y16);
            const auto acc=std::int64_t(s.retired548DA)*8+p.x[0x23];
            s.retired548DA=dsp_lab::runtime::floorShiftClampI64x2<3,24>({acc,acc})[0];
            p.x[5]=owners::limit(std::int64_t(p.x[5])-1);
        }
        if(p.x[2]>=0x100000) {const auto result=freePhysical(s,e,p);if(result!=Status::applied)return result;}
        const auto before=address(saved.at(0x1f78)),after=address(saved.at(0x1f79));
        if(before){auto* w=findWork(s,before);if(!w)return Status::missingIdentity;w->saved.at(0x1f79)=pointer(after);}else p.x[0xb]=pointer(after);
        if(after){auto* w=findWork(s,after);if(!w)return Status::missingIdentity;w->saved.at(0x1f78)=pointer(before);}
        const auto globalBefore=address(saved.at(0x1f7c)),globalAfter=address(saved.at(0x1f7d));
        if(globalBefore){auto* w=findWork(s,globalBefore);if(!w)return Status::missingIdentity;w->saved.at(0x1f7d)=pointer(globalAfter);}else s.head54134=globalAfter;
        if(globalAfter){auto* w=findWork(s,globalAfter);if(!w)return Status::missingIdentity;w->saved.at(0x1f7c)=pointer(globalBefore);}
        if(!s.count5412E)s.mode5413C=0;
        if(saved.at(0x1f7f)==0x70000) {const auto result=removePending(s,saved,p);if(result!=Status::applied)return result;}
        else {
            p.x[6]=owners::limit(std::int64_t(p.x[6])-1);
            const auto previous=address(saved.at(0x1f7a)),next=address(saved.at(0x1f7b));
            if(previous==e.identity){p.x[7]=0;p.x[0xc]=0;}
            else {
                auto* a=findWork(s,previous);auto* b=findWork(s,next);if(!a||!b)return Status::missingIdentity;
                b->saved.at(0x1f7a)=pointer(previous);a->saved.at(0x1f7b)=pointer(next);
                if(address(p.x[0xc])==e.identity)p.x[0xc]=pointer(next);
            }
        }
        auto& resourceHead=saved.at(0x1f8a);const auto status=deferResources(s,resourceHead);
        if(status!=Status::applied)return status;
        e.occupied=false;return Status::applied;
    }
    State state_;
};
} // namespace virion::ti2::work_retirement
