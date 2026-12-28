#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <string_view>
#include <vector>

// Virion's optional Project Q-Link presentation. These are display hints,
// never parameter indices or state IDs. Hosts may ignore either VST2 flag.
namespace virion_parameter_order {
inline constexpr char profileName[]="virion-parameter-order.profile";
inline constexpr char profileVersion[]="VIRION_PARAMETER_ORDER_1";
enum Section { main,osc1,osc2,osc3,oscMix,filters,envelopes,lfo1,lfo2,lfo3,
               modulation,arp,effects,settings,presets,helpers,sectionCount };
inline constexpr std::array<const char*,sectionCount> labels{{
    "Main","Oscillator 1","Oscillator 2","Oscillator 3","Oscillator Mix",
    "Filters","Envelopes","LFO 1","LFO 2","LFO 3","Modulation",
    "Arpeggiator","Effects","Settings","Presets","Editor Helpers"}};
inline bool starts(std::string_view value,std::string_view prefix) {
    return value.substr(0,prefix.size())==prefix;
}
inline Section section(std::string_view id) {
    if(starts(id,"browser."))return presets;
    if(starts(id,"visual."))return helpers;
    if(starts(id,"ui.")) {
        for(int slot=0;slot<3;++slot) {
            const std::array<std::string_view,3> shared{{"ui.osc1.knob.","ui.osc2.knob.","ui.osc3.knob."}};
            const auto prefix=shared[size_t(slot)];
            if(starts(id,prefix) && id.find('.',prefix.size())==std::string_view::npos)return Section(osc1+slot);
        }
        if(starts(id,"ui.arp.velocity."))return arp;
        if(id=="ui.lfo0.waveform")return lfo1;
        if(id=="ui.lfo1.waveform")return lfo2;
        if(id=="ui.filter2.cutoffOrOffset")return filters;
        if(id=="ui.voice.mono")return settings;
        if(id=="ui.qlink.8" || id=="ui.qlink.9" || id=="ui.qlink.10")return main;
        return helpers;
    }
    if(id=="project.masterVolume" || id=="gain" || id=="pan" ||
       starts(id,"macro.") || starts(id,"tiModulation.soft") || id=="tiModulation.punch")return main;
    if(starts(id,"project.") || id=="keyMode" || id=="tiModulation.portamento" ||
       starts(id,"tiModulation.bend"))return settings;
    if(starts(id,"effects."))return effects;
    if(starts(id,"arpeggiator.") || starts(id,"arpStep"))return arp;
    if(starts(id,"amplitude") || starts(id,"ti2Amplitude") || starts(id,"filterEnvelope") ||
       starts(id,"ti2FilterEnvelope") || starts(id,"modEnvelope"))return envelopes;
    if(starts(id,"lfo0.") || starts(id,"tiModulation.lfo0.") || starts(id,"tiModulation.lfo1Depth"))return lfo1;
    if(starts(id,"lfo1.") || starts(id,"tiModulation.lfo1.") || starts(id,"tiModulation.lfo2Depth"))return lfo2;
    if(starts(id,"tiModulation.lfo2.") || starts(id,"tiModulation.lfo3"))return lfo3;
    if(starts(id,"matrix") || starts(id,"mod") || starts(id,"tiModulation.slot"))return modulation;
    if(starts(id,"filter") || starts(id,"cutoff") || starts(id,"resonance") ||
       starts(id,"ti2ClassicFilters") || starts(id,"ti2Serial") || id=="ti2ParallelMix" ||
       id=="analogDriveRaw" || id=="keyTracking" || id=="velocityToCutoff" ||
       id=="tiModulation.filterFmDepth")return filters;
    const std::array<std::array<std::string_view,6>,3> oscillator{{
        {{"source0.","classic0.","wavetable0.","grain0.","hyper0.","wavePWM0."}},
        {{"source1.","classic1.","wavetable1.","grain1.","hyper1.","wavePWM1."}},
        {{"source2.","classic2.","wavetable2.","grain2.","hyper2.","wavePWM2."}}}};
    for(int slot=0;slot<3;++slot)
        for(const auto prefix:oscillator[size_t(slot)])if(starts(id,prefix))return Section(osc1+slot);
    if(starts(id,"oscillator3"))return osc3;
    if(id=="oscillator1" || id=="oscillator1Semitones" || id=="pulseWidth" ||
       id=="ti2CoarseRaw0" || id=="ti2KeyfollowRaw0")return osc1;
    if(id=="oscillator2" || id=="oscillator2Semitones" || id=="pulseWidth2" ||
       id=="tiModulation.filterOsc2PitchDepth" ||
       id=="detuneCents" || id=="ti2CoarseRaw1" || id=="ti2KeyfollowRaw1")return osc2;
    if(starts(id,"oscillator") || starts(id,"unison") || starts(id,"sub") || starts(id,"noise") ||
       starts(id,"fm") || starts(id,"ti2Unison") || starts(id,"ti2Wave") ||
       starts(id,"ti2Classic") || starts(id,"ti2Osc") || starts(id,"ti2Pitch") ||
       starts(id,"ti2Transpose") || starts(id,"ti2Fine") || starts(id,"tiModulation.classic") ||
       id=="tiModulation.noiseColor" || id=="tiModulation.velocityFmDepth" || id=="ringModLevel")return oscMix;
    return helpers;
}
struct Metadata { std::int16_t rank=-1,category=0,count=0; };
struct Row { int host;Section section;std::string_view name; };
inline unsigned char folded(unsigned char c){return c>='A' && c<='Z'?c+('a'-'A'):c;}
inline bool before(const Row& a,const Row& b) {
    if(a.section!=b.section)return a.section<b.section;
    if(std::lexicographical_compare(a.name.begin(),a.name.end(),b.name.begin(),b.name.end(),
       [](unsigned char x,unsigned char y){return folded(x)<folded(y);}))return true;
    if(std::lexicographical_compare(b.name.begin(),b.name.end(),a.name.begin(),a.name.end(),
       [](unsigned char x,unsigned char y){return folded(x)<folded(y);}))return false;
    return a.host<b.host;
}
}
