#pragma once
#include "ti2_control_receivers.hpp"
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2::main_graph {
// Original MAIN composition, not native Effects order. Empty means the exact
// selected wrapper has no body nodes; it does not erase its alias ports.
enum class Module : unsigned { globalPre,filterbank,distortion,chorus,postWatch57323,character,globalPost };
struct Choice {
    std::uint32_t wrapper=0,body=0,portCount=0;
    bool empty=false;
    std::array<std::uint32_t,6> ports{};
};
struct Row {
    std::uint32_t site=0,source=0,table=0,raw=0,callback=0,maximum=0;
    std::array<Choice,26> choices{};
};
// This resource is an authenticated constructor-table snapshot. Loader
// extraction is not a claim that OS startup never patches these tables.
// A live owner must supply the resource matching its observed table epoch.
class Resources final {
public:
    static constexpr unsigned wordCount=4+7*(6+26*10),byteSize=4*wordCount;
    static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size) noexcept {
        if(!bytes||size!=byteSize)return std::nullopt;
        constexpr dsp_lab::WordFormat fmt{4,32,dsp_lab::ByteOrder::little};
        unsigned offset=0;
        const auto get=[&](){return std::uint32_t(dsp_lab::read_unsigned_word(bytes,size,offset++,fmt));};
        if(get()!=0x4e4c5047||get()!=1||get()!=7||get()!=26)return std::nullopt;
        Resources r;
        constexpr std::array<unsigned,7> sites{{0x56536,0x56540,0x56548,0x5654f,0x5656e,0x56577,0x5657f}};
        constexpr std::array<unsigned,7> sources{{0x566b0,0x56698,0x5669f,0x566a9,0x5668e,0x566a6,0x566b0}};
        constexpr std::array<unsigned,7> raws{{510,275,228,103,266,282,510}};
        constexpr std::array<unsigned,7> tables{{0x5ee7b,0x576df,0x56b39,0x56e10,0x57323,0x57c74,0x5ee7e}};
        constexpr std::array<unsigned,7> maxima{{1,11,25,6,3,8,1}};
        for(unsigned i=0;i<7;++i) {
            auto& row=r.rows_[i];row.site=get();row.source=get();row.table=get();row.raw=get();row.callback=get();row.maximum=get();
            if(row.site!=sites[i]||row.source!=sources[i]||row.raw!=raws[i]||row.table!=tables[i]||row.maximum!=maxima[i]||!row.callback||row.callback>0xfffff)return std::nullopt;
            for(unsigned j=0;j<26;++j) {
                auto& c=row.choices[j];c.wrapper=get();c.body=get();c.portCount=get();auto empty=get();c.empty=empty!=0;
                for(auto& port:c.ports)port=get();
                if(j>row.maximum) {
                    if(c.wrapper||c.body||c.portCount||empty)return std::nullopt;
                    for(auto port:c.ports)if(port)return std::nullopt;
                } else {
                    if(!c.wrapper||c.wrapper>0xfffff||!c.body||c.body>0xfffff||empty>1||(c.portCount!=2&&c.portCount!=4&&c.portCount!=6))return std::nullopt;
                    for(unsigned k=0;k<6;++k)if(k<c.portCount ? !(c.ports[k]&0x800000)||c.ports[k]>0xffffff : c.ports[k]!=0)return std::nullopt;
                }
            }
        }
        r.valid_=true;return r;
    }
    bool valid()const noexcept{return valid_;}
    const Row& row(Module module)const noexcept{return rows_[unsigned(module)];}
private:
    bool valid_=false;
    std::array<Row,7> rows_{};
};
// Values are actual dispatched receiver coordinates (X566xx), not wet/enable
// proxies. A missing coordinate cannot be replaced by a default preset value.
struct Coordinates {
    std::array<std::optional<std::int32_t>,7> value{};
    std::optional<std::int32_t> enable1F04;
};
struct Selection {Module module{};unsigned selector=0;Choice choice{};};
enum class Stage { ownerService,ringCopy,globalPre,filterbank,distortion,chorus,
                   highpass,commonGain,earlyWatchdog,postWatch57323,
                   classicReverb50C8F,character,globalPost,lateTail,
                   raw511LateDelay,postmix,classicEqPhaser56388,delayReverb=raw511LateDelay }; // legacy enum alias
