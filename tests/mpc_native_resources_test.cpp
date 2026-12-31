#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
static void check(bool value,const char* message){if(!value){std::cerr<<message<<'\n';std::exit(1);}}
static void render(Virion& plugin,float* left,float* right,int frames,int offset=-1){
    float* out[]{left,right};auto event=mpc::MidiEvent::noteOn(0,60,100,offset);
    mpc::ProcessContext ctx;ctx.outputs=out;ctx.numOutputs=2;ctx.numFrames=frames;ctx.sampleRate=44100;
    ctx.midi=&event;ctx.numMidiEvents=offset>=0?1:0;plugin.process(ctx);
}

static int presetParameter(const Virion& plugin,const char* id){
    const auto index=std::find_if(kPatchParameters.begin(),kPatchParameters.end(),[&](int parameter){
        return plugin.param(parameter).id==id;
    });
    check(index!=kPatchParameters.end(),"the envelope slope has a preset binding");
    return *index;
}

static void testPublicEnvelopeEdits(Virion& plugin){
    AEffect effect{};
    effect.object=&plugin;
    const auto edit=[&](int canonical,float value){
        const int physical=plugin.hostParameter(canonical);
        check(physical>=0 && plugin.canonicalHostParameter(physical)==canonical,
              "the public envelope knob reaches its canonical field");
        virionSetParameter(&effect,physical,plugin.param(canonical).toNormalised(value));
    };
    std::array<float,256> left{},right{};
    const auto process=[&]{render(plugin,left.data(),right.data(),int(left.size()));};
    constexpr std::array<size_t,4> offsets{{0,1,2,4}};
    constexpr std::array<unsigned,4> ampStages{{24,57,83,110}},filterStages{{31,62,89,106}};
    const int ampSlope=presetParameter(plugin,"ti2Amplitude3");
    const int filterSlope=presetParameter(plugin,"filterEnvelopeSlope");
    // Imported presets retain their bytes. Portable ADSR migrates to the
    // same native editor at load, before any physical control is touched.
    for(const bool storedRecovered:{false,true}) {
        virion::Patch tone;
        tone.oscillator1=tone.oscillator2=virion::Waveform::sine;
        tone.filter1Mode=tone.filter2Mode=virion::FilterMode::bypass;
        tone.amplitude={0,0,0,0};
        tone.filterEnvelope={0,0,0,0};
        tone.ti2Amplitude=tone.ti2FilterEnvelope=storedRecovered;
        tone.ti2AmplitudeControls={5,13,19,64,29};
        tone.ti2FilterEnvelopeControls={7,17,31,64,43};
        const auto values=valuesForPatch(tone);
        {
            const Virion::ChoiceRestoreScope restore(plugin);
            for(int index=0;index<kParamCount;++index)plugin.set(index,values[size_t(index)]);
        }
        plugin.reset();process();
        check(plugin.getBool(kTI2AmplitudeIndex) && plugin.getBool(kTI2FilterEnvelopeIndex),
              "both preset representations use native envelope modes after load");
        for(size_t stage=0;stage<offsets.size();++stage) {
            const auto raw=offsets[stage];
            check(plugin.getInt(kAmpParameters[stage])==(storedRecovered?tone.ti2AmplitudeControls[raw]:0) &&
                  plugin.getInt(kFilterEnvParameters[stage])==(storedRecovered?tone.ti2FilterEnvelopeControls[raw]:0),
                  "the public editors recall imported bytes or migrated portable stages");
            edit(kAmpParameters[stage],float(ampStages[stage]));
            edit(kFilterEnvParameters[stage],float(filterStages[stage]));
        }
        edit(ampSlope,43);edit(filterSlope,91);process();
        const auto& audible=plugin.audiblePatch();
        check(plugin.ready() && audible.ti2Amplitude && audible.ti2FilterEnvelope,
              "both public envelope editors use the recovered models with loaded tables");
        for(size_t stage=0;stage<offsets.size();++stage) {
            const auto raw=offsets[stage];
            check(audible.ti2AmplitudeControls[raw]==ampStages[stage] &&
                  audible.ti2FilterEnvelopeControls[raw]==filterStages[stage],
                  "the physical ADSR knobs reach the respective recovered stages");
            check(plugin.getInt(kRawAmpParameters[stage])==int(ampStages[stage]) &&
                  plugin.getInt(kRawFilterEnvParameters[stage])==int(filterStages[stage]),
                  "editing public ADSR synchronizes the retained raw stage bindings");
        }
        check(audible.ti2AmplitudeControls[3]==43 && audible.filterEnvelopeSlope==91,
              "the public slope knobs edit the canonical inputs to both recovered sustain stages");
    }
}

