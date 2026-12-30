#pragma once
#include "ti2_arpeggiator.hpp"
#include "ti2_phase_history.hpp"
#include "ti2_voice_admission.hpp"
#include "ti2_linked_allocation.hpp"
#include "ti2_canonical_resources.hpp"
#include "ti2_program_frame.hpp"
#include "ti2_physical_note_control.hpp"
#include "ti2_canonical_source_init.hpp"
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/runtime_addressing.hpp>

namespace virion::ti2::note_owner {
using arpeggiator::Word;using arpeggiator::I;using arpeggiator::Space;
using arpeggiator::Journal;using arpeggiator::Request;using arpeggiator::Endpoint;
using arpeggiator::bits;using arpeggiator::store;using arpeggiator::transfer;
enum class Status {applied,missingWord,invalidInput,capacity,ownerRejected,invalidSequence};
// These are executing original calls, with their actual physical identities.
// A nested owner must stage into the supplied provisional journal and return
// false when its complete branch is unavailable. It must never publish here.
struct Call {unsigned entry=0,part=0,partY=0,physical=0,program=0;
    Word pitch=0,velocity=0,control=0;arpeggiator::Context context{};};
struct Reject {template<class Read>bool operator()(const Call&,const Read&,Journal&)const noexcept{return false;}};
using Context=arpeggiator::Context;
// A value-owned pending resource manager accompanies the canonical word
// journal. The heap is the actual canonical owner's stable borrowed aperture;
// copy/reset of that owner must rebind it through its maintained resource API.
// Sources must likewise be an allocation-free value policy for actual leaves.
template<class Sources>struct Dependencies {
    Sources sources;
    resource_completion::State resourceManager;
    template<class Read>wave_cache::Status synchronize(const Read& read,const Journal& journal)noexcept {
        return resourceManager.configured?canonical_resources::forwardManager(read,journal,resourceManager):wave_cache::Status::applied;
    }
    template<class Read>bool operator()(Call& invocation,const Read& read,Journal& journal)noexcept {
        if(invocation.entry!=0x53beb&&invocation.entry!=0x53bdc)return sources(invocation,read,journal);
        if(!invocation.context.r3)return false;
        auto manager=resourceManager;
        if(canonical_resources::forwardManager(read,journal,manager)!=wave_cache::Status::applied)return false;
        wave_cache::Plan plan;
        canonical_resources::FreeRegisters registers;
        const auto status=invocation.entry==0x53beb?
            canonical_resources::stageDeferChain(read,manager,bits(invocation.control),bits(*invocation.context.r3),journal,plan):
            canonical_resources::stageReleaseRange(read,manager,bits(invocation.pitch),invocation.velocity,bits(*invocation.context.r3),journal,plan,registers);
        if(status!=wave_cache::Status::applied)return false;
        Journal pending;
        for(std::size_t i=0;i<plan.writes.size();++i){const auto* entry=plan.writes.at(i);if(!entry||!pending.stage(entry->address,entry->value))return false;}
        journal=pending;resourceManager=plan.manager;
        if(invocation.entry==0x53bdc){invocation.pitch=registers.y1;invocation.velocity=registers.y0;invocation.context.r3=Word(registers.r3);invocation.context.r6=Word(registers.r6);}
        return true;
    }
};
template<class Read,class Nested> class Machine final {
public:
    Machine(const Read& read,Nested& nested,Journal& journal,Request request,Context context={})noexcept:
        original_(read),nested_(nested),writes_(journal),context_(context),part_(request.part),partY_(request.partY),pitch_(request.pitch),velocity_(request.velocity){}
    Status status=Status::applied;
    Context context()const noexcept{return context_;}
    unsigned programRegister()const noexcept{return program_;}
    arpeggiator::Registers registers()const noexcept{return {part_,partY_,pitch_,velocity_,context_};}
    Word get(Space s,unsigned at)noexcept {
        if(status!=Status::applied)return 0;
        if(at>0xbffff){status=Status::invalidInput;return 0;}
        auto value=writes_.latest(wave_cache::key(s,at));if(!value)value=original_(s,at);
        if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
    }
    void put(Space s,unsigned at,I value)noexcept {
        if(status!=Status::applied)return;
        if(at>0xbffff){status=Status::invalidInput;return;}
        if(!writes_.stage(wave_cache::key(s,at),store(value)))status=Status::capacity;
    }
    Word x(unsigned at)noexcept{return get(Space::x,at);}Word y(unsigned at)noexcept{return get(Space::y,at);}
    void sx(unsigned at,I v)noexcept{put(Space::x,at,v);}void sy(unsigned at,I v)noexcept{put(Space::y,at,v);}
    Word px(unsigned off)noexcept{return x(part_+off);}Word py(unsigned off)noexcept{return y(partY_+off);}
    unsigned physical=0;
    bool call(unsigned entry,Word control=0)noexcept {
        if(status!=Status::applied)return false;
        const auto read=[&](Space s,unsigned at)->std::optional<Word>{const auto value=get(s,at);if(status!=Status::applied)return {};return value;};
        Call invocation{entry,part_,partY_,physical,program_,pitch_,velocity_,control,context_};
        const bool accepted=entry==0x56119?canonical_source_init::ClockOwner{}(invocation,read,writes_):nested_(invocation,read,writes_);
        if(!accepted){if(status==Status::applied)status=Status::ownerRejected;}
        else {
            if(entry==0x51aa9){
                // P51AC9..51ACB restore the actual mutable X0 part after CB4.
                // A structural callback may have replaced that part identity.
                if(invocation.part>0xbffff||invocation.partY>0xbffff){status=Status::invalidInput;return false;}
                if(invocation.part>=0x4000){
                    if(invocation.context.m4){
                        const auto expected=dsp_lab::runtime::advanceDsp56300Address24(invocation.part,0x169,bits(*invocation.context.m4),dsp_lab::runtime::AddressDirection::add);
                        if(!expected||invocation.partY!=*expected){status=Status::invalidInput;return false;}
                    }else if(invocation.part!=part_||invocation.partY!=partY_){status=Status::missingWord;return false;}
                }else if(invocation.partY!=invocation.part){status=Status::invalidInput;return false;}
                part_=invocation.part;partY_=invocation.partY;
            }
            context_=invocation.context;pitch_=invocation.pitch;velocity_=invocation.velocity;if(entry==0x56119)program_=invocation.program;
        }
        return status==Status::applied;
    }
    unsigned mappedY(unsigned at)const noexcept{return at+(at>=0x4000?0x169u:0u);}
    unsigned count()noexcept {const auto n=x(0x49236);if(status!=Status::applied)return 0;if(n<1||n>55){status=Status::invalidSequence;return 0;}return unsigned(n);}
    bool validPhysical(unsigned at)noexcept {if(at<0x50||(at-0x50)%0x32||(at-0x50)/0x32>=55){status=Status::invalidSequence;return false;}return true;}
    // P113/P24C: selected and loaded descriptors are distinct identities.
    unsigned select(unsigned identity)noexcept {
        if(status!=Status::applied)return 0;program_context::Selection selected;
        const auto result=program_context::select113(identity,original_,writes_,selected);
        if(result!=program_context::Status::applied){selectionFailure(result);return 0;}
        program_=selected.r1;return selected.selectedDescriptor.value_or(0);
    }
    void selectPart()noexcept {
        if(status!=Status::applied)return;program_context::Selection selected;
        const auto result=program_context::select24C(part_,original_,writes_,selected);
        if(result!=program_context::Status::applied){selectionFailure(result);return;}program_=selected.r1;
    }
    void selectionFailure(program_context::Status result)noexcept {status=result==program_context::Status::capacity?Status::capacity:
        result==program_context::Status::invalidAddress?Status::invalidInput:Status::missingWord;}
    void restorePart()noexcept {part_=bits(x(program_+0x3e));partY_=mappedY(part_);sx(0,part_);sy(0,partY_);}
    unsigned allocate(Word count,unsigned chain)noexcept {
        if(status!=Status::applied)return 0;
        context_.r6=Word(chain);
        const auto read=[&](unsigned at)->std::optional<Word>{const auto value=x(at);if(status!=Status::applied)return {};return value;};
        const auto writable=[](unsigned at)noexcept{return at<=0xbffff;};
        const auto result=canonical_startup::allocateLinked(count,chain,read,writable,writes_);
        if(!result&&status==Status::applied)status=Status::ownerRejected;return result?bits(*result):0;
    }
    unsigned allocateRaw(Word count)noexcept {
        if(status!=Status::applied)return 0;
        const auto read=[&](unsigned at)->std::optional<Word>{const auto value=x(at);if(status!=Status::applied)return {};return value;};
        const auto writable=[](unsigned at)noexcept{return at<=0xbffff;};
        const auto result=canonical_startup::allocateRaw(count,read,writable,writes_);
        if(!result&&status==Status::applied)status=Status::ownerRejected;return result?bits(*result):0;
    }
    void copy(unsigned from,unsigned to,unsigned length)noexcept {
        if(length>8192){status=Status::invalidSequence;return;}
        for(unsigned i=0;i<length&&status==Status::applied;++i)sx(to+i,x(from+i));
    }
    // P54342/P5430B save and load the actual detached program descriptor and
    // its exact generated part data. X54132 selection alone never swaps banks.
    void loadProgram(unsigned target)noexcept {
        if(status!=Status::applied)return;unsigned actual=0;
        const auto result=program_frame::load(target,original_,writes_,actual);
        if(result!=program_context::Status::applied){selectionFailure(result);return;}program_=actual;
    }
    void saveWork()noexcept {copy(0x1f77,bits(x(0x54135)),0x15);}
    void insertActive()noexcept {
        const auto work=x(0x54135);const unsigned anchor=bits(x(0x1f44));
        if(anchor){const unsigned previous=bits(x(anchor+3));sx(0x1f7b,anchor);sx(0x1f7a,previous);sx(anchor+3,work);sx(previous+4,work);}
        else {sx(0x1f7b,work);sx(0x1f7a,work);}sx(0x1f44,work);
    }
    void admission()noexcept {
        voice_admission::Budget b;b.programState=x(0x1f3b);b.load=x(0x55248);b.timestamp=x(0x54145);b.epoch=x(0x55865);b.span=y(0x2a);
        b.pending=x(0x54141);b.busy=x(0x548d8);b.cost=x(0x1f5b);b.governor=x(0x548d4);b.rebuilding=x(0x54144);
        b.retired=x(0x54142);b.background=x(0x545fc);b.target=x(0x548cf);b.extra=x(0x548db);b.baseRing=x(0x1f52);
        if(status!=Status::applied)return;const auto decision=voice_admission::decide(b);if(!decision){status=Status::invalidSequence;return;}
        if(decision->writesElapsed)sy(0x34,decision->elapsed);sx(0x1f89,decision->ring);
        if(decision->placement==voice_admission::Placement::pending){
            sx(0x1f7f,0x70000);sx(0x54141,transfer((I(b.pending)+1)*0x1000000));
            sx(0x548db,transfer((I(b.extra)+voice_admission::asr(b.cost,3))*0x1000000));
            const unsigned tail=bits(x(0x1f46));const auto work=x(0x54135);
            if(tail)sx(tail+4,work);else sx(0x1f47,work);sx(0x1f46,work);sx(0x1f7a,tail);saveWork();return;
        }
        const auto costCoefficient=x(0x548d5);
        const unsigned cell=decision->placement==voice_admission::Placement::immediate?0x548d8:0x548db;
        sx(cell,voice_admission::addGraphCost(x(cell),b.cost,costCoefficient));sx(0x1f7f,decision->previous);
        sx(0x1f3e,transfer((I(x(0x1f3e))+1)*0x1000000));
        if(decision->placement==voice_admission::Placement::immediate)sx(0x1f40,transfer((I(x(0x1f40))+0x10000)*0x1000000));
        insertActive();if(decision->placement==voice_admission::Placement::delayed)sx(0x1f44,x(0x1f7b));saveWork();
    }
    void activateWork()noexcept {
        program(0x1f38);
        for(unsigned i=0;i<0x15;++i)sx(0x1f77+i,0);
        const unsigned work=allocate(0x15,0x1f8a);sx(0x54135,work);
        sx(0x1f77,x(0x54132));sx(0x1f80,x(0x547d8));sx(0x1f81,x(0x547d9));sx(0x1f7e,0x40000);sx(0x1f83,1);sx(0x1f87,-1);sx(0x1f86,y(0x17));
        unsigned cursor=bits(x(0x5ccea));if(cursor>0x5ccfa)cursor=0x5cceb;sx(0x1f85,x(cursor++));sx(0x5ccea,cursor);context_.r5=0x5cceb;
        sx(0x1f3d,transfer((I(x(0x1f3d))+1)*0x1000000));sx(0x1f3c,transfer((I(x(0x1f3c))+1)*0x1000000));sx(0x5412e,transfer((I(x(0x5412e))+1)*0x1000000));
        const unsigned previous=bits(x(0x1f43));if(previous)sx(previous+1,work);sx(0x1f43,work);sx(0x1f79,previous);
        const unsigned global=bits(x(0x54134));if(global)sx(global+5,work);sx(0x54134,work);sx(0x1f7d,global);
        admission();
    }
    void freshWork()noexcept {
        sx(0x547d8,pitch_);sx(0x547d9,velocity_);loadProgram(bits(px(0x126)));activateWork();
        const auto work=bits(x(0x54135));sx(work+0x14,x(2));const unsigned expanded=bits(y(2));sx(expanded+0x33,work);
    }
    // P5305F uses the maintained original cache algorithm with actual words.
    void phase()noexcept {
        phase_history::Cache cache;Word maximum=0;std::optional<unsigned> selected;
        for(unsigned i=0;i<16;++i){const unsigned a=0x49a62+5*i;cache.records[i]={x(a),x(a+1),{}};
            if(cache.records[i].part==Word(part_)&&cache.records[i].timestamp>maximum){maximum=cache.records[i].timestamp;selected=i;}}
        cache.serial=x(0x49a61);if(selected){const unsigned at=0x49a62+5**selected;cache.records[*selected].phase={x(at+2),x(at+3),x(at+4)};}
        const unsigned expanded=bits(x(physical+0x2b));
        phase_history::PhaseWords cells;
        phase_history::RandomState random(selected?0:x(0x4c000),selected?0:x(0x4c001),0);
        if(status!=Status::applied)return;
        const auto result=cache.admit(Word(part_),cells,random);if(!result.applied){status=Status::invalidSequence;return;}
        sx(0x49a61,cache.serial);
        if(result.record)sx(0x49a62+5**result.record,0);
        else {sx(0x4c000,random.current4C000);sy(0x46ac3,random.output46AC3);}
        sx(physical+0x1a,cells.xPhysical1A);sy(physical+0x20,cells.yPhysical20);sx(expanded+5,cells.xExpanded5);
    }
    // P5340B..46A fresh physical allocation, including phase and real work
    // admission. Exhaustion follows original P1A2 rejection, never a native
    // first-free success or an invented voice-steal policy.
    void fresh()noexcept {
        sx(3,pitch_);sy(3,velocity_);physical=0;freshAdmitted_=false;
        for(unsigned i=0;i<55;++i){const unsigned at=0x50+0x32*i;if(y(at+0x2c)==-0x40000){physical=at;break;}}
        if(!physical)return; // actual P1A2 returns past the singleton/pair call
        freshAdmitted_=true;
        const auto last=x(0x49237),oldCount=x(0x49236);
        if(Word(physical)>=last&&physical!=0x50&&oldCount+1<=55){sx(0x49237,physical);sx(0x49236,oldCount+1);}
        sx(physical+1,0xb13);sx(part_+0x118,transfer((I(px(0x118))+0x10000)*0x1000000));
        pitch_=x(3);velocity_=y(3);sx(physical+0x2e,pitch_);
        velocity_=transfer(I(velocity_)*0x1020400);sx(physical+0x2f,velocity_);sy(physical+0x2f,velocity_);
        sx(physical+0x2c,part_);sy(physical+0x2c,0x30000);
        const auto serial=store(I(x(0x49235))+1);sx(physical+0x2d,serial);sx(0x49235,serial);
        const unsigned peer=bits(x(physical+0x30));
        if(peer){if(!validPhysical(peer))return;sx(peer+0x30,0);sy(peer+0x30,0);}
        sx(physical+0x30,0);sy(physical+0x30,0);context_.r5=x(physical+0x2b);phase();sx(0x49238,0x10000);
        pitch_=x(physical+0x2e);velocity_=x(physical+0x2f);
        sy(physical+0x2c,y(physical+0x2c)==0x20000?-0x10000:0x10000);
        sx(0,part_);sy(0,partY_);sx(2,physical);sx(3,pitch_);sy(3,velocity_);sy(2,x(physical+0x2b));
        if(!context_.m6||!context_.m0){status=Status::missingWord;return;}
        sy(0xe,*context_.m6);context_.m6=context_.m0;
        program_=bits(px(0x126));freshWork();context_.m6=y(0xe);
        physical=bits(x(2));pitch_=x(3);velocity_=y(3);
    }
    Word activation()noexcept {
        auto value=px(0xf);if(value)return value;
        if(!context_.r5){status=Status::missingWord;return 0;}sy(0xe,*context_.r5);
        unsigned cursor=bits(y(0x4848f));if(cursor>0x4849f)cursor=0x48490;
        value=x(cursor++);sy(0x4848f,cursor);return value;
    }
    void singleton()noexcept {fresh();if(!freshAdmitted_)return;sx(physical+0x30,0);sy(physical+0x30,0);sy(physical+0x2e,activation());call(0x564cb);}
    void pair()noexcept {
        fresh();if(!freshAdmitted_)return;sx(0x49240,physical);fresh();if(!freshAdmitted_)return;const unsigned peer=bits(x(0x49240));
        if(status!=Status::applied||!validPhysical(peer))return;context_.r5=Word(peer);
        const auto spread=x(0x4923e);sx(physical+0x30,peer);sx(peer+0x30,physical);
        sy(physical+0x30,transfer(-I(spread)*0x1000000));sy(peer+0x30,spread);
        const auto seed=activation();sy(physical+0x2e,seed);sy(peer+0x2e,seed);call(0x564cb);
        physical=bits(x(0x49240));sx(2,physical);sy(2,x(physical+0x2b));call(0x564cb);
    }
    void physicalControl(physical_note_control::Operation operation,Word control=0)noexcept {
        if(status!=Status::applied)return;
        const auto result=physical_note_control::process(operation,{part_,partY_,pitch_,velocity_},original_,writes_,control);
        if(result==physical_note_control::Status::applied)return;
        status=result==physical_note_control::Status::missingWord?Status::missingWord:
            result==physical_note_control::Status::invalidInput?Status::invalidInput:
            result==physical_note_control::Status::capacity?Status::capacity:Status::invalidSequence;
    }
    void clearPhysical()noexcept {physicalControl(physical_note_control::Operation::modeOn);}
    void resetKeys()noexcept {physicalControl(physical_note_control::Operation::resetKeys);}
    void clearHistory()noexcept {physicalControl(physical_note_control::Operation::clearHistory);}
    void initializeKeyMap()noexcept {for(unsigned i=0;i<128;++i)sx(0x49ab2+i,I(i)*0x10000);for(unsigned i=0;i<12;++i)sx(0x49b32+i,0);clearHistory();}
    // P53301 consumes the actual selected interval words. It never constructs
    // a scale, chord or tuning table as a replacement for firmware resources.
    void scaleAmounts()noexcept {
        const auto mask=bits(x(0x485a6));const auto amount=x(0x485a4);
        for(unsigned i=0;i<12;++i){const auto interval=x(0x49b50+i);
            const auto first=dsp_lab::runtime::floorShiftClampI64x2<8,24>({2*I(amount)*interval,0})[0];
            auto value=dsp_lab::runtime::floorShiftClampI64x2<30,24>({2*I(first)*0x51eb85,0})[0];
            const auto previous=x(0x49b32+i);if(!(mask&(1u<<i)))value=previous;sx(0x49b32+i,value);}
        context_.r5=0x49b5c;
    }
    // P53292/P532AF: duplicate pitch-class counts, exact mask normalization,
    // supplied chord-family/interval resources and original transfer rounding.
    void scaleKey(bool on)noexcept {
        sx(3,pitch_);sy(3,velocity_);
        if(on){const auto prior=x(0x485a3);sx(0x485a3,-0x10000);if(prior>=0)initializeKeyMap();}
        I reduced=pitch_;while(reduced>=0xc0000)reduced-=0xc0000;
        const auto pc=arpeggiator::floor<16>(reduced);if(pc<0||pc>11){status=Status::invalidInput;return;}
        const auto previousMask=x(0x485a6);if(previousMask<0||previousMask>0xfff){status=Status::invalidSequence;return;}
        const unsigned bit=1u<<unsigned(pc);const unsigned mask=on?(unsigned(previousMask)|bit):(unsigned(previousMask)&~bit);
        const auto oldCount=x(0x49b3e + unsigned(pc));const auto nextCount=on?transfer((I(oldCount)+1)*0x1000000):transfer(std::max<I>(I(oldCount)-1,0)*0x1000000);
        sx(0x49b3e + unsigned(pc),nextCount);
        if((on&&nextCount>1)||(!on&&nextCount>0)){pitch_=x(3);velocity_=y(3);return;}
        if(!mask){sx(0x485a6,0);pitch_=x(3);velocity_=y(3);return;}
        unsigned tonic=0,normalized=mask;while(!(normalized&1u)){++tonic;normalized>>=1;}normalized=std::min(normalized>>1,0x561u);
        context_.n5=Word(tonic);unsigned classes=0;for(unsigned bits=normalized;bits;bits>>=1)classes+=bits&1u;
        const auto family=x(0x485a8+normalized),oldFamily=x(0x485a7);sx(0x485a6,mask);
        if(previousMask<Word(mask)||oldFamily<0){sx(0x485a7,family);
            if(family>=0){
                if(!context_.m0){status=Status::missingWord;return;}
                const unsigned source=bits(x(0x48b03+classes))+bits(family);
                for(unsigned i=0;i<12;++i)sx(0x49b50+(tonic+i)%12,x(source+i));
                context_.m5=context_.m0;scaleAmounts();
            }
        }
        pitch_=x(3);velocity_=y(3);
    }
    void pedal(Word value)noexcept {physicalControl(physical_note_control::Operation::pedal,value);}
    void pedalDispatch(Word value)noexcept {
        if(px(0x95)){
            auto consume=[&](Request& request,const auto&,Journal& pending)->bool {
                Machine child(original_,nested_,pending,request,request.context);
                if(!child.dispatch(request)){status=child.status;return false;}request.context=child.context();return true;
            };
            arpeggiator::Registers output;
            const auto result=arpeggiator::process(arpeggiator::Operation::sustain,{part_,partY_,pitch_,velocity_,context_},original_,consume,writes_,value,&output);
            if(result!=arpeggiator::Status::applied)status=Status::ownerRejected;else context_=output.context;
        }else pedal(value);
    }
    // P535A3, after the actual controller source/CB4 stores. Global gating
    // precedes the part's hold-enable test; both are real canonical words.
    void sustainController(Word value)noexcept {if(y(0x481a6))return;sx(0x482c6,part_);if(px(0x119))pedalDispatch(value);}
    void holdEnable(Word value)noexcept {if(y(0x48467))return;const auto enabled=Word(bits(value)&0x40000u);sx(part_+0x119,enabled);if(!enabled)pedalDispatch(0);}
    void offDirect()noexcept {
        if(x(0x485a4))scaleKey(false);
        const Word threshold=px(0x117)?0:-0x10000;const auto n=count();
        for(unsigned i=0;i<n;++i){const unsigned at=0x50+i*0x32;
            if(x(at+0x2c)!=Word(part_)||x(at+0x2e)!=pitch_)continue;
            const auto state=y(at+0x2c);if(state<=threshold||state==0x50000)continue;
            if(state==0x30000)sy(at+0x2c,0x20000);
            else {sy(at+0x2c,threshold);const auto release=x(0x4923b);if(release)sy(at+0x2f,release);}}
        sx(0x4923b,0);
    }
    void scanHold()noexcept {physicalControl(physical_note_control::Operation::scanHold);}
    // P5419E writes deadline/+14 even for its early return. The selected
    // descriptor may be the loaded X1F38 context or a detached original owner.
    void program(unsigned program)noexcept {
        program_=program;sx(program+0x11,x(program+0x10));sx(program+0x14,0x33ae);
        const auto state=x(program+3);if(state<0x60000||state>=0x80000)return;
        if(state!=0x60000){if(!x(program+0x37)){
                const auto first=allocate(0x600,program+0x16);sx(program+0x18,first);
                const auto second=allocate(0x600,program+0x16);sx(program+0x19,second);}
            sx(0x54136,x(program+2));sx(0x54138,x(0x54132));
            unsigned cursor=0;for(unsigned visited=0;;++visited){if(visited>=256){status=Status::invalidSequence;return;}
                const unsigned previous=cursor==bits(x(0x54133))?0x1f38:cursor;
                cursor=cursor?bits(x(previous+1)):bits(x(0x54131));if(!cursor)break;
                sx(0x54132,cursor);unsigned actual=cursor==bits(x(0x54133))?0x1f38:cursor;
                if(x(actual+2)==x(0x54136)&&x(actual+3)>=0x40000)sx(actual+3,0x30000);}
            select(bits(x(0x54138)));program=program_;}
        sx(program+3,0x50000);sx(program+0x10,0x33ae);sx(program+0x11,0x33ae);sx(program+0x14,0x33ae);
        sx(0x548db,transfer((I(x(0x548db))+x(0x1f55)+x(0x1f57))*0x1000000));
        if(x(program+2)>=0x100000)call(0x56119);
    }
    // P53DAB commits the actual strided program-event buffer. The N5 tag
    // store at preceding P53DAA belongs only to the cancellation wrapper.
    void finishQueue(unsigned cursor)noexcept {
        sx(cursor,0);sx(0x53c55,cursor);
        sx(0x53c60,Word(cursor+0xc0)>=x(0x53c57)?Word(cursor+0xc0):0);
    }
    bool queue(bool on)noexcept {
        if(on){Word match=Word(bits(x(0x54136))&bits(y(0x16)));if(x(0x48293))match=store(I(match)-y(0x16));if(match)return true;
            if(x(program_+0x38))return false;
            const auto load=x(0x548d4);if(load<=0x280000||load<=x(0x53c58)||x(0x53c60))return false;
            const auto previous=x(0x53c5c),selected=x(0x54132);
            if(previous!=selected){if(previous||!x(program_+6))return false;sx(0x53c5c,selected);}
            sx(0x53c5f,-0x10000);unsigned cursor=bits(x(0x53c55));sx(0x547d8,pitch_);sx(0x547d9,velocity_);
            sy(cursor,0x123456);cursor+=0x20;sy(cursor,x(0x54136));cursor+=0x20;sy(cursor,pitch_);cursor+=0x20;
            sy(cursor,velocity_);cursor+=0x20;sy(cursor,x(0x54145));cursor+=0x20;finishQueue(cursor);program(program_);return true;
        }
        if(x(0x53c60))return false;
        if(x(0x53c5c)==x(0x54132)){unsigned cursor=bits(x(0x53c55));sx(0x547d8,pitch_);sx(0x547d9,velocity_);
            sy(cursor,0x123457);cursor+=0x20;sy(cursor,pitch_);cursor+=0x20;sy(cursor,velocity_);cursor+=0x20;finishQueue(cursor);return false;}
        return x(0x53c5d)==x(0x54132);
    }
    void ordinary(bool allowQueue=true)noexcept {
        const auto mode=py(0x118);
        if(allowQueue&&(mode==0||mode==0x50000)&&!px(0x111)){selectPart();if(queue(true))return;restorePart();}
        if(x(0x485a4))scaleKey(true);
        if(px(0xb1)==0x30000&&!call(0x51aa9))return;
        if(py(0x118)==0x50000)scanHold();if(px(0x93)==0x20000)scanHold();
        if(px(0x111)){sx(0x4923e,-0x800000);if(py(0x112))pair();else singleton();return;}
        sx(part_-0xb,y(partY_-0xb));sx(3,pitch_);sy(3,velocity_);sx(1,part_);sy(1,partY_);
        const auto number=I(py(0x117))+0x10000;
        if(number<0x10000||number>0x7f0000||(number&0xffff)){status=Status::invalidSequence;return;}
        const unsigned n=unsigned(number>>16);const unsigned divisor=n>>1;
        sx(0x4923d,number);sx(0x4923e,0);
        const auto divided=dsp_lab::runtime::nonRestoringDivide56x24({0x7fffffu,false,false,false},Word(divisor),24);
        if(!divided){status=Status::invalidSequence;return;}
        const auto delta=store(I(divided->accumulator)*2);sx(0x4923f,delta);
        if(n&1){sx(0x4923d,number-0x10000);singleton();pitch_=x(3);velocity_=y(3);}
        for(unsigned remaining=n&~1u;remaining&&status==Status::applied;remaining-=2){
            sx(0x4923d,I(remaining-2)*0x10000);sx(0x4923e,transfer((I(x(0x4923e))+delta)*0x1000000));pair();pitch_=x(3);velocity_=y(3);}
    }
    bool dispatch(const Request& request)noexcept {
        switch(request.entry){
        case Endpoint::retireProgram:program(request.program);break;
        case Endpoint::clearNotes:pedal(request.control);break;
        case Endpoint::modeOff:physicalControl(physical_note_control::Operation::modeOff);break;
        case Endpoint::modeOn:clearPhysical();break;
        case Endpoint::noteOn:ordinary();break;
        case Endpoint::noteOff:selectPart();if(!queue(false)){restorePart();offDirect();}break;
        case Endpoint::noteOnLegato:legato();break;
        case Endpoint::matrixOn:if(py(0x118)&&py(0x118)!=0x50000)retain();else ordinary();break;
        case Endpoint::matrixOff:sx(0x54145,x(0x55868));if(py(0x118)&&py(0x118)!=0x50000)retainedOff();else {selectPart();if(!queue(false)){restorePart();offDirect();}}break;
        case Endpoint::sendOn:send(true);break;case Endpoint::sendOff:send(false);break;
        default:status=Status::invalidInput;break;
        }
        return status==Status::applied;
    }
    void retain()noexcept {
        const unsigned end=bits(py(0x11b));if(end>=part_+0x126)return;
        if(end<part_+0x11c){status=Status::invalidSequence;return;}
        sy(mappedY(end),velocity_);sx(end,pitch_);sy(partY_+0x11b,end+1);legato();
    }
    void legato()noexcept {
        sy(0x34,part_);selectPart();const Word active=transfer(I(x(program_+5))*65536*0x1000000);sx(0x4923d,active);sx(0x4923f,x(0x49235));
        if(!active){ordinary();return;}
        // Exact retained retrigger scan is a separate original kernel below.
        retrigger(active);
    }
    void updateRetained()noexcept {
        sx(physical+0x2e,pitch_);sx(physical+0x2f,velocity_);
        const auto release=x(0x4923b);sy(physical+0x2f,release?release:velocity_);
        if(x(physical)<0x100)sx(0x49238,0x10000);sy(physical+0x2c,0x10000);
        const auto serial=store(I(x(0x49235))+1);sx(physical+0x2d,serial);sx(0x49235,serial);
        velocity_=transfer(I(velocity_)*0x1020400);sx(0,part_);sy(0,partY_);sx(2,physical);sx(3,pitch_);sy(3,velocity_);sy(2,x(physical+0x2b));
        const unsigned expanded=bits(y(2)),work=bits(x(expanded+0x33));context_.r5=Word(work);sy(0x34,part_);selectPart();
        voice_work::Saved saved;for(unsigned i=0;i<0x15;++i)saved.x[i]=y(work+i);
        auto count=x(program_+4);voice_work::retriggerWork(saved,count);sx(program_+4,count);
        sy(work+0x10,saved.at(0x1f87));sy(work+7,saved.at(0x1f7e));sy(work+8,saved.at(0x1f7f));
        if(saved.at(0x1f84)==0)sy(work+0xd,0);call(0x564cb);
    }
    void retrigger(Word active)noexcept {
        if(transfer((I(active)-py(0x117)-0x10000)*0x1000000)!=0){replace();return;}
        for(unsigned pass=0;status==Status::applied&&pass<55;++pass){
            physical=0;const auto n=count();for(unsigned i=0;i<n;++i){const unsigned at=0x50+i*0x32;
                if(x(at+0x2c)==Word(part_)&&x(at+0x2d)<=x(0x4923f)&&y(at+0x2c)!=0x50000){physical=at;break;}}
            if(!physical){replace();return;}
            const auto state=y(physical+0x2c);if(state>=0x20000){replace();return;}
            Word trigger=py(0x118)<0x30000?0:-0x10000;if(state==-0x20000)trigger=0;
            sx(0x49239,state);sx(0x49238,trigger);if(state< -0x20000){replace();return;}
            if(trigger<0)velocity_=x(physical+0x2f);
            else if(x(physical)<0x400000&&x(part_-0x40)>0x100000){replace();return;}
            const unsigned peer=bits(x(physical+0x30));sx(0x4923d,transfer((I(x(0x4923d))-(peer?0x20000:0x10000))*0x1000000));
            updateRetained();const unsigned next=bits(x(physical+0x30));
            if(next){if(!validPhysical(next))return;physical=next;updateRetained();}
            if(!x(0x4923d))return;
        }
        if(status==Status::applied)status=Status::invalidSequence;
    }
    void replace()noexcept {
        sx(3,pitch_);sy(3,velocity_);
        if(!context_.m6||!context_.m0){status=Status::missingWord;return;}
        sy(0xf,*context_.m6);context_.m6=context_.m0;sx(1,part_);sy(1,partY_);selectPart();
        sx(0x1f79,x(program_+0xb));unsigned work=bits(x(0x1f79));
        for(unsigned visit=0;work&&status==Status::applied;++visit){if(visit==512){status=Status::invalidSequence;return;}
            const unsigned next=bits(x(work+2));fadeWork(work);work=next;}
        part_=bits(x(1));partY_=bits(y(1));context_.m6=y(0xf);pitch_=x(3);velocity_=y(3);
        sx(0x54145,x(0x55868));ordinary();
    }
    // P54546 changes the actual selected work to the original fading cohort.
    // The immediate-retirement branch composes the same canonical owner below.
    void fadeWork(unsigned work)noexcept {
        select(bits(x(work)));const auto state=x(work+7);if(state==0x10000)return;
        sx(0x548d9,transfer((I(x(0x548d9))+voice_admission::asr(x(program_+0x23),3))*0x1000000));
        if(state>0x20000)sx(program_+4,transfer((I(x(program_+4))-y(0x16))*0x1000000));
        sx(program_+5,transfer((I(x(program_+5))-1)*0x1000000));sx(0x54142,transfer((I(x(0x54142))+1)*0x1000000));
        sx(work+0xd,transfer((I(x(work+0xd))+0x10000)*0x1000000));sx(work+7,0x10000);
        const auto previous=x(work+8);if(previous==0x50000)sx(program_+8,transfer((I(x(program_+8))-0x10000)*0x1000000));
        const bool retire=previous==0x50000?x(program_+8)>=0:previous>=0x50000;
        if(!retire){if(x(0x1f3a)>=0x100000){const unsigned at=bits(x(work+0x14));if(!validPhysical(at))return;sy(at+0x2c,-0x30000);}return;}
        sx(0x54135,work);copy(work,0x1f77,0x15);loadProgram(program_);retireWork();
    }
    void freePhysical(unsigned at)noexcept {
        if(!validPhysical(at))return;physical=at;part_=bits(x(at+0x2c));partY_=mappedY(part_);sx(1,part_);sy(1,partY_);
        const unsigned peer=bits(x(at+0x30));sx(at+0x30,0);sy(at+0x30,0);
        if(peer){if(!validPhysical(peer))return;sx(peer+0x30,0);sy(peer+0x30,0);}
        unsigned cursor=bits(x(0x49237));auto n=x(0x49236);
        if(at==cursor){while(n>1){--n;cursor-=0x32;if(y(cursor+0x2c)!=-0x40000)break;}sx(0x49237,cursor);sx(0x49236,n);}
        const auto state=y(at+0x2c);sx(at+0x2c,-0x40000);sy(at+0x2c,-0x40000);
        if(state> -0x30000){const auto left=transfer((I(px(0x118))-0x10000)*0x1000000);sx(part_+0x118,left);if(!left)sx(part_+0xd,std::max<Word>(px(0xd),0));}
        part_=bits(x(1));partY_=bits(y(1));
    }
    // P5457D/P545AF unlink both owner/global chains and active/pending lists.
    // Resource queue/DMA ownership is a mandatory synchronous original leaf.
    void retireWork()noexcept {
        const auto state=x(0x1f7e);sx(0x5412e,transfer((I(x(0x5412e))-1)*0x1000000));
        if(state==0x10000)sx(0x54142,transfer((I(x(0x54142))-y(0x16))*0x1000000));
        else {
            if(state>0x20000)sx(0x1f3c,transfer((I(x(0x1f3c))-y(0x16))*0x1000000));
            sx(0x548da,transfer((I(voice_admission::asr(x(0x1f5b),3))+x(0x548da))*0x1000000));sx(0x1f3d,transfer((I(x(0x1f3d))-1)*0x1000000));
        }
        if(x(0x1f3a)>=0x100000){program_=bits(x(0x54132));restorePart();freePhysical(bits(x(0x1f8b)));selectPart();}
        const unsigned before=bits(x(0x1f78)),after=bits(x(0x1f79));
        if(before)sx(before+2,after);else sx(0x1f43,after);if(after)sx(after+1,before);
        const unsigned globalBefore=bits(x(0x1f7c)),globalAfter=bits(x(0x1f7d));
        if(globalBefore)sx(globalBefore+6,globalAfter);else sx(0x54134,globalAfter);if(globalAfter)sx(globalAfter+5,globalBefore);
        if(!x(0x5412e))sx(0x5413c,0);
        const unsigned previous=bits(x(0x1f7a)),next=bits(x(0x1f7b));
        if(x(0x1f7f)==0x70000){if(previous)sx(previous+4,next);else sx(0x1f47,next);if(next)sx(next+3,previous);else sx(0x1f46,previous);sx(0x54141,transfer((I(x(0x54141))-1)*0x1000000));}
        else {sx(0x1f3e,transfer((I(x(0x1f3e))-1)*0x1000000));
            if(previous!=bits(x(0x54135))){sx(next+3,previous);sx(previous+4,next);if(x(0x1f44)==x(0x54135))sx(0x1f44,next);}
            else {sx(0x1f3f,0);sx(0x1f44,0);}}
        context_.r6=0x1f8a;call(0x53beb,0x1f8a);
    }
    void phaseRelease()noexcept {
        phase_history::Cache cache;for(unsigned i=0;i<16;++i)cache.records[i].timestamp=x(0x49a62+5*i);
        cache.serial=x(0x49a61);const unsigned expanded=bits(x(physical+0x2b));
        const phase_history::PhaseWords cells{x(physical+0x1a),y(physical+0x20),x(expanded+5)};
        phase_history::Record fallback;const auto result=cache.release(Word(part_),cells,&fallback);if(!result.applied){status=Status::invalidSequence;return;}
        const auto& record=result.record?cache.records[*result.record]:fallback;const unsigned at=result.record?0x49a62+5**result.record:partY_;
        sx(0x49a61,cache.serial);sx(at,record.timestamp);sx(at+1,record.part);sx(at+2,record.phase.xPhysical1A);sx(at+3,record.phase.yPhysical20);sx(at+4,record.phase.xExpanded5);
        context_.r5=Word(expanded);
    }
    void servicePending()noexcept {
        const auto n=count();for(unsigned i=0;i<n&&status==Status::applied;++i){const unsigned at=0x50+i*0x32;if(y(at+0x2c)!=-0x10000)continue;
            physical=at;sy(at+0x2c,-0x20000);part_=bits(x(at+0x2c));partY_=mappedY(part_);phaseRelease();
            sy(0x34,part_);selectPart();const unsigned expanded=bits(x(at+0x2b)),work=bits(x(expanded+0x33));context_.r5=Word(work);
            if(y(work+7)>0x20000){sx(program_+4,transfer((I(x(program_+4))-1)*0x1000000));sy(work+7,0x20000);}
        }
        const unsigned pending=bits(x(0x4923c));if(!pending)return;
        if(!validPhysical(pending))return;const auto state=y(pending+0x2c);sx(0x4923c,0);
        if(state>=-0x10000){const unsigned peer=bits(x(pending+0x30));sy(pending+0x2c,-0x10000);if(peer){if(!validPhysical(peer))return;sy(peer+0x2c,-0x10000);}}
    }
    void steal()noexcept {
        sx(0x1f7d,x(0x54134));sx(0x34,0);sx(0x35,y(0x17));sx(0x36,y(0x17));
        unsigned work=bits(x(0x1f7d));bool activityOnly=false;
        for(unsigned visit=0;work&&status==Status::applied;++visit){if(visit==512){status=Status::invalidSequence;return;}
            const auto state=x(work+7),activity=x(work+0x10);
            if(state!=0x10000){
                if(!activityOnly&&!(activity>0&&activity<0x100000)){
                    select(bits(x(work)));const auto rank=I(state)+x(program_+0xa);
                    if(rank<=x(0x35)){sx(0x35,transfer(rank*0x1000000));sx(0x34,work);}
                }else {activityOnly=true;if(activity>=0&&activity<=x(0x36)){sx(0x36,activity);sx(0x34,work);}}
            }
            work=bits(x(work+6));
        }
        if(const auto chosen=bits(x(0x34)))fadeWork(chosen);
    }
    void clearProgramOutput()noexcept {for(unsigned i=0;i<0x100;++i){sx(0x4a004+i*0x20,0);sy(0x4a014+i*0x20,0);}}
    void appendTag(Word tag)noexcept {context_.n5=tag;unsigned cursor=bits(x(0x53c55));sy(cursor,tag);finishQueue(cursor+0x20);}
    bool loadWork(unsigned work)noexcept {sx(0x54135,work);if(!work)return false;copy(work,0x1f77,0x15);return status==Status::applied;}
    // P547E5's direct-work identity class is retained independently of UI
    // Single/Multi mode. B is an explicit raw56 input where its old value is
    // used by P5483B; queued note-on constructs that value at P53D70.
    void directOn(unsigned actualR1,std::optional<I> originalB={})noexcept {
        program_=actualR1;sx(0x547d8,pitch_);sx(0x547d9,velocity_);
        if(!x(0x55c5d)||!x(program_+6)){
            auto counter=x(program_+0x39);if(!x(program_+4))counter=transfer((I(counter)+y(0x16))*0x1000000);
            sx(program_+0x39,counter);sx(0x547d7,arpeggiator::floor<16>(x(0x55c5c)));
            for(unsigned visit=0;visit<128&&status==Status::applied;++visit){activateWork();const auto left=transfer((I(x(0x547d7))-1)*0x1000000);sx(0x547d7,left);if(left<0)return;}
            if(status==Status::applied)status=Status::invalidSequence;return;
        }
        sx(0x1f79,x(program_+0xb));if(!loadWork(bits(x(0x1f79)))){if(status==Status::applied)status=Status::invalidSequence;return;}
        if(x(0x1f7e)<=0x30000){
            (void)x(program_+0x39);if(!originalB){status=Status::missingWord;return;}
            if(*originalB<-(I(1)<<55)||*originalB>=(I(1)<<55)){status=Status::invalidInput;return;}sx(program_+0x39,transfer(*originalB));}
        else {const unsigned record=allocateRaw(3);const auto previous=x(program_+0x1b);sx(program_+0x1b,record);
            sx(record,previous);sx(record+1,x(0x1f80));sx(record+2,x(0x1f81));}
        sx(program_+4,y(0x16));pitch_=x(0x547d8);velocity_=x(0x547d9);
        for(unsigned visit=0;visit<512&&status==Status::applied;++visit){sx(0x1f80,pitch_);sx(0x1f81,velocity_);sx(0x1f7e,0x40000);sx(0x1f83,transfer((I(x(0x1f83))+1)*0x1000000));saveWork();if(!loadWork(bits(x(0x1f79))))return;}
        if(status==Status::applied)status=Status::invalidSequence;
    }
    void directOff(unsigned actualR1)noexcept {
        program_=actualR1;sx(0x1f79,x(program_+0xb));const auto head=bits(x(0x1f79));
        if(x(0x55c5d)&&x(program_+0x1b)){
            if(!head){status=Status::invalidSequence;return;}
            unsigned record=bits(x(program_+0x1b)),anchor=program_+0x1b;
            if(x(head+9)==pitch_){
                pitch_=x(record+1);velocity_=x(record+2);unsigned work=head;
                for(unsigned visit=0;work&&status==Status::applied;++visit){if(visit==512){status=Status::invalidSequence;return;}
                    sx(work+9,pitch_);sx(work+0xa,velocity_);work=bits(x(work+2));}
                sx(program_+0x1b,x(record));pitch_=Word(record);velocity_=3;call(0x53bdc);return;
            }
            for(unsigned visit=0;record&&status==Status::applied;++visit){if(visit==512){status=Status::invalidSequence;return;}
                if(x(record+1)==pitch_){sx(anchor,x(record));pitch_=Word(record);velocity_=3;call(0x53bdc);return;}
                anchor=record;record=bits(x(record));}
        }
        unsigned work=head;bool group=false;
        for(unsigned visit=0;work&&status==Status::applied;++visit){if(visit==512){status=Status::invalidSequence;return;}
            if(group){if(x(work+9)!=pitch_)return;}
            else if(x(work+9)!=pitch_||x(work+7)<0x40000){work=bits(x(work+2));continue;}
            if(!group){const auto mode=x(0x55c62);const auto state=mode>0?0x30000:0x20000;
                const auto increment=mode?0:y(0x16);if(!mode)sx(program_+4,std::max<I>(I(x(program_+4))-1,0));
                sx(work+0xb,velocity_);sx(work+7,state);sx(work+0xd,transfer((I(x(work+0xd))+increment)*0x1000000));
            }else {const auto mode=x(0x55c62);sx(work+0xb,velocity_);sx(work+7,mode>0?0x30000:0x20000);sx(work+0xd,transfer((I(x(work+0xd))+(mode?0:y(0x16)))*0x1000000));}
            group=true;work=bits(x(work+2));
        }
    }
    // P53CDC's original strided player. The caller supplies actual entryR0
    // from the executing I/O/service owner; no host timestamp is synthesized.
    // The lower identity direct-work branches require their actual owners.
    unsigned queuedEvents(unsigned cursor)noexcept {
        const auto take=[&]()noexcept {const auto value=y(cursor);cursor+=0x20;return value;};
        for(unsigned visit=0;visit<4096&&status==Status::applied;++visit){
            const auto tag=take();if(!tag)return cursor;
            if(tag<0x123456||tag>=0x12345c)return cursor;
            static constexpr unsigned targets[]{0x53d51,0x53d89,0x53db7,0x53dc4,0x53dcd,0x53e07};
            context_.r5=Word(targets[unsigned(tag)-0x123456]);
            if(tag==0x123456){
                const auto identity=take();unsigned selected=bits(x(0x53c5d));
                if(!selected){
                    sx(0x54136,identity);unsigned at=0;bool found=false;
                    for(unsigned visited=0;visited<256;++visited){
                        const unsigned actual=at==bits(x(0x54133))?0x1f38:at;
                        at=at?bits(x(actual+1)):bits(x(0x54131));if(!at)break;select(at);
                        if(x(program_+2)==identity){selected=bits(x(0x54132));found=true;break;}
                    }
                    if(!found)return cursor;
                    sx(0x53c5e,identity);sx(0x53c5d,selected);sy(0x34,cursor);appendTag(0x12345a);cursor=bits(y(0x34));
                }
                select(selected);pitch_=take();velocity_=take();sx(0x54145,store(I(take())-0x40000));sx(0x53c56,cursor);
                if(x(0x53c5e)<0x100000)directOn(program_,I(0x40000)*0x1000000);
                if(x(0x53c5e)>=0x100000){restorePart();ordinary(false);}
                cursor=bits(x(0x53c56));continue;
            }
            if(tag==0x123457){
                select(bits(x(0x53c5d)));pitch_=take();velocity_=take();sx(0x54145,x(0x55868));sx(0x53c56,cursor);
                if(x(0x53c5e)<0x100000)directOff(program_);
                if(x(0x53c5e)>=0x100000){restorePart();offDirect();}
                cursor=bits(x(0x53c56));continue;
            }
            if(tag==0x123458){const unsigned owner=bits(x(0x53c5d));if(!owner)return cursor;select(owner);sx(0x53c5d,0);sx(program_+0x11,0);clearProgramOutput();continue;}
            if(tag==0x123459){if(!x(0x53c5c))return cursor;sx(0x53c5f,12);continue;}
            if(tag==0x12345a){sx(0x53c5f,-0x10000);continue;}
            const auto control=take();pitch_=take();velocity_=take();if(control>=0)return cursor;
            sx(0x53c56,cursor);call(0x52cad,control);cursor=bits(x(0x53c56));
        }
        if(status==Status::applied)status=Status::invalidSequence;return cursor;
    }
    void retainedOff()noexcept {
        const unsigned first=part_+0x11c;const auto finish=I(py(0x11b))-1;
        if(finish<=I(first)){
            if(x(first)==pitch_){sy(partY_+0x11b,first);selectPart();if(!queue(false)){restorePart();offDirect();}}else {selectPart();if(!queue(false)){restorePart();offDirect();}}return;
        }
        if(finish>=I(part_+0x126)){status=Status::invalidSequence;return;}
        unsigned found=first;for(;found<=unsigned(finish);++found)if(x(found)==pitch_)break;
        if(found>unsigned(finish)){selectPart();if(!queue(false)){restorePart();offDirect();}return;}
        context_.n5=first>=0x4000?0x169:0;context_.r5=Word(found+1);
        if(found==unsigned(finish)){
            --found;pitch_=x(found);velocity_=y(mappedY(found));sy(partY_+0x11b,finish);legato();return;
        }
        for(unsigned from=found+1;from<=unsigned(finish)+1;++from){sy(mappedY(from-1),y(mappedY(from)));sx(from-1,x(from));context_.r5=Word(from+1);}
        sy(partY_+0x11b,finish);
    }
    void ringWord(Word value)noexcept {
        if(!context_.m1||!context_.transmitControl){status=Status::missingWord;return;}
        unsigned cursor=bits(x(0x29));if(cursor<0x4c800||cursor>=0x4ca80){status=Status::invalidSequence;return;}
        sx(cursor,value);++cursor;if(cursor==0x4ca80)cursor=0x4c800;sx(0x29,cursor);
        context_.m0=context_.m1;context_.transmitControl=store(bits(*context_.transmitControl)|2u);
    }
    // P523EB/ED -> P52422 and P523B9. The serial control register is an
    // explicit pending peripheral word, published by the outer owner only.
    void send(bool on)noexcept {
        if(!on)velocity_=0;if(x(0x482be)<0)return;
        const auto input=y(0x48467);const auto forced=y(0x48466);
        const auto channel=bits(input?forced:px(0x116))&0xf0000u;
        const auto status=store((on?0x900000u:0x800000u)+channel);
        const auto type=(bits(status)>>4)&0xf0000u;
        sy(0x34,velocity_);ringWord(transfer((I(x(0x480c9))*16+type)*0x1000000));ringWord(status);
        ringWord(pitch_<0?velocity_:pitch_);ringWord(velocity_);
    }
private:
    const Read& original_;Nested& nested_;Journal& writes_;Context context_;
    unsigned part_,partY_,program_=0;Word pitch_,velocity_;
    bool freshAdmitted_=false;
};
template<class Read,class Nested> Status process(const Request& request,const Read& read,Nested&& nested,Journal& journal,Context* output=nullptr,unsigned* programOutput=nullptr,arpeggiator::Registers* registerOutput=nullptr)noexcept {
    if(request.part<0x40||request.part>0xbffff-0x130||request.partY<0x40||request.partY>0xbffff-0x130||
       !wave_cache::word(request.pitch)||!wave_cache::word(request.velocity)||!wave_cache::word(request.control))return Status::invalidInput;
    const auto checkpoint=journal;Machine<Read,std::remove_reference_t<Nested>> machine(read,nested,journal,request,request.context);machine.dispatch(request);
    if(machine.status!=Status::applied)journal=checkpoint;else {if(output)*output=machine.context();if(programOutput)*programOutput=machine.programRegister();if(registerOutput)*registerOutput=machine.registers();}return machine.status;
}
template<class Nested>struct Consumer {
    Nested& nested;
    template<class Read>bool operator()(Request& request,const Read& read,Journal& journal)noexcept {
        Context next;unsigned program=0;arpeggiator::Registers registers;
        const auto status=process(request,read,nested,journal,&next,&program,&registers);
        if(status!=Status::applied)return false;request.context=next;request.pitch=registers.pitch;request.velocity=registers.velocity;if(request.entry==Endpoint::retireProgram)request.program=program;return true;
    }
};
enum class Kernel {pendingRelease,selectSteal,freePhysical,sustainController,holdEnable,scaleOn,scaleOff};
template<class Read,class Nested> Status processKernel(Kernel kernel,arpeggiator::Registers input,
        const Read& read,Nested&& nested,Journal& journal,arpeggiator::Registers* output=nullptr,unsigned physical=0,Word control=0)noexcept {
    const auto checkpoint=journal;
    Machine<Read,std::remove_reference_t<Nested>> machine(read,nested,journal,
        {Endpoint::clearNotes,input.part,input.partY,0,input.pitch,input.velocity,0,input.context},input.context);
    switch(kernel){case Kernel::pendingRelease:machine.servicePending();break;
        case Kernel::selectSteal:machine.steal();break;case Kernel::freePhysical:machine.freePhysical(physical);break;
        case Kernel::sustainController:machine.sustainController(control);break;case Kernel::holdEnable:machine.holdEnable(control);break;
        case Kernel::scaleOn:machine.scaleKey(true);break;case Kernel::scaleOff:machine.scaleKey(false);break;
        default:machine.status=Status::invalidInput;break;}
    if(machine.status!=Status::applied)journal=checkpoint;else if(output)*output=machine.registers();return machine.status;
}
// These outer joins keep resource/DMA issue state pending across every nested
// request. Callers publish returned canonical words, registers and the copied
// resource owner together only after the complete operation accepts.
template<class Read,class Sources> Status processOwned(const Request& request,const Read& read,
        Dependencies<Sources>& owners,Journal& journal,Context* output=nullptr)noexcept {
    auto pending=owners;auto words=journal;Context next;const auto status=process(request,read,pending,words,&next);
    if(status!=Status::applied)return status;
    const auto resource=pending.synchronize(read,words);if(resource!=wave_cache::Status::applied)return resource==wave_cache::Status::missingWord?Status::missingWord:Status::invalidSequence;
    owners=std::move(pending);journal=words;if(output)*output=next;return status;
}
template<class Read,class Sources> Status processOwnedKernel(Kernel kernel,arpeggiator::Registers input,
        const Read& read,Dependencies<Sources>& owners,Journal& journal,
        arpeggiator::Registers* output=nullptr,unsigned physical=0,Word control=0)noexcept {
    auto pending=owners;auto words=journal;arpeggiator::Registers next;
    const auto status=processKernel(kernel,input,read,pending,words,&next,physical,control);
    if(status!=Status::applied)return status;
    const auto resource=pending.synchronize(read,words);if(resource!=wave_cache::Status::applied)return resource==wave_cache::Status::missingWord?Status::missingWord:Status::invalidSequence;
    owners=std::move(pending);journal=words;if(output)*output=next;return status;
}
template<class Read,class Sources> arpeggiator::Status processArpeggiator(arpeggiator::Operation operation,
        arpeggiator::Registers input,const Read& read,Dependencies<Sources>& owners,Journal& journal,
        Word flags=0,arpeggiator::Registers* output=nullptr)noexcept {
    auto pending=owners;auto words=journal;Consumer<Dependencies<Sources>> consume{pending};arpeggiator::Registers next;
    const auto status=arpeggiator::process(operation,input,read,consume,words,flags,&next);
    if(status!=arpeggiator::Status::applied)return status;
    const auto resource=pending.synchronize(read,words);if(resource!=wave_cache::Status::applied)return resource==wave_cache::Status::missingWord?arpeggiator::Status::missingWord:arpeggiator::Status::invalidSequence;
    owners=std::move(pending);journal=words;if(output)*output=next;return status;
}
template<class Read,class Sources> Status processQueue(unsigned cursor,arpeggiator::Registers input,
        const Read& read,Dependencies<Sources>& owners,Journal& journal,
        unsigned* outputCursor=nullptr,arpeggiator::Registers* output=nullptr)noexcept {
    auto pendingOwners=owners;auto pending=journal;
    Machine<Read,Dependencies<Sources>> machine(read,pendingOwners,pending,
        {Endpoint::clearNotes,input.part,input.partY,0,input.pitch,input.velocity,0,input.context},input.context);
    const auto next=machine.queuedEvents(cursor);
    if(machine.status==Status::applied){
        const auto resource=pendingOwners.synchronize(read,pending);if(resource!=wave_cache::Status::applied)return resource==wave_cache::Status::missingWord?Status::missingWord:Status::invalidSequence;
        owners=std::move(pendingOwners);journal=pending;if(outputCursor)*outputCursor=next;if(output)*output=machine.registers();}
    return machine.status;
}
template<class Read,class Sources> Status processDirect(bool on,unsigned actualR1,arpeggiator::Registers input,
        const Read& read,Dependencies<Sources>& owners,Journal& journal,
        std::optional<I> originalB={},arpeggiator::Registers* output=nullptr)noexcept {
    if(actualR1>0xbffff-0x3f)return Status::invalidInput;auto pendingOwners=owners;auto pending=journal;
    Machine<Read,Dependencies<Sources>> machine(read,pendingOwners,pending,
        {Endpoint::clearNotes,input.part,input.partY,0,input.pitch,input.velocity,0,input.context},input.context);
    if(on)machine.directOn(actualR1,originalB);else machine.directOff(actualR1);
    if(machine.status==Status::applied){
        const auto resource=pendingOwners.synchronize(read,pending);if(resource!=wave_cache::Status::applied)return resource==wave_cache::Status::missingWord?Status::missingWord:Status::invalidSequence;
        owners=std::move(pendingOwners);journal=pending;if(output)*output=machine.registers();}return machine.status;
}
} // namespace virion::ti2::note_owner
