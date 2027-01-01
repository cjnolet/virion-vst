#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>

int main(int argc,char** argv) {
    bool missing=false,modernReducers=false,spice=false,legacyReducers=false,legacyCommon=false,primary=false,wave=false,light=false;
    for(int i=1;i<argc;++i) {
        const std::string flag=argv[i];
        if(flag=="--light")light=true;
        else if(flag=="--wave-shaper")wave=true;
        else if(flag=="--primary")primary=true;
        else if(flag=="--missing")missing=true;
        else if(flag=="--modern-reducers")modernReducers=true;
        else if(flag=="--spice")spice=true;
        else if(flag=="--legacy-reducers")legacyReducers=true;
        else if(flag=="--legacy-common")legacyCommon=true;
        else assert(false);
    }
    assert(unsigned(modernReducers)+unsigned(spice)+unsigned(legacyReducers)+unsigned(legacyCommon)+unsigned(primary)+unsigned(wave)+unsigned(light)<=1);
    auto plugin=std::make_unique<Virion>(false,false);
    std::array<float,128> left{},right{};float* outputs[]{left.data(),right.data()};
    mpc::ProcessContext context;context.outputs=outputs;context.numOutputs=2;context.numFrames=128;
    const auto note=mpc::MidiEvent::noteOn(0,60,100);
    for(double rate:{44100.,48000.,96000.})for(unsigned selector=light?1u:wave?6u:primary?2u:legacyCommon?5u:legacyReducers?8u:spice?20u:modernReducers?18u:12u;selector<=(light?1u:wave?6u:primary?3u:legacyCommon?7u:legacyReducers?11u:spice?25u:modernReducers?19u:17u);++selector) {
        if(legacyCommon&&selector==6)continue;
        // Isolate a missing distortion file without changing the engine rate
        // or testing an unrelated envelope-rate prerequisite.
        if(missing&&rate!=48000.)continue;
        plugin->prepare(rate,128);context.sampleRate=rate;
        virion::Patch tone;tone.oscillator1=tone.oscillator2=virion::Waveform::sine;
        tone.filter1Mode=tone.filter2Mode=virion::FilterMode::bypass;tone.amplitude={0,0,1,.01};
        tone.effects.distortionType=std::uint8_t(selector);tone.effects.drive=12.;tone.effects.distortionMix=.65;
        const auto values=valuesForPatch(tone);
        {Virion::ChoiceRestoreScope restore(*plugin);for(int i=0;i<kParamCount;++i)plugin->set(i,values[size_t(i)]);}
        plugin->reset();context.midi=&note;context.numMidiEvents=1;plugin->process(context);
        context.midi=nullptr;context.numMidiEvents=0;
        if(missing) {
            std::string label;
            assert(plugin->formatValue(kResourceStatusIndex,plugin->get(kResourceStatusIndex),label));
            if(plugin->ready()||label!="PATCH RESOURCE ERROR")
                std::cerr<<"Missing native distortion resource selector="<<selector<<" ready="<<plugin->ready()<<" label="<<label<<'\n';
            // The read-only parameter is a0..1 indicator. Its formatter reads
            // the actual internal status; getInt is not the status enum.
            assert(!plugin->ready()&&label=="PATCH RESOURCE ERROR");
            assert(std::all_of(left.begin(),left.end(),[](float x){return x==0;}));
            continue;
        }
        if(!plugin->ready()||plugin->audibleSampleRate()!=48000.||plugin->audiblePatch().effects.distortionType!=selector)
            std::cerr<<"MPC native distortion selector="<<selector<<" host="<<rate<<" status="<<plugin->getInt(kResourceStatusIndex)
                     <<" engine="<<plugin->audibleSampleRate()<<" audibleSelector="<<unsigned(plugin->audiblePatch().effects.distortionType)<<'\n';
        assert(plugin->ready()&&plugin->audibleSampleRate()==48000.&&plugin->audiblePatch().effects.distortionType==selector);
        double energy=0;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        for(unsigned block=0;block<24;++block) {
            plugin->process(context);
            for(unsigned i=0;i<left.size();++i) {assert(std::isfinite(left[i])&&std::isfinite(right[i]));energy+=double(left[i])*left[i]+double(right[i])*right[i];}
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&energy>0.);
        const auto state=plugin->internalSaveState();assert(plugin->internalLoadState(state.data(),state.size()));plugin->reset();plugin->process(context);
        assert(plugin->ready()&&plugin->audiblePatch().effects.distortionType==selector);
    }
    std::cout<<"PASS MPC "<<(light?"Light1":wave?"Wave Shaper6":primary?"Soft2/Medium3":legacyCommon?"Digital5/Rectifier7":legacyReducers?"old reducer/filter8..11":spice?"spice20..25":modernReducers?"modern reducer18/19":"Wide/Bounce/Fold12..17")
             <<(missing?" missing resource rejects with PATCH RESOURCE ERROR and no substitute audio at48k\n":
                " private resource loading,48k Engine at44.1/48/96k hosts, MIDI audibility, selector state restoration and no processing allocations\n");
}
