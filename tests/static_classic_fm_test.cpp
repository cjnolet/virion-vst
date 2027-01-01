#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "allocation_probe.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <vector>

namespace {
void check(bool value,const char* message){if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
virion::Patch patch(unsigned source,unsigned amount,unsigned destination) {
    virion::Patch p;p.oscillator1=p.oscillator2=virion::Waveform::sine;p.oscillatorMix=1.;
    p.oscillator1Semitones=-12;p.oscillator2Semitones=0;p.detuneCents=0;
    p.filter1Mode=p.filter2Mode=virion::FilterMode::bypass;p.amplitude={0,0,1,0};
    p.amplitudeVelocityAmount=0;p.gain=.01;p.unisonPhaseSpread=0;p.unisonDetuneCents=0;
    p.ti2ClassicFilters=false;p.tiModulation.enabled=true;
    p.tiModulation.classicFmSource=std::uint8_t(source);p.tiModulation.classicFmAmount=std::uint8_t(amount);
    p.tiModulation.lfos[1].destination=std::uint8_t(destination);p.tiModulation.lfos[1].amount=0;
    return p;
}
std::vector<float> render(const virion::Patch& p,unsigned block,double rate,const virion::Patch* edit=nullptr,
        const virion::ti2::WaveLibrary* decoded=nullptr,
        const virion::ti2::OscillatorTables* oscillators=nullptr,int velocity=100) {
    auto e=std::make_unique<virion::Engine>();
    if(decoded)check(e->setTI2Waves(*decoded),"decoded wavetable fixture installs");
    if(oscillators)check(e->setTI2OscillatorTables(*oscillators),"native oscillator resources install");
    check(e->setPatch(p),"static oscillator fixture configures");e->prepare(rate);e->noteOn(69,velocity);
    constexpr unsigned frames=4096;std::vector<float> out(frames*2);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned at=0;at<frames;) {
        if(edit&&at==2048)check(e->setPatch(*edit)&&e->activeVoices()==1,"held oscillator edit preserves the note");
        const auto boundary=edit&&at<2048?2048u:frames;const auto count=std::min(block,boundary-at);
        e->render(out.data()+at,out.data()+frames+at,count);at+=count;
    }
    allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"static FM render/edit does not allocate");
    for(auto v:out)check(std::isfinite(v),"finite FM output");return out;
}