struct Node {Stage stage;unsigned site;unsigned source;};
// Exact MAIN order; execution gates are retained separately from construction.
inline constexpr std::array<Node,17> orderedNodes{{
    {Stage::ownerService,0x56523,0},{Stage::ringCopy,0x5652d,0x1f50},
    {Stage::globalPre,0x56536,0x566b0},{Stage::filterbank,0x56540,0x56698},
    {Stage::distortion,0x56548,0x5669f},{Stage::classicEqPhaser56388,0x5654e,0},
    {Stage::chorus,0x5654f,0x566a9},
    {Stage::highpass,0x56557,0x4f0bc},{Stage::commonGain,0x56563,0x1f6e},
    {Stage::earlyWatchdog,0x5656b,0x1f4c},{Stage::postWatch57323,0x5656e,0x5668e},
    {Stage::classicReverb50C8F,0x56576,0},{Stage::character,0x56577,0x566a6},
    {Stage::globalPost,0x5657f,0x566b0},{Stage::lateTail,0x56589,0x1f49},
    {Stage::raw511LateDelay,0x5658c,0x566b1},{Stage::postmix,0x565a5,0}
}};
struct Plan {
    std::uint64_t owner=0,generation=0;
    std::array<Selection,7> selections{};
    // Runtime predicates remain predicates: X1F4C/current+previous gates56561;
    // X566B1 gates the separate raw511 signal delay5658C..A2. Neither deletes owner histories.
    static constexpr unsigned earlyWatchSource=0x1f4c,earlyWatchJoin=0x56561;
    static constexpr unsigned raw511LateDelaySource=0x566b1,raw511LateDelayJoin=0x565a3;
    static constexpr unsigned delayReverbSource=raw511LateDelaySource,delayReverbJoin=raw511LateDelayJoin; // legacy aliases
    static constexpr unsigned highpassSite=0x56557,commonGainSite=0x56563;
    static constexpr unsigned earlyWatchdogSite=0x5656b,lateTailSite=0x56589;
};
enum class Status {applied,missingResource,missingMetadata,receiverMismatch,missingCoordinate,invalidCoordinate,invalidOwner};
struct Result {Status status;std::optional<Plan> plan;};
inline Result construct(const Resources& resources,const ti2_control_receivers::Metadata& receivers,
        const Coordinates& coordinates,std::uint64_t owner,std::uint64_t generation)noexcept {
    if(!resources.valid())return {Status::missingResource,{}};
    if(!receivers.valid())return {Status::missingMetadata,{}};
    if(!owner||!generation)return {Status::invalidOwner,{}};
    if(!coordinates.enable1F04)return {Status::missingCoordinate,{}};
    if(*coordinates.enable1F04 < -8388608||*coordinates.enable1F04>8388607)return {Status::invalidCoordinate,{}};
    Plan plan;plan.owner=owner;plan.generation=generation;
    for(unsigned i=0;i<7;++i) {
        const auto module=Module(i);const auto& row=resources.row(module);
        auto binding=receivers.binding(row.raw);
        if(!binding||binding->callback!=row.callback)return {Status::receiverMismatch,{}};
        if(!coordinates.value[i])return {Status::missingCoordinate,{}};
        const auto value=*coordinates.value[i];
        if(value<0||value>8388607)return {Status::invalidCoordinate,{}};
        // P57DFB: ASR16 only at/above #1 (short immediate=0x10000),
        // clamp table maximum, then force selector0 when X1F04 is zero.
        unsigned selector=value>=0x10000?unsigned(value>>16):unsigned(value);
        if(selector>row.maximum)selector=row.maximum;
        if(!*coordinates.enable1F04)selector=0;
        plan.selections[i]={module,selector,row.choices[selector]};
    }
    // The same original X566B0 cell feeds both placements.
    if(coordinates.value[0]!=coordinates.value[6])return {Status::invalidCoordinate,{}};
    return {Status::applied,plan};
}
// P54DFE initializes the cached prior to zero; P54E0B updates it before
// testing current+previous. The addition is accumulator-wide, not signed24
// saturation. This controls execution, never owner-node allocation.
struct GateHistory {
    std::int32_t previous=0;
    std::optional<bool> visit(std::int32_t current) noexcept {
        if(current < -8388608||current>8388607)return std::nullopt;
        const bool execute=std::int64_t(previous)+current!=0;
        previous=current;return execute;
    }
};
// Received equal selectors/programs still request a successor. This counter
// does not reset the current graph, transfer its histories or retire notes.
// Capacity exhaustion is explicit, never a wrapped/reused owner generation.
class Requests final {
public:
    enum class Status { requested,notStructural,exhausted };
    Status programReceived() noexcept {return advance();}
    Status selectorReceived(unsigned raw) noexcept {
        for(auto selector:{103u,228u,266u,275u,282u,510u})if(raw==selector)return advance();
        return Status::notStructural;
    }
    std::uint64_t generation()const noexcept{return generation_;}
private:
    Status advance()noexcept {
        if(generation_==UINT64_MAX)return Status::exhausted;
        ++generation_;return Status::requested;
    }
    std::uint64_t generation_=0;
};
// Exact simple selector receiver bodies, after ingress has dispatched them.
// 228 and510 have owner/part/rebuild side effects; use their actual destination
// coordinates instead of claiming that their raw setter always reaches a cell.
inline bool receiveSimpleSelector(Coordinates& state,unsigned raw,std::int32_t coordinate)noexcept {
    if(coordinate<0||coordinate>8388607)return false;
    unsigned index=7;
    switch(raw){case 275:index=1;break;case 103:index=3;break;case 266:index=4;break;case 282:index=5;break;default:return false;}
    state.value[index]=coordinate;return true;
}
} // namespace virion::ti2::main_graph
