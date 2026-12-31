#define VIRION_EFFECTS_TEST_COUNTERS
#define VIRION_PRESET_FEATURE_AUDIT
#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/virus_import.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
namespace {
void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
virion::Patch fixture(unsigned raw=64,unsigned lanes=2,bool mono=false) {
    using namespace virion;
    Patch p;p.oscillator1=p.oscillator2=Waveform::sine;p.oscillatorMix=0;
    p.detuneCents=0;p.unison=UnisonCount(lanes);p.unisonDetuneCents=0;
    p.unisonPhaseSpread=0;p.unisonStereoSpread=1;p.gain=.02;
    p.filter1Mode=p.filter2Mode=FilterMode::bypass;p.amplitude={0,0,1,.01};
    p.effects.chorusMix=p.effects.delayMix=p.effects.reverbMix=p.effects.distortionMix=0;
    p.tiModulation.enabled=true;p.tiModulation.unisonLfoPhase=std::uint8_t(raw);
    p.lfos[0].waveform=LfoWave::triangle;p.lfos[0].rateHz=7;
    p.tiModulation.lfos[0].mono=mono;
    p.tiModulation.lfos[0].trigger=mono?0:1;
    p.tiModulation.lfo1Depths[0]=24;
    return p;
}
using Audio=std::array<std::vector<float>,2>;
Audio render(virion::Patch patch,unsigned block=32,unsigned frames=8192) {
    auto e=std::make_unique<virion::Engine>();check(e->setPatch(patch),"linked fixture loads");e->prepare(48000);
    e->noteOn(60,100);Audio output{{std::vector<float>(frames),std::vector<float>(frames)}};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned at=0;at<frames;) {
        auto count=std::min(block,frames-at);e->render(output[0].data()+at,output[1].data()+at,count);at+=count;
    }
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"linked audio processing allocates nothing");
    for(const auto& channel:output)for(float sample:channel)check(std::isfinite(sample),"linked output is finite");
    return output;
}
}
int main() {
    using namespace virion;
    for(unsigned raw=0;raw<128;++raw)for(unsigned lane=0;lane<8;++lane)for(uint32_t phase:{0u,0x3fffffu,0x800000u,0xffffffu}) {
        const auto expected=uint32_t(int64_t(phase)+int64_t(int(raw)-64)*131072*lane)&0xffffffu;
        check(ti2::linkedUnisonLfoPhase(phase,raw,lane)==expected,"linked phase follows the original modulo24 copy including raw127");
    }
    for(bool mono:{false,true}) {
        auto neutral=fixture(64,2,mono);const auto baseline=render(neutral);
        for(unsigned raw:{0u,32u,96u,127u}) {
            auto p=neutral;p.tiModulation.unisonLfoPhase=std::uint8_t(raw);const auto output=render(p);
            check(output[0]==baseline[0],"lane zero retains its original pitch-LFO stream");
            check(output[1]!=baseline[1],"linked lane has independent audible pitch modulation");
            check(output==render(p,37),"linked modulation is independent of callback boundaries");
        }
        auto singleton=fixture(64,1,mono);const auto single=render(singleton);
        auto noDepth=fixture(64,2,mono);noDepth.tiModulation.lfo1Depths[0]=0;const auto dry=render(noDepth);
        for(unsigned raw:{0u,32u,96u,127u}) {
            singleton.tiModulation.unisonLfoPhase=std::uint8_t(raw);check(render(singleton)==single,"singleton phase is an exact null");
            noDepth.tiModulation.unisonLfoPhase=std::uint8_t(raw);check(render(noDepth)==dry,"inactive LFO phase is an exact null");
        }
    }
    for(unsigned destination:{1u,3u,6u,24u,38u,40u}) {
        auto p=fixture();p.tiModulation.lfo1Depths[0]=0;
        p.tiModulation.slots[0]={21,{{std::uint8_t(destination),0,0}},{{24,0,0}}};
        if(destination==6){p.oscillator1=Waveform::classic;p.classicShapes[0]=.5;}
        if(destination==24){p.filter1Mode=FilterMode::lowpass12;p.cutoffHz=600;}
        if(destination==38)p.amplitude.attack=.2;
        const auto baseline=render(p);p.tiModulation.unisonLfoPhase=96;
        check(render(p)!=baseline,"linked LFO reaches shape, filters, volume, pan and envelope consumers");
    }
    for(unsigned waveform=0;waveform<6;++waveform)for(bool mono:{false,true}) {
        auto p=fixture(96,4,mono);p.lfos[0].waveform=LfoWave(waveform);
        check(render(p,32,16384)==render(p,127,16384),"all native LFO shapes retain linked history across partitions");
    }
    for(unsigned mode=0;mode<6;++mode)for(bool mono:{false,true}) {
        auto p=fixture(64,2,mono);auto& setup=p.tiModulation.lfos[0];
        if(mode==0)setup.envelope=true;
        if(mode==1){setup.envelope=true;setup.trigger=0;p.lfos[0].waveform=LfoWave::saw;}
        if(mode==2)setup.trigger=127;
        if(mode==3)setup.keyFollow=96;
        if(mode==4){setup.fade=64;setup.contour=32;}
        if(mode==5){p.lfos[0].tempoSync=true;p.lfos[0].beatsPerCycle=.25;}
        const auto baseline=render(p);p.tiModulation.unisonLfoPhase=96;
        const auto shifted=render(p);
        check(shifted[0]==baseline[0],"phase preserves the parent in one-shot, trigger, keyfollow, fade and sync modes");
        check(shifted[1]!=baseline[1],"linked phase reaches one-shot, trigger, keyfollow, fade and sync modes");
        check(shifted==render(p,37),"LFO modes preserve linked history across callback partitions");
    }
    for(bool mono:{false,true}) {
        const auto automated=[&](unsigned block,bool editPhase) {
            auto p=fixture(64,2,mono);auto e=std::make_unique<Engine>();
            check(e->setPatch(p),"live linked fixture loads");e->prepare(48000);e->noteOn(60,100);
            Audio output{{std::vector<float>(8192),std::vector<float>(8192)}};
            allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
            constexpr std::array<unsigned,5> boundaries{{1024,3072,4096,6144,8192}};
            unsigned at=0;
            for(auto boundary:boundaries) {
                while(at<boundary) {
                    const auto count=std::min(block,boundary-at);
                    e->render(output[0].data()+at,output[1].data()+at,count);at+=count;
                }
                if(at==1024 && editPhase){p.tiModulation.unisonLfoPhase=96;check(e->setPatch(p),"held phase edit succeeds");}
                if(at==3072){p.lfos[0].rateHz=13;check(e->setPatch(p),"held rate edit succeeds");}
                if(at==4096)e->setTempo(138);
                if(at==6144)e->noteOff(60,64);
            }
            allocation_probe::trackAllocations=false;
            check(allocation_probe::allocations==0,"live phase/rate edits allocate nothing");
            return output;
        };
        const auto neutral=automated(32,false),edited=automated(32,true);
        check(edited[0]==neutral[0],"held phase edits preserve the parent clock and envelope through later rate edits");
        check(edited[1]!=neutral[1],"held phase edits change the linked lane");
        check(edited==automated(37,true),"live phase/rate/tempo and release events preserve callback partitions");
    }
    for(unsigned oscillator=0;oscillator<3;++oscillator) {
        auto p=fixture();p.tiModulation.lfo1Depths[0]=0;
        p.lfos[1].waveform=LfoWave::triangle;p.lfos[1].rateHz=7;
        p.tiModulation.lfo3Wave=unsigned(LfoWave::triangle);p.tiModulation.lfo3Rate=7;
        p.tiModulation.slots[0]={std::uint8_t(21+oscillator),{{9,0,0}},{{24,0,0}}};
        const auto baseline=render(p);p.tiModulation.unisonLfoPhase=96;
        check(render(p)!=baseline,"all three TI LFO producers have linked phase");
    }
    {
        auto p=fixture();p.tiModulation.enabled=false;p.tiModulation.lfo1Depths[0]=0;
        p.modulationMatrix[0].source=ModSource::lfo1;
        p.modulationMatrix[0].targets[0]={ModDestination::pitch,3};
        const auto baseline=render(p);p.tiModulation.unisonLfoPhase=96;
        check(render(p)!=baseline,"native-authored matrix routes also consume linked phase");
        check(render(p)==render(p,37),"native-authored linked clocks preserve callback partitions");
    }
    for (auto source : {32,33}) {
        auto p = fixture();
        p.tiModulation.slots[0] = {std::uint8_t(source),{{61,0,0}},{{32,0,0}}};
        auto e = std::make_unique<Engine>();
        check(e->setPatch(p),"matrix phase receiver loads");
        e->prepare(48000);
        e->noteOn(60,100);
        std::array<float,256> l{},r{};
        e->render(l.data(),r.data(),l.size());
        const auto difference = e->presetLaneLfoPhaseForAudit(0,1,0)-e->presetLaneLfoPhaseForAudit(0,0,0);
        // The measured source word at amount 32 contributes a quarter of
        // its normalized value to the linked lane phase in complete cycles.
        const double sourceWord = source==32 ? 83456. : 838656.;
        const double expected = sourceWord / 33554432.;
        check(std::abs(difference-std::floor(difference)-expected)<1e-12,
              "matrix destination61 applies the fixed-point constant to the linked phase carrier");
    }
    auto p=fixture(96,4);auto engine=std::make_unique<Engine>();engine->prepare(48000);check(engine->setPatch(p),"lifecycle fixture loads");
    engine->noteOn(60,100);std::array<float,256> left{},right{};engine->render(left.data(),right.data(),left.size());
    check(engine->activeVoices()==1,"linked lanes count as one polyphonic note");
    p.tiModulation.unisonLfoPhase=64;check(engine->setPatch(p),"held phase edit loads without note retrigger");
    engine->render(left.data(),right.data(),left.size());engine->sustain(true);engine->noteOff(60,63);
    engine->render(left.data(),right.data(),left.size());check(engine->activeVoices()==1,"sustain retains every linked lane");
    engine->sustain(false);
    for(unsigned i=0;i<512;++i)engine->render(left.data(),right.data(),left.size());
    check(engine->activeVoices()==0,"all linked release envelopes retire");engine->panic();
    engine->render(left.data(),right.data(),left.size());
    for(unsigned i=0;i<left.size();++i)check(left[i]==0 && right[i]==0,"panic clears all linked histories");
    for(auto mode:{KeyMode::poly,KeyMode::mono1,KeyMode::mono2,KeyMode::mono3,KeyMode::mono4,KeyMode::hold}) {
        auto p=fixture(96,8);p.keyMode=mode;check(engine->setPatch(p),"key mode accepts linked state");engine->prepare(48000);
        for(int note=48;note<72;++note){engine->noteOn(note,100);engine->render(left.data(),right.data(),left.size());}
        check(engine->activeVoices()>0 && engine->activeVoices()<=16,"linked notes obey the note allocator");
        p.unison=UnisonCount::two;check(engine->setPatch(p),"held lane reduction loads");engine->render(left.data(),right.data(),left.size());
        p.unison=UnisonCount::six;check(engine->setPatch(p),"held lane growth loads");engine->render(left.data(),right.data(),left.size());
        engine->allNotesOff();for(unsigned i=0;i<512;++i)engine->render(left.data(),right.data(),left.size());
        check(engine->activeVoices()==0,"all key modes release linked state after lane edits");
    }
    VirusSingle source;source.parameters[0]=9;source.parameters[100]=127;
    auto imported=importVirusSingle(source);check(imported.patch.tiModulation.unisonLfoPhase==127,"legacy phase reaches the native consumer");
    std::ostringstream saved;check(saveSparsePreset(saved,p),"linked control saves");Patch restored;std::istringstream input(saved.str());
    check(loadPreset(input,restored)&&samePatch(p,restored),"linked control round-trips");
    std::istringstream old("VirionPatch 3\n");check(loadPreset(old,restored)&&restored.tiModulation.unisonLfoPhase==64,"old native presets retain neutral linked phase");
    std::cout<<"PASS: linked phase words, per-lane modulation/envelopes, mono/poly clocks, shapes, native state, lifecycle and zero allocations\n";
}
