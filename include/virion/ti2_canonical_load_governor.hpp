#pragma once
#include <virion/ti2_canonical_quality.hpp>
#include <virion/ti2_canonical_retirement.hpp>
// Native ordinary-mode P548EA control body, prefix through54902 and resume.
// The executing owner supplies coherent physical RAM and R7; this module does
// not advance peripheral time or infer an IRQ. delayNops is the literal busy
// loop count, not complete CPU cost. A paused prefix must publish before its
// caller admits genuine events and supplies the next R7 observation.
namespace virion::ti2::canonical_load_governor {
using Registers=canonical_registers::State;using Journal=program_context::Journal;
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedCall,budgetExceeded};
enum class Entry {service548EA,prefix548EA,resume54902};
struct Frontier {unsigned nextEntry=0;unsigned delayNops=0;unsigned steals=0;unsigned loads=0;unsigned qualityRequests=0;};
template<class Read,class Writes>class Machine:public canonical_activation::Machine<Read,Writes> {
    using Base=canonical_activation::Machine<Read,Writes>;
public:
    using Base::r;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::bits;using Base::stored;using Base::wrap;
    Status issue=Status::applied;Frontier frontier;unsigned remaining=0;
    Machine(const Read& read,Writes& writes,Registers& registers,unsigned maximumSteals):Base{read,writes,registers},remaining(maximumSteals){}
    Status result()const noexcept {
        using S=linked_shrink::Status;const auto s=this->status;
        return s==S::applied?issue:s==S::missingWord?Status::missingWord:s==S::invalidAddress?Status::invalidAddress:s==S::unsupportedAddressing?Status::unsupportedAddressing:s==S::capacity?Status::capacity:Status::invalidInput;
    }
    bool good()const noexcept{return result()==Status::applied;}
    void quality(unsigned entry)noexcept {
        if(!good())return;
        const auto result=canonical_quality::process(entry,r,this->original,this->writes);using S=canonical_quality::Status;
        if(result&&entry==0x54a35)++frontier.loads;
        if(!result)issue=result.status==S::missingWord?Status::missingWord:result.status==S::capacity?Status::capacity:result.status==S::invalidAddress?Status::invalidAddress:result.status==S::unsupportedAddressing?Status::unsupportedAddressing:result.status==S::invalidInput?Status::invalidInput:Status::unsupportedCall;
    }
    void budget(canonical_budget::Entry entry)noexcept {
        if(!good())return;
        const auto result=canonical_budget::process(entry,r,this->original,this->writes);using S=canonical_budget::Status;
        if(result==S::applied&&entry==canonical_budget::Entry::workLimit56268)++frontier.qualityRequests;
        if(result!=S::applied)issue=result==S::missingWord?Status::missingWord:result==S::capacity?Status::capacity:result==S::invalidAddress?Status::invalidAddress:result==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;
    }
    void steal()noexcept {
        if(!good())return;if(!remaining){issue=Status::budgetExceeded;return;}--remaining;
        const auto result=canonical_retirement::process(canonical_retirement::Entry::steal544EE,r,this->original,this->writes);using S=canonical_retirement::Status;
        if(result!=S::applied){issue=result==S::missingWord?Status::missingWord:result==S::capacity?Status::capacity:result==S::invalidAddress?Status::invalidAddress:result==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return;}
        ++frontier.steals;
    }
    void prefix()noexcept {
        r.a=I(get(0x55248))*q;r.x0=0x300000;const bool low=r.a<=I(r.x0)*q;r.b=I(get(0x548d8))*q;
        if(low&&r.b<=0){r.y0=y(0x4a);r.a=2*I(0x61a)*r.y0;if(r.a<0)r.a=wrap(-r.a);frontier.delayNops=bits(wave_cache::transfer(r.a));}
        r.a=I(get(0x55248))*q;r.x0=get(0x545fc);r.a=wrap(r.a-I(r.x0)*q);put(0x548ce,wave_cache::transfer(r.a));frontier.nextEntry=0x54902;
    }
    void slewA()noexcept {r.a=wrap(r.a-2*I(r.x1)*r.y0);r.a=wrap(r.a+2*I(r.x1)*r.x0);}
    void slewB()noexcept {r.b=wrap(r.b-2*I(r.x1)*r.y0);r.b=wrap(r.b+2*I(r.x1)*r.x0);}
    void high()noexcept {
        r.x0=0x10000;put(0x543ce,r.x0);r.x0=-0x10000;put(0x545fb,r.x0);
        r.b=I(get(0x548cf))*q;r.x0=get(0x548d0);r.b=wrap(r.b-I(r.x0)*q);r.y0=get(0x548d1);r.a=I(r.y0)*q;r.x1=get(0x548e0);r.x0=wave_cache::transfer(r.b);slewA();if(r.a<0)r.a=0;put(0x548d1,wave_cache::transfer(r.a));
        r.b=wrap(I(get(0x548ce))*q-I(0x400000)*q);r.x0=0x400000;r.a=r.b;const bool negative=r.a<0;if(negative)r.a=0;if(!negative&&r.a>0)r.b=0;
        const auto oldA=wave_cache::transfer(r.a);r.b=wrap(r.b+I(r.x0)*q);r.x0=oldA;r.a=wrap(2*I(r.x0)*r.x0);r.a=dsp_lab::runtime::detail::floorShiftI64<2>(r.a);
        r.b=wrap(r.b+r.a);r.y0=get(0x548cf);r.a=I(r.y0)*q;r.x1=get(0x548df);r.x0=wave_cache::transfer(r.b);slewA();r.x0=0x410000;r.b=I(get(0x548d0))*q;if(r.b>I(r.x0)*q)r.a=r.b;put(0x548cf,wave_cache::transfer(r.a));
        for(;;){
            r.x0=get(0x548d8);r.a=wrap(r.a+I(r.x0)*q);r.x0=get(0x548db);r.a=wrap(r.a+I(r.x0)*q);r.x0=get(0x548d9);r.a=wrap(r.a-I(r.x0)*q);r.x0=get(0x548da);r.a=wrap(r.a-I(r.x0)*q);r.x0=0x400000;
            if(r.a<I(r.x0)*q||!good())break;
            steal();const bool success=r.a!=0;r.a=I(get(0x548cf))*q;if(!success||!good())break;
        }
        put(0x548cf,wave_cache::transfer(r.a));r.y0=get(0x548d4);r.b=I(r.y0)*q;r.x1=get(0x548e0);r.x0=wave_cache::transfer(r.a);slewB();if(r.a<r.b)r.a=r.b;put(0x548d4,wave_cache::transfer(r.a));
    }
    void tail()noexcept {
        r.y0=get(0x548ce);r.x0=8;r.a=I(0x548e1)*q;r.a=wrap(r.a+2*I(r.y0)*r.x0);budget(canonical_budget::Entry::interpolate1A8);put(0x548d6,wave_cache::transfer(r.a));
        r.b=I(get(0x548d8))*q;r.a=I(get(0x548d0))*q;if(r.b>0){r.b=wrap(I(std::uint64_t(r.b)<<3));r.a=wrap(r.a+r.b);r.x0=get(0x548db);r.a=wrap(r.a+I(r.x0)*q);r.b=I(get(0x548d6))*q;if(r.b<r.a)r.b=r.a;put(0x548d6,wave_cache::transfer(r.b));}
        r.b=I(get(0x548cf))*q;r.a=0;r.x0=0x3c0000;if(r.b>=I(r.x0)*q)budget(canonical_budget::Entry::workLimit56268);
        r.a=I(get(0x5413c))*q;
        for(unsigned visit=0;visit<64&&good();++visit){r.x0=0x10000;const auto magnitude=r.a<0?-r.a:r.a;if(magnitude<=I(r.x0)*q)break;r.a=dsp_lab::runtime::detail::floorShiftI64<1>(r.a);}
        put(0x5413c,wave_cache::transfer(r.a));r.a=I(get(0x5413c))*q;r.b=I(get(0x548ce))*q;r.x1=0x700000;r.x0=-0x800000;if(r.b>I(r.x1)*q)r.a=I(r.x0)*q;
        r.b=I(get(0x54144))*q;r.x0=-0x800000;if(r.b)r.a=I(r.x0)*q;put(0x5413c,wave_cache::transfer(r.a));
        const bool special=r.a==I(r.x0)*q;r.b=I(get(0x548d6))*q;r.x1=0x400000;if(special)r.b=I(r.x1)*q;put(0x548d6,wave_cache::transfer(r.b));r.x0=0;put(0x548da,r.x0);frontier.nextEntry=0;
    }
    void resume()noexcept {
        budget(canonical_budget::Entry::ringMeter55267);
        r.b=wrap(I(get(0x548ce))*q-I(0x400000)*q);r.x0=0x400000;if(r.b>0)r.a=wrap(r.a-r.b);r.y0=get(0x548d2);r.x0=wave_cache::transfer(r.a);r.a=I(r.y0)*q;r.x1=get(0x548e0);slewA();put(0x548d2,wave_cache::transfer(r.a));put(0x548d3,wave_cache::transfer(r.a));
        r.a=I(get(0x548d4))*q;r.x0=0x300000;bool goHigh=r.a>=I(r.x0)*q;
        if(!goHigh){
            r.x0=0x100;put(0x543ce,r.x0);r.a=I(get(0x545fb))*q;r.x0=get(0x54131);if(r.a<0)r.a=I(r.x0)*q;put(0x545fb,wave_cache::transfer(r.a));
            r.b=I(get(0x548ce))*q;r.x0=0x400000;r.y0=get(0x548cf);if(r.b>I(r.x0)*q)r.b=I(r.x0)*q;r.a=I(r.y0)*q;r.x1=get(0x548df);r.x0=wave_cache::transfer(r.b);slewA();r.x0=get(0x548d8);r.a=wrap(r.a+I(r.x0)*q);r.x0=get(0x548db);r.a=wrap(r.a+I(r.x0)*q);put(0x548cf,wave_cache::transfer(r.a));
            r.a=I(get(0x548d0))*q;r.x0=get(0x548d8);r.a=wrap(r.a+I(r.x0)*q);r.x0=get(0x548db);r.a=wrap(r.a+I(r.x0)*q);r.x0=0x300000;
            if(r.a<I(r.x0)*q){
                r.y0=get(0x548d4);r.b=I(r.y0)*q;r.x1=get(0x548e0);r.x0=wave_cache::transfer(r.a);slewB();if(r.a<r.b)r.a=r.b;put(0x548d4,wave_cache::transfer(r.a));quality(0x54a35);
            }else{
                r.a=I(0x400000)*q;put(0x548d4,wave_cache::transfer(r.a));quality(0x54a35);r.a=I(get(0x548d0))*q;r.x0=0x80000;r.a=wrap(r.a+I(r.x0)*q);put(0x548cf,wave_cache::transfer(r.a));goHigh=true;
            }
        }
        if(goHigh&&good())high();if(good())tail();
    }
};
template<class Read,class Writes=Journal>
Status process(Entry entry,Registers& registers,const Read& read,Writes& writes,Frontier& frontier,unsigned maximumSteals=1024)noexcept {
    if(entry!=Entry::service548EA&&entry!=Entry::prefix548EA&&entry!=Entry::resume54902)return Status::invalidInput;
    for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
    for(auto v:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(v))return Status::invalidInput;
    if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
    auto returned=registers;auto pending=writes;Machine<Read,Writes> machine{read,pending,returned,maximumSteals};
    if(entry!=Entry::resume54902)machine.prefix();if(entry!=Entry::prefix548EA&&machine.good())machine.resume();
    const auto result=machine.result();if(result!=Status::applied)return result;registers=returned;writes=pending;frontier=machine.frontier;return Status::applied;
}
} // namespace virion::ti2::canonical_load_governor
