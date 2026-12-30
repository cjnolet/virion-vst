#pragma once
#include "ti2_voice_gain.hpp"
#include "ti2_velocity.hpp"

namespace virion::ti2::voice_control {
// Private Y:$4847D..$48485. P:$1C2 uses this nine-point resource;
// it is distinct from the six X/Y pan coefficients used by voice_gain.
struct PanModulationTable { std::array<std::int32_t,9> values{}; };
inline bool loadPanModulationTable(std::istream& input,PanModulationTable& output) {
    std::string magic;unsigned version=0;
    if(!(input>>magic>>version)||magic!="VIRION_TI2_VOICE_CONTROL"||version!=1)return false;
    PanModulationTable candidate;
    for(auto& v:candidate.values) {
        std::int64_t n=0;if(!(input>>n)||n< -8388608||n>8388607)return false;
        v=std::int32_t(n);
    }
    input>>std::ws;if(!input.eof())return false;
    output=candidate;return true;
}
inline bool rawWord(std::int32_t v) noexcept {return v>=0 && v<=0x7f0000;}
inline std::int32_t expanded(std::int32_t rawQ16) noexcept {
    // P1B9 preserves the input accumulator between its two immediate MACs.
    return std::int32_t(std::int64_t(rawQ16)*66052/65536);
}
inline std::optional<std::int32_t> panModulationDepth(const PanModulationTable& table,
                                                     std::int32_t rawQ16) noexcept {
    if(!rawWord(rawQ16))return std::nullopt;
    for(auto v:table.values)if(!voice_gain::word(v))return std::nullopt;
    auto coordinate=std::int64_t(rawQ16);
    if(coordinate>=0x7e0000)coordinate=2*coordinate-0x7e0000; // P1BD
    coordinate=std::min(coordinate,std::int64_t{0x7fffff}); // A -> Y0
    const auto index=unsigned(coordinate)>>20;
    const auto fraction=unsigned(coordinate)&0xfffff;
    return voice_gain::transfer(std::int64_t(table.values[index])*(std::int64_t{1}<<24)+
        std::int64_t(fraction)*16*(std::int64_t(table.values[index+1])-table.values[index]));
}
// The integer-byte case deliberately reuses the existing proved P5047A port.
// Continuous raw Q16 controls retain their product fraction through P238.
inline std::optional<std::int32_t> amplitudeVelocityAtControl(const EnvelopeTables& tables,
        std::int32_t rawDepthQ16,unsigned rawVelocity) noexcept {
    if(!rawWord(rawDepthQ16)||rawVelocity<1||rawVelocity>127||!tables.hasVelocityGuard)return std::nullopt;
    if(!(rawDepthQ16&65535))return amplitudeVelocityWord(tables,unsigned(rawDepthQ16)>>16,rawVelocity);
    constexpr auto unit=std::int64_t{1}<<24;
    const auto depth=oscillatorMixCoordinate(rawDepthQ16);
    auto a=std::int64_t(0x7f0000-std::max(depth,0))*unit+
        2*std::int64_t(expanded(std::int32_t(rawVelocity*65536)))*depth;
    const auto input=voice_gain::transfer(a);
    a+=std::int64_t(input)*((std::int64_t{1}<<17)+(std::int64_t{1}<<10));
    const auto coordinate=voice_gain::transfer(a);
    const auto index=std::int32_t(filterFloor(coordinate,262144));
    if(index< -1||index>=32)return std::nullopt;
    const auto first=index<0?tables.velocityGuard:tables.sustain[unsigned(index)];
    const auto second=tables.sustain[unsigned(index+1)];
    const auto fraction=std::uint32_t(coordinate)&0x3ffffu;
    const auto lookup=std::int64_t(voice_gain::transfer(std::int64_t(first)*unit+
        std::int64_t(fraction)*64*(second-first)))*unit;
    return voice_gain::transfer(filterFloor(std::int64_t(coordinate)*unit,4)+
        filterFloor(lookup,2)+filterFloor(lookup,4));
}
// Raw imported/current controls AFTER receiver scheduling, in original Q16.
// No defaults are inferred from a native normalized pan/velocity value.
struct RawControls {
    std::int32_t panorama=0,lfo2Panorama=0,amplitudeVelocity=0,panoramaVelocity=0,unisonPanSpread=0;
    std::int32_t inputMode=0; // raw508, excluded here when nonzero
};
// Original 512-byte Single payload, with SysEx framing/checksum gaps already
// removed by the importer. For live receiver smoothing use RawControls instead.
inline std::optional<RawControls> rawProgramControls(const std::array<std::uint8_t,512>& program) noexcept {
    for(auto i:{10u,90u,188u,189u,506u,508u})if(program[i]>127)return std::nullopt;
    const auto q=[&](unsigned i){return std::int32_t(program[i])*65536;};
    return RawControls{q(10),q(90),q(188),q(189),q(506),q(508)};
}
struct PreparedControls {
    std::int32_t amplitudeVelocity=0,panBase=0,panModDepth=0,velocity=0,
                 panVelocityDepth=0,panControlDepth=0;
};
// Part setters can change while voices run. P504F7 writes only the part's
// depth: Xvoice+23 is latched by P5047A in the note initialization path.
// Update only the four live part fields; preserve both note-owned words.
inline bool refreshPart(PreparedControls& output,const RawControls& raw,
                        const PanModulationTable& pan) noexcept {
    if(raw.inputMode!=0||!rawWord(raw.panorama)||!rawWord(raw.lfo2Panorama)||
       !rawWord(raw.amplitudeVelocity)||!rawWord(raw.panoramaVelocity)||!rawWord(raw.unisonPanSpread))return false;
    const auto modulation=panModulationDepth(pan,raw.lfo2Panorama);if(!modulation)return false;
    const auto panBase=oscillatorMixCoordinate(raw.panorama);
    auto next=output;
    next.panBase=panBase%2?panBase-1:panBase;
    next.panModDepth=*modulation;
    next.panVelocityDepth=oscillatorMixCoordinate(raw.panoramaVelocity);
    next.panControlDepth=expanded(raw.unisonPanSpread);
    output=next;return true;
}
// Raw10 P504F1..F5 (controller pan); raw90 P504FD; raw188 P504F7;
// raw189 P504FA; raw506 P50500; note P53435..39 -> P5047A.
// Program/CC-pan admission (P504DD/P504ED bit0 flag), receiver smoothing,
// matrix destination callbacks and voice allocation remain their owners' work.
// Call at admitted note initialization; subsequent part edits use refreshPart.
inline std::optional<PreparedControls> prepare(const RawControls& raw,unsigned velocity,
        const EnvelopeTables& envelope,const PanModulationTable& pan) noexcept {
    const auto amplitude=amplitudeVelocityAtControl(envelope,raw.amplitudeVelocity,velocity);
    if(!amplitude)return std::nullopt;
    PreparedControls result;
    if(!refreshPart(result,raw,pan))return std::nullopt;
    result.amplitudeVelocity=*amplitude;
    result.velocity=expanded(std::int32_t(velocity*65536));
    return result;
}
struct VectorSources {
    std::int32_t amplitudeEnvelope=0; // P29B output, Y7 AFTER matrix callbacks
    std::int32_t lfo2=0;              // P35C output, YC AFTER matrix callbacks
    std::int32_t voiceControl=0;      // paired-unison Yvoice30; singleton exactly0
    std::int32_t fade=0;              // X1F86, owned by original scheduler
    std::uint32_t effectiveDirty=0;   // Y3A AFTER dirty-source callback
};
inline std::optional<voice_gain::Controls> bind(const PreparedControls& p,
                                               const VectorSources& s) noexcept {
    for(auto v:{p.amplitudeVelocity,p.panBase,p.panModDepth,p.velocity,p.panVelocityDepth,
                p.panControlDepth,s.amplitudeEnvelope,s.lfo2,s.voiceControl,s.fade})
        if(!voice_gain::word(v))return std::nullopt;
    if(s.effectiveDirty>0xffffff)return std::nullopt;
    // raw508==0 -> P521D8..E5 Y(part+111)==0. P50503's output
    // volume coefficients XE/XF are intentionally absent from this producer.
    return voice_gain::Controls{s.voiceControl,s.amplitudeEnvelope,p.amplitudeVelocity,0,s.fade,
        p.panBase,p.panModDepth,s.lfo2,p.velocity,p.panVelocityDepth,p.panControlDepth,s.effectiveDirty};
}
} // namespace virion::ti2::voice_control
