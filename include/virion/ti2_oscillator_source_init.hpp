#pragma once
#include "ti2_quality_owner.hpp"
#include "ti2_phase_history.hpp"
#include "ti2_part_control_owner.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>
#include <algorithm>
#include <array>
#include <istream>
#include <string>

namespace virion::ti2::oscillator_init {
using Word=std::int32_t;
namespace rt=dsp_lab::runtime;
constexpr std::int64_t unit=std::int64_t{1}<<24;
inline bool word(Word v)noexcept{return v>=-8388608&&v<=8388607;}
inline Word transfer(std::int64_t a)noexcept{return rt::floorShiftClampI64x2<24,24>({a,0})[0];}
// Private ORIGINAL Y-memory epoch, including any reached mutable global cells.
// The backend must synchronize such cells before each visit; loader extraction
// alone is not a universal live epoch. Missing words are unavailable, not zeros.
struct Tables {
    static constexpr unsigned first=0x46900,count=0x500;
    std::array<Word,count> values{};
    std::array<bool,count> present{};
    bool valid()const noexcept {for(unsigned i=0;i<count;++i)if(present[i]&&!word(values[i]))return false;return true;}
    std::optional<std::int64_t> lookup(std::int64_t coordinate)const noexcept {
        const auto address=rt::detail::floorShiftI64<24>(coordinate);
        if(address<first||address>=first+count-1)return {};
        const auto index=unsigned(address)-first;
        if(!present[index]||!present[index+1]||!word(values[index])||!word(values[index+1]))return {};
        const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
        return rt::interpolateSigned24Accumulator(values[index],values[index+1],fraction);
    }
};
inline bool loadTables(std::istream& input,Tables& result) {
    std::string magic;unsigned version=0,count=0;
    if(!(input>>magic>>version>>count)||magic!="VirionOscillatorInit"||version!=1||count>Tables::count)return false;
    Tables next;
    for(unsigned i=0;i<count;++i) {
        unsigned address;std::int64_t value;
        if(!(input>>address>>value)||address<Tables::first||address>=Tables::first+Tables::count||value< -8388608||value>8388607)return false;
        const auto index=address-Tables::first;if(next.present[index])return false;
        next.present[index]=true;next.values[index]=Word(value);
    }
    input>>std::ws;if(!input.eof()||!next.valid())return false;
    result=next;return true;
}
// Cells shared with quality_owner::Physical are passed by reference below;
// there is no second X26/X18/X15/Y15/X16/Y16/X23 history in this owner.
struct Physical {
    Word x17=0,x19=0,y19=0,x1A=0,x1D=0,x1E=0,y1E=0,y18=0,y20=0,y23=0;
    Word y26=0,x27=0,y27=0,x28=0,y28=0,x29=0,y29=0,y2C=0,y2E=0;
    bool valid()const noexcept {for(auto w:{x17,x19,y19,x1A,x1D,x1E,y1E,y18,y20,y23,y26,x27,y27,x28,y28,x29,y29,y2C,y2E})if(!word(w))return false;return true;}
};
// One canonical external59-word bank; X/Y at equal offsets alias.
using Expanded=part_control::Expanded;
struct Voice {quality_owner::Physical* shared=nullptr;Physical* physical=nullptr;Expanded* expanded=nullptr;
    bool valid()const noexcept{return shared&&physical&&expanded&&shared->valid()&&physical->valid()&&expanded->valid();}};
struct Inputs {
    Word partX111=0,partXF=0,partXMinusB=0,partXMinus8=0,partXMinusA=0;
    Word partY118=0,partYC=0,partY12=0;
    Word partX0=0,partX1=0,partX6=0,partX12=0,partXMinus40=0;
    Word partY0=0,partY1=0,partY6=0;
    Word rateX484B7=0,globalX48159=0,globalX4815D=0,globalX48161=0,globalX48165=0;
    Word registerY1=0,triggerX49238=0,previousX49239=0,sharedY30=0;
    std::uint32_t partX20=0;
    bool valid()const noexcept {
        for(auto w:{partX111,partXF,partXMinusB,partXMinus8,partXMinusA,partY118,partYC,partY12,
            partX0,partX1,partX6,partX12,partXMinus40,partY0,partY1,partY6,rateX484B7,
            globalX48159,globalX4815D,globalX48161,globalX48165,registerY1,triggerX49238,previousX49239,sharedY30})if(!word(w))return false;
        return partX20<=0xffffff;
    }
};
struct PartState {Word yMinusB=0;};
struct Global {Word y46AC1=0,y46AC2=0;};
// P91C, called at actual global P56361, never inferred from host blocks.
inline void beginExcitationEpoch(Global& global)noexcept {global={};}
enum class Status {applied,invalidInput,missingResource,missingSharedOwner};
// P4FA95 + P4FB6C..8B. Free-phase cells survive when authored phase is zero.
inline void initializePhase(quality_owner::Physical& q,Physical& p,Expanded& e,const Inputs& in)noexcept {
    if(in.triggerX49238<=0)return;
    e.at(0x2)=e.at(0x3)=0;
    if(in.partXF) {
        e.at(0x0)=0x400000;
        e.at(0x5)=transfer(-2*(std::int64_t(in.partXF)-0x400000)*unit);
    }
    q.x23=q.x18=q.x15=q.y15=q.x16=q.y16=0;
    p.y18=p.x19=p.y19=p.x1E=p.y1E=0;p.y23=in.partYC;
    if(in.partXF) {
        p.x1A=0x7fffff;p.y20=transfer(2*(std::int64_t(in.partXF)-0x400000)*unit);
        p.x17=p.x1D=0x400000;
    }
}
// Complete P4FB02 ordinary/shared initializer and exact type2 short return.
// R1/R4 part data and original entry Y1 are literal dispatched words.
template<class Lookup> inline Status initializePitchWith(Voice voice,PartState& part,const Inputs& in,const Lookup& tables,Voice peer={})noexcept {
    if(!voice.valid()||!in.valid()||!word(part.yMinusB))return Status::invalidInput;
    auto q=*voice.shared;auto p=*voice.physical;auto e=*voice.expanded;
    if(in.partX111==0x20000){p.y2C=0x40000;*voice.physical=p;return Status::applied;}
    if(in.sharedY30<0)return Status::applied;
    if(in.sharedY30>0&&(!peer.valid()||peer.shared==voice.shared||peer.physical==voice.physical||peer.expanded==voice.expanded))return Status::missingSharedOwner;
    const auto target=transfer(std::int64_t(0x362d0)*unit+(std::int64_t(in.registerY1)+in.rateX484B7)*1048576);
    Word previous=in.partXMinusB;
    if(in.partY118) {
        previous=Word(dsp_lab::sign_extend(std::uint32_t(q.x26)&0xbfffffu,24));
        if(in.previousX49239!=-0x20000&&in.triggerX49238>0)previous=in.partXMinusB;
        if(in.previousX49239==-0x20000||in.triggerX49238>0)
            if(!(std::uint32_t(in.partY118)&0x10000u))previous=target;
    }
    q.x26=Word(dsp_lab::sign_extend((std::uint32_t(previous)|0x400000u)&0xffffffu,24));
    p.x27=target;p.y27=transfer(rt::detail::floorShiftI64<4>((std::int64_t(target)-previous)*unit));
    const auto first=std::int64_t(0x46aaa)*unit+rt::detail::floorShiftI64<19>(std::int64_t(in.globalX48159)*(std::int64_t(in.partXMinus8)+2*in.registerY1-2*0x3c0000));
    const auto lookup1=tables.lookup(first);if(!lookup1)return Status::missingResource;
    p.y28=transfer(*lookup1);p.x28=Word(rt::detail::floorShiftI64<2>(p.y2E));
    const auto second=std::int64_t(0x46aa2)*unit+rt::detail::floorShiftI64<18>(2*std::int64_t(0x2aaaaa)*(2*std::int64_t(in.registerY1)+in.partXMinus8));
    const auto lookup2=tables.lookup(second);if(!lookup2)return Status::missingResource;
    const auto control=transfer(*lookup2*128);
    p.y29=in.globalX48161?transfer(2*std::int64_t(control)*in.globalX4815D):0;
    initializePhase(q,p,e,in);
    if(in.sharedY30>0) {
        auto pq=*peer.shared;auto pp=*peer.physical;auto pe=*peer.expanded;
        pq.x26=q.x26;pp.y26=p.y26;pp.x27=p.x27;pp.y27=p.y27;
        pp.x28=p.x28;pp.y28=p.y28;pp.x29=p.x29;pp.y29=p.y29;
        initializePhase(pq,pp,pe,in);
        *peer.shared=pq;*peer.physical=pp;*peer.expanded=pe;
    }
    part.yMinusB=target;*voice.shared=q;*voice.physical=p;*voice.expanded=e;return Status::applied;
}
inline Status initializePitch(Voice voice,PartState& part,const Inputs& in,const Tables& tables,Voice peer={})noexcept {
    return initializePitchWith(voice,part,in,tables,peer);
}
// Complete P4FD85, including its global early return and ordinary/no-Split gate.
template<class Lookup> inline Status initializeNoiseWith(Expanded& expanded,Global& global,const Inputs& in,const Lookup& tables)noexcept {
    if(!expanded.valid()||!in.valid()||!word(global.y46AC1))return Status::invalidInput;
    auto e=expanded;auto g=global;
    if(!in.partXF) {
        e.at(0xc)=0;
        if(g.y46AC1>1){expanded=e;return Status::applied;}
        g.y46AC1=transfer((std::int64_t(g.y46AC1)+1)*unit);
    }
    if(in.triggerX49238<=0||in.partX111||in.partX20==0x50201){expanded=e;global=g;return Status::applied;}
    auto coordinate=std::int64_t(0x46996)*unit+48*std::int64_t(in.partY12)+
        rt::detail::floorShiftI64<18>(2*std::int64_t(in.globalX48165)*(2*std::int64_t(in.registerY1)+in.partXMinus8+in.partXMinusA));
    coordinate=std::clamp(coordinate,std::int64_t(0x469a2)*unit,std::int64_t(0x469b8)*unit);
    const auto slope=tables.lookup(coordinate);if(!slope)return Status::missingResource;
    e.at(0xd)=transfer(-*slope);
    auto mix=std::int64_t(in.partX0);
    if(in.partX1>=0x600000&&in.partX6>=0x7f0000)mix=0;
    mix+=in.partY0;
    if(in.partY1>=0x600000&&in.partY6>=0x7f0000)mix-=in.partY0;
    mix=std::min<std::int64_t>(mix,0x200000);
    const auto a=transfer(2*std::int64_t(transfer(mix*unit))*in.partX12);
    const auto attack=transfer(2*std::max<std::int64_t>(0,std::int64_t(in.partXMinus40)-0x100000)*unit);
    const auto gain=transfer(2*std::int64_t(attack)*a);
    auto raw=rt::detail::floorShiftI64<1>(std::int64_t(in.partY12)*unit)+0x400000*unit;
    const auto high=transfer(raw);raw+=std::int64_t(high)*132096;
    const auto curve=tables.lookup(std::int64_t(0x46d05)*unit+std::int64_t(transfer(raw))*64);
    if(!curve)return Status::missingResource;
    e.at(0xc)=transfer(8*std::int64_t(transfer(*curve))*gain);
    expanded=e;global=g;return Status::applied;
}
inline Status initializeNoise(Expanded& expanded,Global& global,const Inputs& in,const Tables& tables)noexcept {
    return initializeNoiseWith(expanded,global,in,tables);
}
// Actual P905/P4FD75 excitation addition into the existing Y:C00 word vector.
// The shared sign history is global Y46AC2, not a per-voice random generator.
// B retains its full accumulator fraction through the complete original loop.
inline Status processExcitation(Expanded& expanded,Global& global,
        std::array<Word,512>& source,unsigned frames)noexcept {
    if(!expanded.valid()||!word(global.y46AC2)||frames<64||frames>512||(frames&(frames-1)))return Status::invalidInput;
    for(unsigned i=0;i<frames;++i)if(!word(source[i]))return Status::invalidInput;
    if(!expanded.at(0xd))return Status::applied;
    auto e=expanded;auto g=global;auto next=source;
    if(e.at(0xd)<0) {
        const bool flip=g.y46AC2<0||(g.y46AC2==0&&source[0]<0);
        if(flip)e.at(0xc)=transfer(-std::int64_t(e.at(0xc))*unit);
        g.y46AC2=e.at(0xc);e.at(0xd)=transfer(-std::int64_t(e.at(0xd))*unit);
    }
    auto b=std::int64_t(e.at(0xc))*unit;auto value=e.at(0xc);
    for(unsigned i=0;i<frames;++i) {
        b-=2*std::int64_t(value)*e.at(0xd);
        next[i]=transfer((std::int64_t(source[i])+value)*unit);
        value=transfer(b);
    }
    e.at(0xc)=value;
    if(value>=-0x100&&value<=0x100)e.at(0xd)=0;
    expanded=e;global=g;source=next;return Status::applied;
}
// Automatic P5305F bridge to the actual same physical/expanded phase cells.
// The four-word noise owner remains canonical; only the helper's actual first
// cell and output are committed, so P922/P4FDF2 can share the remaining cells.
inline bool preparePhase(Voice voice,phase_history::Cache& cache,Word part,
        std::array<Word,4>& sharedNoise,Word& output46AC3)noexcept {
    if(!voice.valid())return false;
    phase_history::PhaseWords phase{voice.physical->x1A,voice.physical->y20,voice.expanded->at(0x5)};
    phase_history::RandomState random(sharedNoise[0],sharedNoise[1],output46AC3);
    if(!cache.admit(part,phase,random).applied)return false;
    voice.physical->x1A=phase.xPhysical1A;voice.physical->y20=phase.yPhysical20;voice.expanded->at(0x5)=phase.xExpanded5;
    sharedNoise[0]=random.current4C000;output46AC3=random.output46AC3;return true;
}
// Actual consecutive P564EA/P564ED cell initialization. No envelope/LFO,
// waveform/vector or part-descriptor production is implied by this join.
inline Status initializeSourceCells(Voice voice,PartState& part,Global& global,
        const Inputs& in,const Tables& tables,Voice peer={})noexcept {
    if(!voice.valid()||!in.valid()||!word(part.yMinusB)||!word(global.y46AC1))return Status::invalidInput;
    auto q=*voice.shared;auto p=*voice.physical;auto e=*voice.expanded;auto ps=part;auto g=global;
    quality_owner::Physical pq;Physical pp;Expanded pe;Voice nextPeer;
    const bool needsPeer=in.sharedY30>0&&in.partX111!=0x20000;
    if(needsPeer) {
        if(!peer.valid()||peer.shared==voice.shared||peer.physical==voice.physical||peer.expanded==voice.expanded)return Status::missingSharedOwner;
        pq=*peer.shared;pp=*peer.physical;pe=*peer.expanded;nextPeer={&pq,&pp,&pe};
    }
    const auto pitch=initializePitch({&q,&p,&e},ps,in,tables,nextPeer);
    if(pitch!=Status::applied)return pitch;
    const auto noise=initializeNoise(e,g,in,tables);if(noise!=Status::applied)return noise;
    *voice.shared=q;*voice.physical=p;*voice.expanded=e;part=ps;global=g;
    if(needsPeer){*peer.shared=pq;*peer.physical=pp;*peer.expanded=pe;}
    return Status::applied;
}
// The authenticated loader P53104 is RTS; no waveform or clock is invented.
inline bool setup53104(std::uint32_t observedInstruction)noexcept{return observedInstruction==0x00000c;}
} // namespace virion::ti2::oscillator_init