static void testAmpSustainSlope(){
    auto plugin=std::make_unique<Virion>(true,false);
    plugin->prepare(44100,256);
    virion::Patch tone;
    tone.oscillator1=tone.oscillator2=virion::Waveform::sine;
    tone.filter1Mode=tone.filter2Mode=virion::FilterMode::bypass;
    tone.amplitude={0,0,.65,.4};
    tone.amplitudeVelocityAmount=0;
    tone.gain=.1;
    const auto values=valuesForPatch(tone);
    {
        const Virion::ChoiceRestoreScope restore(*plugin);
        for(int index=0;index<kParamCount;++index)plugin->set(index,values[size_t(index)]);
    }
    constexpr int neutral=64,falling=0;
    const int slope=presetParameter(*plugin,"ti2Amplitude3");
    const int hostIndex=plugin->hostParameter(slope);
    check(hostIndex>=0,"AMP Sustain Slope is available to the native skin");
    AEffect effect{};
    effect.object=plugin.get();
    const auto setSlope=[&](int value){
        virionSetParameter(&effect,hostIndex,plugin->param(slope).toNormalised(float(value)));
    };
    std::array<float,256> left{},right{};
    const auto playBlock=[&](int noteOffset=-1){render(*plugin,left.data(),right.data(),int(left.size()),noteOffset);};
    const auto lateEnergy=[&](int value){
        setSlope(neutral);
        plugin->reset();
        playBlock();
        check(plugin->ready(),"the sustain slope fixture is ready before its note-on");
        playBlock(0);
        for(int block=0;block<64;++block)playBlock();
        check(plugin->activeVoices()==1 && plugin->audiblePatch().ti2Amplitude &&
              plugin->audiblePatch().ti2AmplitudeControls[3]==neutral,
              "the held note uses the recovered AMP envelope with a neutral slope");
        setSlope(value);
        playBlock();
        check(plugin->audiblePatch().ti2AmplitudeControls[3]==value,"the skin knob edits the audible sustain slope byte");
        double energy=0;
        for(int block=0;block<32;++block){
            playBlock();
            for(size_t sample=0;sample<left.size();++sample){
                const double l=left[sample],r=right[sample];
                energy+=l*l+r*r;
            }
        }
        check(plugin->activeVoices()==1,"changing the sustain slope must retain the held note");
        return energy;
    };
    const double neutralEnergy=lateEnergy(neutral),fallingEnergy=lateEnergy(falling);
    check(neutralEnergy>1e-4 && fallingEnergy<neutralEnergy*.25,
          "falling sustain slope must reduce rendered energy relative to neutral");
    std::cout<<"AMP Sustain Slope: held note retained, neutral energy "<<neutralEnergy
             <<", falling energy "<<fallingEnergy<<'\n';
}

int main(int argc,char** argv){
    auto plugin=std::make_unique<Virion>();
    if(argc>1) {
        const std::string_view mode=argv[1];
        check(argc==2 && (mode=="--missing" || mode=="--eq-only"),"recognized partial resource fixture");
        check(!plugin->nativeOscillatorsReady(),"partial/invalid resource pairs retain legacy oscillators");
        plugin->prepare(44100,256);
        const int expectedLatency=mode=="--eq-only"?120:0;
        check(plugin->info().latencySamples==expectedLatency,
              "native EQ requires 48 kHz conversion even when the oscillator resources are absent");
        return 0;
    }
    check(plugin->nativeOscillatorsReady(),"private native resource pair must actually load");
    plugin->prepare(44100,256);check(plugin->info().latencySamples==120,"44.1 kHz native backend declares 120 host frames latency");
    std::array<float,256> l{},r{};
    render(*plugin,l.data(),r.data(),256);
    for(int i=0;i<plugin->numPrograms();++i){
        plugin->setProgram(i);render(*plugin,l.data(),r.data(),256);
        std::array<float,kParamCount> values{};for(const int k:kPatchParameters)values[size_t(k)]=plugin->get(k);
        const auto expected=virion::sanitized(Virion::makePatch(values),48000);
        const auto& audible=plugin->audiblePatch();
        check(virion::samePatch(audible,expected),"every EDM program's complete metadata must reach the audible engine");
        check(audible.ti2Amplitude&&audible.ti2FilterEnvelope,"every factory program uses both recovered envelopes");
        constexpr std::array<size_t,4> offsets{{0,1,2,4}};
        for(size_t stage=0;stage<offsets.size();++stage){
            check(audible.ti2AmplitudeControls[offsets[stage]]==plugin->getInt(kRawAmpParameters[stage]),
                  "factory AMP stages retain their exact imported bytes");
            check(audible.ti2FilterEnvelopeControls[offsets[stage]]==plugin->getInt(kRawFilterEnvParameters[stage]),
                  "factory filter stages retain their exact imported bytes");
        }
    }
    testPublicEnvelopeEdits(*plugin);
    plugin=std::make_unique<Virion>();plugin->prepare(44100,256);plugin->setProgram(72);render(*plugin,l.data(),r.data(),256);plugin->reset();
    auto split=std::make_unique<Virion>();split->prepare(44100,37);split->setProgram(72);render(*split,l.data(),r.data(),256);split->reset();
    std::array<float,4096> wholeL{},wholeR{},splitL{},splitR{};
    for(int i=0;i<4096;i+=256)render(*plugin,wholeL.data()+i,wholeR.data()+i,256,i==0?147:-1);
    for(int i=0;i<4096;){const int n=std::min(37,4096-i);const int event=i<=147&&147<i+n?147-i:-1;render(*split,splitL.data()+i,splitR.data()+i,n,event);i+=n;}
    check(wholeL==splitL&&wholeR==splitR,"resource-backed MIDI and output must be invariant to 256/37 host blocks");
    double energy=0;for(size_t i=0;i<wholeL.size();++i){check(std::isfinite(wholeL[i])&&std::isfinite(wholeR[i]),"native plugin output must be finite");energy+=wholeL[i]*wholeL[i];if(i<147)check(wholeL[i]==0&&wholeR[i]==0,"MIDI may not sound before its host sample offset");}
    check(energy>1e-8,"resource-backed EDM program must be audible");
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(int i=0;i<32;++i)render(*plugin,l.data(),r.data(),256);
    allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0,"native MPC audio path must not allocate");
    plugin->prepare(48000,256);check(plugin->info().latencySamples==0,"48 kHz host uses direct native rendering");
    plugin->prepare(44100,256);check(plugin->info().latencySamples==120,"reprepare restores output conversion latency");
    testAmpSustainSlope();
    std::cout<<"Native MPC resources: 256 complete patch snapshots, 44.1/48k lifecycle, latency, audio, MIDI/block invariance and noalloc pass\n";
}