void depthControls(virion::Patch p,const virion::ti2::WaveLibrary* decoded=nullptr,
        const virion::ti2::OscillatorTables* oscillators=nullptr) {
    const auto capture=[&](const virion::Patch& controls,const virion::Patch* edit=nullptr,unsigned block=64,int velocity=100) {
        return render(controls,block,48000,edit,decoded,oscillators,velocity);
    };
    p.tiModulation.enabled=false;
    p.filterEnvelope={0,.02,.7,.2};
    const auto dry=capture(p);
    auto env=p;env.tiModulation.filterFmDepth=20;
    auto vel=p;vel.tiModulation.velocityFmDepth=19;
    const auto fmEnv=capture(env),fmVel=capture(vel);
    check(dry!=fmEnv&&dry!=fmVel&&fmEnv!=fmVel,"fixed Filter Env and Velocity independently modulate FM");
    check(fmVel!=capture(vel,nullptr,64,73) && dry==capture(p,nullptr,64,73),"FM velocity responds to note velocity only when assigned");
    for(const auto& changed:{env,vel}) {
        const auto edited=capture(p,&changed);
        check(std::equal(dry.begin(),dry.begin()+2048,edited.begin())&&dry!=edited,
              "live FM depth changes the held note after the edit");
        check(edited==capture(p,&changed,37),"live FM depth is independent of host callback partition");
    }
    auto pitch=p;pitch.tiModulation.filterOsc2PitchDepth=48;
    const auto sweep=capture(pitch);
    check(sweep!=dry && sweep==capture(pitch,nullptr,37),"fixed filter envelope sweeps OSC2 pitch independently of host block size");
    p.oscillatorMix=pitch.oscillatorMix=0.;
    check(capture(p)==capture(pitch),"fixed filter envelope pitch leaves isolated OSC1 unchanged");
}
}
int main(int argc,char** argv) {
    for(double rate:{44100.,48000.,96000.})for(unsigned source=0;source<4;++source)for(unsigned amount:{19u,83u,127u}) {
        auto p=patch(source,amount,0);const auto plain=render(p,256,rate);p.tiModulation.lfos[1].destination=16;
        const auto assigned=render(p,256,rate);check(plain==assigned,"zero-depth assignment cannot enable static classic FM");
        check(plain==render(p,37,rate),"static FM output independent of callback partition");
        p.tiModulation.lfos[1].destination=0;p.tiModulation.classicFmAmount=0;const auto off=render(p,256,rate);
        check(off!=plain,"static classic FM has an audible effect without a modulation assignment");
        p.tiModulation.lfos[1].destination=16;check(off==render(p,256,rate),"FM0 zero-depth assignment remains a null");
        auto moving=patch(source,0,0);auto target=patch(source,83,0);
        const auto edit=render(moving,256,rate,&target);moving.tiModulation.lfos[1].destination=target.tiModulation.lfos[1].destination=16;
        check(edit==render(moving,37,rate,&target),"held static FM edits agree with assigned zero-depth path");
    }
    auto p=patch(2,83,0);std::ostringstream text;check(virion::savePreset(text,p),"FM controls save");virion::Patch loaded;std::istringstream input(text.str());check(virion::loadPreset(input,loaded),"FM controls load");
    check(render(p,256,48000)==render(loaded,37,48000),"FM controls roundtrip to exact audio");
    for(unsigned source=4;source<7;++source) {
        auto x=patch(source,83,0),off=x;off.tiModulation.classicFmAmount=0;
        check(render(x,256,48000)==render(off,256,48000),"unsupported external FM sources keep their existing null");
    }
    auto native=patch(0,83,0),nativeOff=native;native.tiModulation.enabled=nativeOff.tiModulation.enabled=false;nativeOff.tiModulation.classicFmAmount=0;
    check(render(native,256,48000)!=render(nativeOff,256,48000),"static FM works with the TI matrix disabled");
    auto hyper=native;hyper.oscillator2=virion::Waveform::saw;hyper.ti2HyperSaw[1]=true;hyper.fmMode=virion::FmMode::linear;
    auto noHyperResources=std::make_unique<virion::Engine>();
    check(!noHyperResources->setPatch(hyper),"A resource-free engine rejects the HyperSaw algorithm");
    depthControls(patch(2,0,0));

    using namespace virion;
    auto pwm=patch(2,0,0);pwm.tiModulation.enabled=false;
    pwm.oscillator1=pwm.oscillator2=Waveform::pulse;
    pwm.pulseWidth=pwm.pulseWidth2=.5;
    pwm.tiModulation.pulseWidthVelocity=-32;
    for(double mix:{0.,1.}) {
        pwm.oscillatorMix=mix;
        auto manual=pwm;manual.tiModulation.pulseWidthVelocity=0;
        const auto dry=render(manual,64,48000);
        manual.pulseWidth=manual.pulseWidth2=.5+.5*(-32./64)*(100./127);
        const auto modulated=render(pwm,37,48000);
        check(modulated!=dry&&modulated==render(manual,64,48000),"PWM Velocity offsets the width of each Classic oscillator");
    }
    WavetableLibrary sampled;
    std::vector<float> sine(64);
    for(size_t i=0;i<sine.size();++i)sine[i]=float(std::sin(2*pi*i/sine.size()));
    check(sampled.tables[1].prepare({sine}),"sampled FM control fixture prepares");
    auto table=patch(2,0,0);table.oscillator2=Waveform::wavetable;table.wavetableIds[1]=1;
    table.ti2WavePhase=true;table.ti2WaveFmMode=0;table.ti2OscInitPhase=1;
    auto sampledOnly=std::make_unique<Engine>();
    check(sampledOnly->setWavetables(&sampled) && !sampledOnly->setPatch(table),
          "A sampled table alone cannot provide native TI2 wavetable FM");

    ti2::WaveLibrary decodedFixture;
    decodedFixture.indexSharpness.fill(32768);
    auto& cycle=decodedFixture.waves[1];cycle.frames=1;cycle.bands.push_back({0x7fffff,32,32,false});
    for(unsigned i=0;i<=sine.size();++i)cycle.samples.push_back(int32_t(std::lround(sine[i%sine.size()]*0x400000)));
    ti2::OscillatorTables oscillatorFixture;
    oscillatorFixture.rateOffset=0x18b4ec;
    oscillatorFixture.hasPitchWarp=oscillatorFixture.hasSubMix=true;
    for(unsigned i=0;i<65;++i)
        oscillatorFixture.exponential[i]=int32_t(std::min(8388607.0,std::round(std::exp2(double(i)/64-1)*8388608.0)));
    oscillatorFixture.distribution.fill(0x400000);
    for(unsigned i=19;i<28;++i)oscillatorFixture.distribution[i]=0x7fffff;
    for(unsigned i=0;i<13;++i)oscillatorFixture.pitchWarp[i]=int32_t(i*65536u);
    for(unsigned i=0;i<5;++i)oscillatorFixture.density[i]=int32_t(std::min(8388607u,i*2097152u));
    for(unsigned i=0;i<33;++i)
        oscillatorFixture.spread[i]=oscillatorFixture.subMix[i]=oscillatorFixture.pairedGain[i]=
            int32_t(std::min(8388607u,i*262144u));
    std::fill_n(oscillatorFixture.impulse.begin(),128,0x7fffff);
    hyper.hyperDensity={58,58,0};hyper.hyperSpread={24,24,0};
    const auto checkHyperDepths=[&](const Patch& source,bool changesAudio) {
        auto depth=source;
        depth.tiModulation.filterFmDepth=32;depth.tiModulation.velocityFmDepth=32;
        const auto neutral=render(source,64,48000,nullptr,nullptr,&oscillatorFixture);
        check(std::any_of(neutral.begin(),neutral.end(),[](float sample){return sample!=0.f;}),
              "The resource-backed HyperSaw control produces audio");
        check((neutral!=render(depth,37,48000,nullptr,nullptr,&oscillatorFixture))==changesAudio,
              "Fixed FM depth reaches only its applicable HyperSaw Cross-Sync receiver");
    };
    checkHyperDepths(hyper,true);
    std::swap(hyper.oscillator1,hyper.oscillator2);
    hyper.ti2HyperSaw={true,false,false};hyper.oscillatorMix=0;
    checkHyperDepths(hyper,false);
    depthControls(table,&decodedFixture,&oscillatorFixture);
    table.ti2WaveFmMode=1;depthControls(table,&decodedFixture,&oscillatorFixture);
    table.ti2WavePWM[1]=true;
    table.ti2WavePWMWidth[1]=48;
    auto manual=table;
    for (const int velocity : {16, 32, 64, 96}) {
        for (const int depth : {-4, 4}) {
            table.tiModulation.pulseWidthVelocity=std::int8_t(depth);
            manual.ti2WavePWMWidth[1]=std::uint8_t(48 + depth*velocity/64);
            check(render(table,37,48000,nullptr,&decodedFixture,&oscillatorFixture,velocity)==
                  render(manual,64,48000,nullptr,&decodedFixture,&oscillatorFixture,velocity),
                  "integer-equivalent TI Wave PWM velocity offsets match the static width");
        }
    }
    table.tiModulation.pulseWidthVelocity=1;
    const auto halfStep=render(table,37,48000,nullptr,&decodedFixture,&oscillatorFixture,32);
    for (const int width : {48, 49}) {
        manual.ti2WavePWMWidth[1]=std::uint8_t(width);
        check(halfStep!=render(manual,64,48000,nullptr,&decodedFixture,&oscillatorFixture,32),
              "fractional TI Wave PWM velocity is distinct from either adjacent width");
    }
    if(argc==3) {
        ti2::WaveLibrary decoded;ti2::OscillatorTables oscillators;
        std::ifstream waveInput(argv[1]),oscillatorInput(argv[2]);
        check(ti2::loadWaveLibrary(waveInput,decoded)&&ti2::loadOscillatorTables(oscillatorInput,oscillators),
              "optional native FM resources load");
        table.ti2WavePWM[1]=false;table.tiModulation.pulseWidthVelocity=0;
        for(unsigned mode:{0u,1u}) {
            table.ti2WaveFmMode=std::uint8_t(mode);
            depthControls(table,&decoded,&oscillators);
        }
    }
    std::cout<<"PASS: fixed OSC2 pitch, pulse width and FM controls, held edits, rates/partitions, state and allocation checks\n";
}
