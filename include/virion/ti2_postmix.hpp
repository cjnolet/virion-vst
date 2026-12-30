#pragma once
#include "ti2_channel_volume.hpp"
#include <dsp_lab/runtime_integer.hpp>
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2::postmix {
namespace shared=dsp_lab::runtime;
using Word=std::int32_t;
constexpr unsigned frames=64,lanes=32;
using Vector=std::array<Word,frames>;
using Stereo=std::array<Vector,2>;
inline bool word(Word x)noexcept{return x>=-8388608&&x<=8388607;}
struct History { Word target=-8388608; }; // P505D0, not a zero gain.
struct DescriptorState { Word active=0,clearCountdown=0; };
struct Output {
    std::array<Vector,lanes> lane{};
    // Descriptor activity is shared across every part and both channel visits.
    // Address resolution is supplied by the private Single routing resource.
    std::array<DescriptorState,32> descriptor{};
};
enum class Status { applied,invalidInput,unsupportedRoute,missingCoefficient };

// Original P505DC with the POSTMIX caller's N5=3. Input is literal signed24
// X-bus memory, not normalized floating audio. Destination is one resolved
// interleaved Y lane. Exactly one original 64-word visit; arbitrary host blocks
// must be collected by the caller, never used as a replacement ramp length.
inline Status visit(const Vector& input,Vector& destination,Word routeCoefficient,
                    Word partCoefficient,History& history,DescriptorState& descriptor)noexcept {
    if(!word(routeCoefficient)||!word(partCoefficient)||!word(history.target)||
       !word(descriptor.active)||!word(descriptor.clearCountdown))return Status::invalidInput;
    for(unsigned i=0;i<frames;++i)
        if(!word(input[i])||!word(destination[i]))return Status::invalidInput;
    const auto coefficient=shared::roundShiftEvenClampI64x2<23,25,
        shared::IntegerTransferBackend::portable>({std::int64_t(routeCoefficient)*partCoefficient,0})[0];
    const auto initial=history.target==-8388608?coefficient:history.target;
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    auto current=-std::int64_t(initial)*unit;
    const auto firstIncrement=(std::int64_t(initial)-coefficient)*(std::int64_t{1}<<18);
    const auto increment=std::int64_t(shared::floorShiftClampI64x2<24,24>({firstIncrement,0})[0])*unit;
    const bool add=descriptor.active!=0;
    history.target=std::clamp(coefficient,-8388608,8388607);
    if(!add)descriptor.active=6; // P50639. An add visit preserves its active word.
    for(unsigned i=0;i<frames;++i) {
        // The constant path shifts B before transfer if representable and
        // otherwise shifts the product; retain its extended coefficient.
        const auto gain=initial==coefficient?-std::int64_t(initial):
            std::int64_t(shared::floorShiftClampI64x2<24,24>({current,0})[0]);
        const auto sum=(add?std::int64_t(destination[i])*(std::int64_t{1}<<23):0)-
                       std::int64_t(input[i])*gain*8;
        destination[i]=shared::floorShiftClampI64x2<23,24>({sum,0})[0];
        current+=i==0?firstIncrement:increment;
    }
    return Status::applied;
}

struct Coefficients { Word primary,secondary;bool secondaryVisit; };
// P50503..50E and P50538..53D. Mode is the encoded X46D2B route pointer,
// not a normalized crossfade. Its nonzero value selects the secondary graph.
inline std::optional<Coefficients> coefficients(Word composed,Word mode,
                                               Word primary,Word secondary)noexcept {
    if(!word(composed)||!word(mode)||!word(primary)||!word(secondary))return std::nullopt;
    if(!mode)return Coefficients{composed,0,false};
    const auto multiply=[&](Word x){return shared::floorShiftClampI64x2<23,24>({std::int64_t(composed)*x,0})[0];};
    const auto b=multiply(secondary);
    return Coefficients{multiply(primary),b,b!=0};
}

struct Descriptor {
    std::uint32_t address=0,callback=0,coefficientAddress=0;
    unsigned lane=0;
};
struct Route { std::uint32_t encoded=0;unsigned left=0,right=0; };
struct Resources {
    unsigned descriptorCount=0;
    std::array<Descriptor,32> descriptor{};
    std::array<Route,18> route{};
    std::array<Word,33> master{}; // P15A header32, Y5BBFE..5BC1E.
};
// Original master-volume producer P520BA/P15A. Raw coordinate is not
// P1B9-expanded: 127 indexes table31 at fraction3/4, below table32.
inline std::optional<Word> masterVolumeWord(const Resources& resources,Word rawQ16)noexcept {
    if(rawQ16<0||rawQ16>0x7f0000||resources.master[0]!=0||resources.master[32]!=8388607)return std::nullopt;
    for(auto x:resources.master)if(!word(x))return std::nullopt;
    const auto index=unsigned(rawQ16)>>18;
    const auto fraction=unsigned(rawQ16)&0x3ffffu;
    const auto sum=std::int64_t(resources.master[index])*(std::int64_t{1}<<18)+
        std::int64_t(resources.master[index+1]-resources.master[index])*fraction;
    return shared::floorShiftClampI64x2<18,24>({sum,0})[0];
}
// PD5E sends the main DAC lanes literally to TX2; Gearmulator maps these
// two slots to host channels0/1. A slave contribution is a separate owner.
inline bool mainStereoWords(const Output& output,Stereo& stereo)noexcept {
    for(unsigned i=0;i<frames;++i)if(!word(output.lane[12][i])||!word(output.lane[28][i]))return false;
    stereo={output.lane[12],output.lane[28]};return true;
}
struct RouteWords {
    Word composed=0,mode=0,primary=0,secondary=0;
    std::uint32_t output=0;
};
// Coefficient values are live shared-memory owners (master/internal output
// gain), not fixed resource constants. Address identity is retained to prevent
// replacing an unavailable dynamic coefficient with unity.
struct LiveCoefficient { std::uint32_t address;Word value; };
struct LiveCoefficients {
    std::array<LiveCoefficient,3> values{};
    std::optional<Word> find(std::uint32_t address)const noexcept {
        for(const auto& v:values)if(v.address==address&&word(v.value))return v.value;
        return std::nullopt;
    }
};
struct State {
    std::array<History,4> history{}; // Y(partY+2E..31), P505D0 sentinel init.
    std::array<History,4> additiveHistory{}; // X(partY+2E..31), distinct bank.
    bool additiveHistoryAvailable=false; // P505D0 does not initialize separate X history.
    bool historyBanksAlias=false; // Original partY address >= shared-memory boundary0x20000.
    std::uint32_t routeB51=0,routeB53=0;
};
// P505D0 allocation/init service. Program reload is not permission to call
// this again. P1D6 supplies the actual partY pointer; external X/Y memory aliases.
inline std::optional<State> initializePartHistory(std::uint32_t partYAddress)noexcept {
    if(partYAddress>0xffffffu-0x31)return std::nullopt;
    State state;state.historyBanksAlias=partYAddress>=0x20000;
    return state;
}
inline const Route* findRoute(const Resources& r,std::uint32_t encoded)noexcept {
    for(const auto& route:r.route)if(route.encoded==encoded)return &route;
    return nullptr;
}
inline bool validResources(const Resources& r)noexcept {
    if(!r.descriptorCount||r.descriptorCount>r.descriptor.size())return false;
    for(unsigned i=0;i<r.descriptorCount;++i) {
        const auto& d=r.descriptor[i];
        if(!d.address||d.lane>=lanes||!d.coefficientAddress)return false;
        for(unsigned j=0;j<i;++j)if(r.descriptor[j].address==d.address)return false;
    }
    for(const auto& route:r.route) {
        if(!route.encoded||route.encoded>0xffffff||route.left>=r.descriptorCount||route.right>=r.descriptorCount)return false;
        const auto address=route.encoded&0x0fffff;
        if(r.descriptor[route.left].address!=address || r.descriptor[route.right].address!=address+((route.encoded&0x400000)?5:0))return false;
    }
    return true;
}

// Connected P50503 owner. The block is after Character and global FX. Primary
// L/R precede secondary L/R, so mono/shared routes see the original saturation
// order. State, output and descriptor activity are transactional on admission.
inline Status process(const Resources& resources,const Stereo& input,Output& output,
                      RouteWords controls,const LiveCoefficients& live,State& state)noexcept {
    if(!validResources(resources))return Status::invalidInput;
    const auto c=coefficients(controls.composed,controls.mode,controls.primary,controls.secondary);
    if(!c)return Status::invalidInput;
    const auto* primary=findRoute(resources,controls.output);
    const auto* secondary=c->secondaryVisit?findRoute(resources,std::uint32_t(controls.mode)):nullptr;
    if(!primary||(c->secondaryVisit&&!secondary))return Status::unsupportedRoute;
    for(unsigned visitIndex=0;visitIndex<(c->secondaryVisit?4u:2u);++visitIndex) {
        const auto& r=visitIndex<2?*primary:*secondary;
        const auto d=visitIndex%2?r.right:r.left;
        if(resources.descriptor[d].callback!=0x55440)return Status::unsupportedRoute;
        if(!live.find(resources.descriptor[d].coefficientAddress))return Status::missingCoefficient;
    }
    auto nextState=state;auto nextOutput=output;
    for(unsigned visitIndex=0;visitIndex<(c->secondaryVisit?4u:2u);++visitIndex) {
        const auto& r=visitIndex<2?*primary:*secondary;
        // P5050F..24: strip routing notification flags in original order.
        auto address=r.encoded;
        if(address&0x100000){address&=~0x100000u;nextState.routeB51=address;}
        if(address&0x200000){address&=~0x200000u;nextState.routeB53=address;}
        const auto d=visitIndex%2?r.right:r.left;
        const auto& descriptor=resources.descriptor[d];
        const bool add=nextOutput.descriptor[d].active!=0;
        if(add&&!nextState.historyBanksAlias&&!nextState.additiveHistoryAvailable)return Status::invalidInput;
        auto& history=add&&!nextState.historyBanksAlias?nextState.additiveHistory[visitIndex]:nextState.history[visitIndex];
        const auto status=visit(input[visitIndex%2],nextOutput.lane[descriptor.lane],
            *live.find(descriptor.coefficientAddress),visitIndex<2?c->primary:c->secondary,
            history,nextOutput.descriptor[d]);
        if(status!=Status::applied)return status;
    }
    state=nextState;output=nextOutput;return Status::applied;
}
// P55293 is a descriptor epoch service, separate from POSTMIX. Only descriptors
// whose callback55440 has been admitted are serviced. Unused-lane clearing uses
// its original delayed countdown; no whole-bus memset at host-block boundaries.
inline Status retire(const Resources& r,Output& output)noexcept {
    if(!validResources(r))return Status::invalidInput;
    for(unsigned i=0;i<r.descriptorCount;++i) {
        const auto& s=output.descriptor[i];
        if(r.descriptor[i].callback!=0x55440||!word(s.active)||!word(s.clearCountdown))return Status::invalidInput;
    }
    for(unsigned i=0;i<r.descriptorCount;++i) {
        auto& s=output.descriptor[i];
        if(s.active)s.clearCountdown=4;
        else {
            const auto count=s.clearCountdown-1;
            s.clearCountdown=std::max(count,0);
            if(count>=0)output.lane[r.descriptor[i].lane].fill(0);
        }
        s.active=0;
    }
    return Status::applied;
}
} // namespace virion::ti2::postmix
