#pragma once

#include "ti2_analog_boost_word.hpp"
#include "ti2_canonical_budget_primitives.hpp"
#include "ti2_canonical_filter_coefficient_nodes.hpp"
#include "ti2_canonical_fixed_filter_nodes.hpp"
#include "ti2_canonical_program_supervisor.hpp"
#include "ti2_gain_buffer.hpp"

namespace virion::ti2::canonical_main_output_nodes {
using canonical_program_supervisor::Registers;
using canonical_program_supervisor::Result;
using canonical_program_supervisor::Status;
using canonical_clock::I;
using canonical_clock::Space;
using canonical_clock::Word;

namespace detail {
using canonical_clock::detail::bits;
using canonical_clock::detail::raw;
using canonical_clock::detail::transfer;
using canonical_clock::detail::unit;
using canonical_clock::detail::wrap;

template<class NodeStatus>
Status filterStatus(NodeStatus status) noexcept {
    if(status==NodeStatus::applied)return Status::applied;
    if(status==NodeStatus::missingWord)return Status::missingWord;
    if(status==NodeStatus::invalidAddress)return Status::invalidAddress;
    if(status==NodeStatus::capacity)return Status::capacity;
    if(status==NodeStatus::unsupportedAddressing)return Status::unsupportedAddressing;
    return Status::invalidInput;
}

inline Status memoryStatus(canonical_clock::Status status) noexcept {
    using MemoryStatus=canonical_clock::Status;
    if(status==MemoryStatus::applied)return Status::applied;
    if(status==MemoryStatus::invalidAddress)return Status::invalidAddress;
    if(status==MemoryStatus::capacity)return Status::capacity;
    if(status==MemoryStatus::missingWord)return Status::missingWord;
    return Status::invalidInput;
}

template<class Read,class Writes>
Status interpolate(Registers& r,const Read& read,Writes& writes) noexcept {
    if((r.m[3]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
    if(r.r[3]>=0xc0000-4)return Status::invalidAddress;
    canonical_clock::detail::IO<Read,Writes> memory{read,writes};
    r.r[0]=bits(memory.get(Space::x,r.r[3]));
    r.r[1]=bits(memory.get(Space::x,r.r[3]+1));
    r.r[2]=bits(memory.get(Space::x,r.r[3]+2));
    r.r[4]=bits(memory.get(Space::x,r.r[3]+3));
    r.r[5]=bits(memory.get(Space::x,r.r[3]+4));
    r.r[3]+=5;
    r.y1=memory.get(Space::x,r.r[0]);
    r.x0=memory.get(Space::x,r.r[1]);
    r.x1=memory.get(Space::x,r.r[2]);
    if(memory.status!=canonical_clock::Status::applied)return memoryStatus(memory.status);
    r.a=dsp_lab::runtime::interpolateSigned24Accumulator(r.x0,r.x1,r.y1);
    memory.put(Space::x,r.r[4],transfer(r.a));
    return memoryStatus(memory.status);
}

template<class Read,class Writes>
Status analogBoost(Registers& r,const Read& read,Writes& writes) noexcept {
    namespace shape=analog_boost_word::detail;
    if((r.m[3]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
    if(r.r[3]>=0xc0000-2)return Status::invalidAddress;
    canonical_clock::detail::IO<Read,Writes> memory{read,writes};
    r.r[0]=bits(memory.get(Space::x,r.r[3]));
    r.r[1]=bits(memory.get(Space::x,r.r[3]+1));
    r.r[5]=bits(memory.get(Space::x,r.r[3]+2));
    r.r[3]+=3;
    const auto amount=memory.get(Space::x,r.r[0]);
    const auto tune=memory.get(Space::y,r.r[1]);
    if(memory.status!=canonical_clock::Status::applied)return memoryStatus(memory.status);
    const auto drive=shape::driveWords(amount,tune);
    r.a=shape::shapeCoordinate(drive[1]);
    auto status=filterStatus(canonical_budget::process(canonical_budget::Entry::interpolate1A8,r,read,writes));
    if(status!=Status::applied)return status;
    r.y1=shape::shapeWord(r.a);
    r.a=shape::shapeCoordinate(drive[0]);
    status=filterStatus(canonical_budget::process(canonical_budget::Entry::interpolate1A8,r,read,writes));
    if(status!=Status::applied)return status;
    r.y0=shape::shapeWord(r.a);
    r.x0=memory.get(Space::y,0x39);
    r.x1=memory.get(Space::y,0x38);
    const auto feed=shape::feedAccumulators(r.x0,r.x1,r.y0,r.y1);
    r.a=feed[0];
    r.b=feed[1];
    memory.put(Space::y,0x38,transfer(r.a));
    memory.put(Space::y,0x39,transfer(r.b));
    return memoryStatus(memory.status);
}

template<class Read,class Writes>
Status coefficients(Registers& r,const Read& read,Writes& writes) noexcept {
    namespace nodes=canonical_filter_coefficient_nodes;
    canonical_clock::detail::IO<Read,Writes> memory{read,writes};
    if(r.r[3]>=0xc0000-3)return Status::invalidAddress;
    const auto frequency=bits(memory.get(Space::x,r.r[3]));
    const auto gainAddress=bits(memory.get(Space::x,r.r[3]+1));
    const auto callback=bits(memory.get(Space::x,r.r[3]+2));
    const auto next=bits(memory.get(Space::x,r.r[3]+3));
    const auto gain=memory.get(Space::x,gainAddress);
    if(memory.status!=canonical_clock::Status::applied)return memoryStatus(memory.status);
    constexpr unsigned callbackFlag=0x400000,highpass=0x594cd;
    const auto callee=callback&callbackFlag?callback&~callbackFlag:next;
    if(callee!=next&&callee!=highpass)return Status::unsupportedGraph;

    nodes::Result output;
    const auto status=filterStatus(nodes::process(nodes::Entry::firstOrder,
        {r.r[3],r.m},read,writes,output));
    if(status!=Status::applied)return status;
    const auto term=output.firstOrder;
    r.r[0]=frequency;
    r.r[2]=gainAddress;
    r.r[3]=output.r3;
    r.r[4]=callee;
    r.r[5]=output.nextEntry;
    r.r[6]=0x5988e + 130 + term.index;
    r.n[6]=128;
    r.x0=term.x0;
    r.x1=term.x1;
    r.y0=term.fraction;
    r.y1=gain;
    r.a=callee==next?I(r.x1)*unit:2*I(gain)*r.x1;
    r.b=callee==next?I(r.x0)*unit:-r.a;
    return Status::applied;
}

template<class Read,class Writes>
Status firstOrder(Registers& r,const Read& read,Writes& writes) noexcept {
    namespace nodes=canonical_fixed_filter_nodes;
    const unsigned record=r.r[3];
    nodes::Result output;
    const nodes::Context context{record,{r.m[0],r.m[1],r.m[2],r.m[3]}};
    const auto status=filterStatus(nodes::process(nodes::Entry::firstOrder,context,read,writes,output));
    if(status!=Status::applied)return status;

    canonical_clock::detail::IO<Read,Writes> memory{read,writes};
    const auto offset=bits(memory.get(Space::y,0x27));
    const auto lastInput=memory.get(Space::x,record+2);
    const auto feedback=memory.get(Space::y,0x3a);
    if(memory.status!=canonical_clock::Status::applied)return memoryStatus(memory.status);
    r.r[1]=output.source+output.frames;
    r.r[2]=output.destination+output.frames;
    r.r[3]=output.r3;
    r.r[5]=output.nextEntry;
    r.r[6]=0x39;
    r.n[0]=output.frames/2-1;
    r.n[1]=r.n[2]=offset;
    r.m[6]=r.m[0];
    // The filter rounds with double scaling. Its two accumulators retain
    // one fewer fractional bit than the transferred sample words.
    r.a=I(output.firstOrderTerminal[0])*(unit/2);
    r.b=I(output.firstOrderTerminal[1])*(unit/2);
    r.x0=lastInput;
    r.x1=transfer(2*r.a);
    r.y0=feedback;
    return Status::applied;
}

template<class Read,class Writes>
Status gain(Registers& r,const Read& read,Writes& writes) noexcept {
    namespace rt=dsp_lab::runtime;
    for(unsigned index:{0u,2u,3u})
        if((r.m[index]&0xffffu)!=0xffffu)return Status::unsupportedAddressing;
    const unsigned record=r.r[3];
    if(record>=0xc0000-4)return Status::invalidAddress;
    canonical_clock::detail::IO<Read,Writes> memory{read,writes};
    const auto prefix=memory.get(Space::y,0x27);
    const auto shift=memory.get(Space::y,0x20);
    const auto count=memory.get(Space::y,0x24);
    const auto targetAddress=bits(memory.get(Space::x,record));
    const auto source=bits(memory.get(Space::x,record+1));
    const auto destination=bits(memory.get(Space::x,record+2));
    const auto target=memory.get(Space::x,targetAddress);
    const auto previous=memory.get(Space::x,record+3);
    if(memory.status!=canonical_clock::Status::applied)return memoryStatus(memory.status);
    if(count<1||count>511||shift<0||shift>9)return Status::invalidInput;
    const unsigned frames=unsigned(count)+1;

    Word lastInput=0;
    const auto get=[&](unsigned at){
        const auto value=memory.read(Space::x,at);
        if(value)lastInput=*value;
        return value;
    };
    const auto store=[&](unsigned at,Word value){
        memory.put(Space::x,at,value);
        return memory.status==canonical_clock::Status::applied;
    };
    gain_buffer::Result output;
    const auto applied=gain_buffer::dry(record,{frames,unsigned(shift),prefix},get,store,output);
    if(memory.status!=canonical_clock::Status::applied)return memoryStatus(memory.status);
    if(!applied)return Status::invalidInput;
    r.r[0]=source;
    r.r[1]=targetAddress;
    r.r[2]=destination;
    r.r[3]=output.recordEnd;
    r.r[5]=output.continuation;
    r.r[6]=unsigned(count);
    r.n[0]=r.n[2]=bits(prefix);
    r.x1=0x7ffff0;
    if(target>=r.x1&&previous>=r.x1)r.n[1]=bits(-target);
    if(output.bypass){
        r.a=-I(target)*unit;
        r.b=I(previous)*unit;
        r.x0=shift;
        r.y0=raw(source);
        return Status::applied;
    }

    // Recover the terminal registers from the same retained gain law.
    // After the first increment, the remaining increments use its Y0 word.
    const auto initial=previous==-0x800000?target:previous;
    const auto first=I(initial-target)*(unit>>unsigned(shift));
    const auto step=transfer(first);
    const auto beforeLast=wrap(-I(initial)*unit+first+I(frames-2)*step*unit);
    r.r[0]=gain_buffer::offset(source,I(prefix)+frames);
    r.r[2]=gain_buffer::offset(destination,I(prefix)+frames-1);
    r.x0=lastInput;
    r.y0=step;
    r.y1=transfer(beforeLast);
    r.a=I(rt::roundShiftEvenClampI64x2<23,32>({-I(lastInput)*r.y1,0})[0])*unit;
    r.b=wrap(beforeLast+I(step)*unit);
    return Status::applied;
}
} // namespace detail

// The compiled graph authenticates the relocated entry. This layer returns
// its live continuation and complete address/data/accumulator scratch. Word
// histories and audio stay in the existing native node kernels.
template<class Read,class Writes>
Result process(unsigned body,Registers& registers,const Read& read,Writes& writes) noexcept {
    auto returned=registers;
    auto pending=writes;
    auto status=Status::unsupportedGraph;
    switch(body){
    case 0x594a8:status=detail::coefficients(returned,read,pending);break;
    case 0x59525:status=detail::firstOrder(returned,read,pending);break;
    case 0x5af5f:status=detail::gain(returned,read,pending);break;
    case 0x5ba12:status=detail::interpolate(returned,read,pending);break;
    case 0x57c8d:status=detail::analogBoost(returned,read,pending);break;
    }
    if(status!=Status::applied)return {status,body};
    registers=returned;
    writes=pending;
    return {status,body,returned.r[5]};
}
} // namespace virion::ti2::canonical_main_output_nodes
