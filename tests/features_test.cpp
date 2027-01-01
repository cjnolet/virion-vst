#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include "ti2_distortion_primary_fixture.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <new>
#include <vector>

using allocation_probe::trackAllocations;
using allocation_probe::allocations;

namespace {
static_assert(virion::tiLfo1PitchSemitones(63)==32.);
static_assert(virion::tiLfo1PitchSemitones(-64)==-32.);
static_assert(virion::tiLfo1PitchSemitones(16, .0625)==.8125);
static_assert(virion::tiLfo1PitchSemitones(16,-.0625)==.09375);
static_assert(virion::tiLfo1PitchSemitones(0, .03125)==.046875);
static_assert(virion::tiLfo1PitchSemitones(0,-.03125)==-.046875);
static_assert(virion::tiLfo1PitchSemitones(0,.00390625)==.005859375);
static_assert(virion::tiLfo1PitchSemitones(61,.125)==32.);
static_assert(virion::tiLfo1PitchSemitones(-61,-.125)==-32.);
void check(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
double filterPower(virion::FilterMode mode, double hz) {
    virion::Filter filter;
    filter.configure(500.0, 0.707, 48000.0);
    double sum = 0.0;
    for (int i = 0; i < 24000; ++i) {
        const double value = filter.process(std::sin(2.0 * virion::pi * hz * i / 48000.0), mode);
        check(std::isfinite(value), "raw filter remains finite");
        if (i >= 12000) sum += value * value;
    }
    return sum / 12000.0;
}
double power(const std::vector<float>& values, std::size_t first, std::size_t last) {
    double result = 0.0;
    for (std::size_t i = first; i < last; ++i) result += values[i] * values[i];
    return result / static_cast<double>(last - first);
}
struct Audio { std::vector<float> left, right; };
Audio render(virion::Engine& engine, std::size_t frames) {
    Audio audio{std::vector<float>(frames), std::vector<float>(frames)};
    engine.render(audio.left.data(), audio.right.data(), frames);
    for (std::size_t i = 0; i < frames; ++i) check(std::isfinite(audio.left[i]) &&
        std::isfinite(audio.right[i]) && std::abs(audio.left[i]) <= 1.0f && std::abs(audio.right[i]) <= 1.0f,
        "engine output finite and bounded");
    return audio;
}
virion::Patch fullPatch() {
    virion::Patch patch;
    patch.oscillator2 = virion::Waveform::pulse;
    patch.subLevel = 0.2; patch.noiseLevel = 0.08;
    patch.filter1Mode = virion::FilterMode::lowpass24;
    patch.filter2Mode = virion::FilterMode::highpass12;
    patch.cutoffHz = 1000; patch.cutoff2Hz = 100;
    patch.filterEnvelopeOctaves = 3.0; patch.keyTracking = 0.5;
    patch.lfos[0].rateHz = 2.3; patch.lfos[1] = {virion::LfoWave::triangle, 0.25, true, 4.0};
    patch.modulationMatrix[0] = {virion::ModSource::lfo1, {{{virion::ModDestination::pulseWidth, 0.2}}}};
    patch.modulationMatrix[1] = {virion::ModSource::lfo2, {{{virion::ModDestination::pan, 0.7}}}};
    patch.modulationMatrix[2] = {virion::ModSource::envelope1, {{{virion::ModDestination::cutoff2, 0.6}}}};
    patch.modulationMatrix[3] = {virion::ModSource::envelope2, {{{virion::ModDestination::pitch, 0.1}}}};
    patch.modulationMatrix[4] = {virion::ModSource::aftertouch, {{{virion::ModDestination::cutoff1, 1.0}}}};
    patch.modulationMatrix[5] = {virion::ModSource::modWheel, {{{virion::ModDestination::oscillatorMix, 0.2}}}};
    patch.effects.distortionMix = 0.15; patch.effects.drive = 3.0;
    patch.effects.chorusMix = 0.2; patch.effects.delayMix = 0.25; patch.effects.reverbMix = 0.2;
    return patch;
}
void bindPrimary(virion::Engine& engine) {
    const auto tables=distortion_native_fixture::primaryTables();
    check(engine.setTI2PrimaryDistortionTables(&tables),"full-chain synthetic native Light resource binds");
}
void panicResetDefaults() {
    using namespace virion;
    auto dirty=std::make_unique<Engine>(),fresh=std::make_unique<Engine>();
    auto patch=fullPatch();patch.unison=UnisonCount::eight;patch.gain=.15;
    patch.oscillator3=Waveform::triangle;patch.oscillator3Level=.3;
    patch.amplitude={0.0,0.0,1.0,.005};patch.effects.delaySeconds=.01;
    for(auto* engine:{dirty.get(),fresh.get()}) {
        bindPrimary(*engine);
        check(engine->setPatch(patch),"panic lifecycle patch configures");
        // Panic preserves patch smoothers; start both with identical targets.
        engine->prepare(48000);
    }
    std::array<float,512> left{},right{},expectedLeft{},expectedRight{};
    allocations=0;trackAllocations=true;
    dirty->pitchBend(7);dirty->modWheel(.8);dirty->aftertouch(.7);dirty->sustain(true);
    for(int note=45;note<61;++note)dirty->noteOn(note,80+note%24);
    for(int block=0;block<8;++block)dirty->render(left.data(),right.data(),left.size());
    for(int note=45;note<61;++note)dirty->noteOff(note);
    check(dirty->activeVoices()==Engine::voiceCount,"panic starts with every voice sustained");
    dirty->panic();
    check(dirty->activeVoices()==0,"panic clears every voice and unison lane");
    dirty->render(left.data(),right.data(),left.size());
    fresh->render(expectedLeft.data(),expectedRight.data(),expectedLeft.size());
    for(std::size_t i=0;i<left.size();++i)
        check(left[i]==0 && right[i]==0 && expectedLeft[i]==0 && expectedRight[i]==0,
            "panic clears active voices and effect history immediately");
    for(int note=45;note<61;++note) {
        dirty->noteOn(note,80+note%24);fresh->noteOn(note,80+note%24);
    }
    bool audible=false;
    for(int block=0;block<40;++block) {
        if(block==8)for(int note=45;note<61;++note){dirty->noteOff(note);fresh->noteOff(note);}
        dirty->render(left.data(),right.data(),left.size());
        fresh->render(expectedLeft.data(),expectedRight.data(),expectedLeft.size());
        check(left==expectedLeft && right==expectedRight,"panic restores sample-exact fresh voice defaults and controller state");
        for(float sample:left)audible=audible || sample!=0;
    }
    check(audible && dirty->activeVoices()==0 && fresh->activeVoices()==0,
        "post-panic notes sound and release without a retained sustain pedal");
    trackAllocations=false;
    check(allocations==0,"full-polyphony panic and replay allocate nothing");
}
void fullMatrixCapacity() {
    using namespace virion;
    auto grouped=std::make_unique<Engine>(),reference=std::make_unique<Engine>();
    Patch full,combined;
    full.oscillator1=full.oscillator2=Waveform::sine;full.gain=.02;
    full.amplitude={0,0,1,.02};full.filter1Mode=full.filter2Mode=FilterMode::bypass;
    for(auto& slot:full.modulationMatrix) {
        slot.source=ModSource::velocity;
        for(auto& target:slot.targets)target={ModDestination::amplitude,1.0/128};
    }
    combined=full;combined.modulationMatrix={};
    combined.modulationMatrix[0]={ModSource::velocity, {{{ModDestination::amplitude,18.0/128}}}};
    check(grouped->setPatch(full)&&reference->setPatch(combined),"all eighteen native matrix routes configure");
    for(auto* e:{grouped.get(),reference.get()}){e->prepare(48000);e->noteOn(69,127);}
    std::array<float,512> left{},right{},expectedLeft{},expectedRight{};
    allocations=0;trackAllocations=true;
    for(unsigned block=0;block<16;++block) {
        if(block==8) {
            full.modulationMatrix.back().targets.back()={ModDestination::none,20};
            combined.modulationMatrix[0].targets[0].amount=17.0/128;
            check(grouped->setPatch(full)&&reference->setPatch(combined),"NONE destination removes a held matrix route");
        }
        grouped->render(left.data(),right.data(),left.size());
        reference->render(expectedLeft.data(),expectedRight.data(),left.size());
        check(left==expectedLeft&&right==expectedRight,"eighteen prepared routes and live NONE edit preserve exact amplitude");
    }
    trackAllocations=false;
    check(allocations==0,"maximum matrix rendering and live update allocate nothing");
}
void matrixModeSelectsOneBank() {
    using namespace virion;
    Patch patch;
    patch.oscillator1=patch.oscillator2=Waveform::sine;
    patch.gain=.04;patch.amplitude={0.,0.,1.,.1};
    patch.filter1Mode=patch.filter2Mode=FilterMode::bypass;
    patch.modulationMatrix[5]={ModSource::velocity, {{{ModDestination::pan,-.75}}}};
    patch.tiModulation.slots[5]={24,{{3,0,0}},{{48,0,0}}};
    const auto capture=[](const Patch& state) {
        auto engine=std::make_unique<Engine>();
        check(engine->setPatch(state),"matrix domain fixture loads");
        engine->prepare(48000);engine->noteOn(69,127);
        return render(*engine,2048);
    };
    for(bool imported:{false,true}) {
        patch.tiModulation.enabled=imported;
        for(auto mode:{MatrixMode::automatic,MatrixMode::ti,MatrixMode::native}) {
            patch.matrixMode=mode;
            const auto audio=capture(patch);
            auto only=patch;
            const bool raw=mode==MatrixMode::ti || (mode==MatrixMode::automatic && imported);
            if(raw) only.modulationMatrix={};
            else only.tiModulation.slots={};
            const auto reference=capture(only);
            check(audio.left==reference.left && audio.right==reference.right,
                  "a populated matrix in the inactive domain contributes no audio");
            const auto left=power(audio.left,0,audio.left.size());
            const auto right=power(audio.right,0,audio.right.size());
            check(raw ? right>3*left : left>3*right,
                  "the selected matrix runs independently of TI import provenance");
        }
    }
    patch.matrixMode=MatrixMode::native;
    const auto noFixedLfo=capture(patch);
    patch.tiModulation.lfo1Depths[0]=32;
    const auto fixedLfo=capture(patch);
    check(fixedLfo.left!=noFixedLfo.left,
          "native matrix selection preserves fixed TI LFO modulation");

    patch.modulationMatrix[2]={ModSource::lfo1,{{{ModDestination::wavetablePosition3,1.},
                                               {ModDestination::classicShape3,1.},
                                               {ModDestination::classicShape2,.25}}}};
    const auto admitted=sanitized(patch,48000.);
    check(admitted.modulationMatrix[2].targets[0].destination==ModDestination::none &&
          admitted.modulationMatrix[2].targets[1].destination==ModDestination::none &&
          admitted.modulationMatrix[2].targets[2].destination==ModDestination::classicShape2,
          "older Native patches clear only their direct Oscillator 3 routes");
    patch.matrixMode=MatrixMode::ti;
    patch.ti2PitchControls=true;patch.ti2OscInitPhase=64;
    patch.oscillatorMix=.5;patch.detuneCents=0;
    patch.tiModulation.lfo1Depths={};
    patch.tiModulation.slots[0]={24,{{88,0,0}},{{63,0,0}}};
    const auto matrixPhase=capture(patch);
    patch.tiModulation.slots[0].destinations[0]=0;
    const auto disabled=capture(patch);
    check(matrixPhase.left!=disabled.left || matrixPhase.right!=disabled.right,
          "recovered TI ordinal88 reaches note-on phase through the matrix");
    patch.tiModulation.lfos[0].destination=88;
    patch.tiModulation.lfos[0].amount=63;
    patch.tiModulation.lfos[0].trigger=33;
    const auto lfoPhase=capture(patch);
    check(lfoPhase.left!=disabled.left || lfoPhase.right!=disabled.right,
          "recovered TI ordinal88 also receives the assignable LFO at note-on");
    check(hasTIMatrixDestination(88)&&!hasTIMatrixDestination(128),
          "recovered phase receiver is in the TI ordinal domain, out-of-range values are not");
}
void tiSawEnvelope() {
    using namespace virion;
    for (const double rate : {44100., 48000.}) {
        const auto duration = static_cast<std::size_t>(rate / 16.);
        const auto capture = [&](int amount, bool envelope) {
            auto engine = std::make_unique<Engine>();
            Patch patch;
            patch.oscillator1 = patch.oscillator2 = Waveform::sine;
            patch.filter1Mode = patch.filter2Mode = FilterMode::bypass;
            patch.amplitude = {0., 0., 1., .01};
            patch.gain = .08;
            patch.lfos[1].waveform = LfoWave::saw;
            patch.lfos[1].rateHz = 8.;
            patch.tiModulation.enabled = true;
            patch.tiModulation.lfos[1].envelope = envelope;
            patch.tiModulation.lfos[1].destination = 1;
            patch.tiModulation.lfos[1].amount = static_cast<std::int8_t>(amount);
            check(engine->setPatch(patch), "TI saw envelope patch configures");
            engine->prepare(rate);
            engine->noteOn(69, 127);
            return render(*engine, 2 * duration);
        };
        const auto carrier = capture(0, true);
        const auto risingVolume = capture(32, true);
        const auto fallingVolume = capture(-32, true);
        const auto repeatingSaw = capture(32, false);
        const auto relativePower = [&](const Audio& audio, std::size_t start, std::size_t end) {
            return power(audio.left, start, end) / power(carrier.left, start, end);
        };
        check(relativePower(risingVolume, 64, 512) > 1.6 &&
              relativePower(fallingVolume, 64, 512) < .5,
              "TI saw envelope starts positive for both modulation polarities");
        const auto beforeEnd = relativePower(risingVolume, duration - 512, duration - 64);
        check(beforeEnd > 1. && beforeEnd < 1.25,
              "TI saw envelope decays toward the unmodulated carrier");
        check(std::equal(risingVolume.left.begin() + duration + 64, risingVolume.left.end(),
                         carrier.left.begin() + duration + 64) &&
              std::equal(fallingVolume.right.begin() + duration + 64, fallingVolume.right.end(),
                         carrier.right.begin() + duration + 64),
              "after a half period the TI saw envelope stops modulating");
        check(relativePower(repeatingSaw, 64, 512) < .5,
              "the ordinary TI saw LFO remains bipolar");
    }
}
void tiAssignableLfoDepth() {
    using namespace virion;
    Patch patch;
    patch.oscillator1 = patch.oscillator2 = Waveform::sine;
    patch.filter1Mode = FilterMode::lowpass12;
    patch.filter2Mode = FilterMode::bypass;
    patch.cutoffHz = 270.;
    patch.amplitude = {0., 0., 1., .01};
    patch.gain = .08;
    patch.tiModulation.enabled = true;
    for (auto& lfo : patch.lfos) lfo = {LfoWave::square, .1, false, 1.};
    const auto capture = [](const Patch& settings) {
        auto engine = std::make_unique<Engine>();
        check(engine->setPatch(settings), "TI assignable LFO depth patch configures");
        engine->prepare(44100.);
        engine->noteOn(69, 127);
        // Both square LFOs stay at +1 for this entire render.
        return render(*engine, 4096);
    };
    const auto sameAudio = [](const Audio& a, const Audio& b) {
        return a.left == b.left && a.right == b.right;
    };
    auto pitchFixed = patch;
    pitchFixed.tiModulation.lfo1Depths[0] = 32;
    auto pitchAssigned = patch;
    pitchAssigned.tiModulation.lfos[1].destination = 45;
    pitchAssigned.tiModulation.lfos[1].amount = 32;
    const auto pitchOracle = capture(pitchFixed);
    check(!sameAudio(pitchOracle, capture(patch)) && sameAudio(pitchOracle, capture(pitchAssigned)),
          "assignable LFO 2 reaches the fixed LFO 1 pitch depth this tick");
    pitchAssigned.tiModulation.lfos[0].destination = 101;
    pitchAssigned.tiModulation.lfos[0].amount = 16;
    pitchAssigned.tiModulation.lfos[1].amount = 16;
    check(sameAudio(pitchOracle, capture(pitchAssigned)),
          "LFO 1 still updates the LFO 2 assignable amount before its contribution");

    auto panAssigned = patch;
    auto& pan = panAssigned.tiModulation.lfos[0];
    auto& writer = panAssigned.tiModulation.lfos[1];
    pan.destination = 3;
    writer.destination = 100;
    for (int8_t depth : {-32, 32}) {
        writer.amount = depth;
        auto direct = patch;
        direct.tiModulation.lfos[0] = pan;
        direct.tiModulation.lfos[0].amount = depth;
        const auto directAudio = capture(direct);
        check(!sameAudio(directAudio, capture(patch)) &&
              sameAudio(directAudio, capture(panAssigned)),
              "LFO 2 updates LFO 1's zero-base assignable amount on the same tick");
    }
    pan.destination = 0;
    auto inactive = panAssigned;
    inactive.tiModulation.lfos[1].amount = 0;
    check(sameAudio(capture(inactive), capture(panAssigned)),
          "LFO 2 assignable amount does not produce audio with the LFO 1 receiver off");
    auto cutoffFixed = patch;
    cutoffFixed.tiModulation.lfo2Depths[2] = -32;
    auto cutoffAssigned = patch;
    cutoffAssigned.tiModulation.lfos[0].destination = 54;
    cutoffAssigned.tiModulation.lfos[0].amount = -32;
    const auto cutoffOracle = capture(cutoffFixed);
    check(!sameAudio(cutoffOracle, capture(patch)) && sameAudio(cutoffOracle, capture(cutoffAssigned)),
          "assignable LFO 1 reaches the fixed LFO 2 cutoff depth with signed amount");
}
void staticNoiseColor() {
    using namespace virion;
    auto colored = std::make_unique<Engine>();
    auto white = std::make_unique<Engine>();
    Patch patch;
    patch.oscillator12Level = 0.;
    patch.noiseLevel = .5;
    patch.gain = .2;
    patch.filter1Mode = patch.filter2Mode = FilterMode::bypass;
    patch.amplitude = {0., 0., 1., .02};
    for (auto* engine : {colored.get(), white.get()}) {
        check(engine->setPatch(patch), "static Noise Color fixture configures");
        engine->prepare(48000.);
        engine->noteOn(69, 127);
    }
    const auto center = render(*colored, 267), neutral = render(*white, 267);
    check(center.left == neutral.left && center.right == neutral.right &&
          power(neutral.left, 0, neutral.left.size()) > 1.e-6,
          "center Noise Color produces the same audible white noise without TI modulation");

    patch.tiModulation.noiseColor = 0;
    check(colored->setPatch(patch) && colored->activeVoices() == 1,
          "Noise Color can change without replacing the held voice");
    const auto dark = render(*colored, 257), whiteWhileDark = render(*white, 257);
    check(dark.left.front() != whiteWhileDark.left.front() &&
          power(dark.left, 0, dark.left.size()) < .25 * power(whiteWhileDark.left, 0, whiteWhileDark.left.size()),
          "Noise Color applies a low emphasis on the next control tick without TI modulation");

    patch.tiModulation.noiseColor = 64;
    check(colored->setPatch(patch), "Noise Color returns to center on the held note");
    const auto reset = render(*colored, 257), whiteAfterDark = render(*white, 257);
    check(reset.left == whiteAfterDark.left && reset.right == whiteAfterDark.right,
          "center Noise Color immediately restores the same white-noise stream");
}
void oscillator3Modes() {
    using namespace virion;
    WavetableLibrary tables;
    std::vector<float> sine(64),triangle(64);
    for(size_t i=0;i<sine.size();++i) {
        sine[i]=float(std::sin(2*pi*i/sine.size()));
        triangle[i]=float(Oscillator::raw(Waveform::triangle,double(i)/sine.size(),.5));
    }
    check(tables.tables[1].prepare({sine,triangle}),"Slave wavetable fixture prepares");

    Patch patch;
    patch.oscillator2=Waveform::classic;
    patch.oscillator3=Waveform::wavetable; // Neither Off nor Slave uses this independent source.
    patch.wavetableIds[2]=99;
    patch.classicShapes[1]=.32;
    patch.oscillatorMix=1.;
    patch.detuneCents=0.;
    patch.ti2FineRaw=0;
    patch.ti2OscInitPhase=32;
    patch.gain=.06;
    patch.amplitude={0.,0.,1.,.02};
    patch.filter1Mode=patch.filter2Mode=FilterMode::bypass;
    patch.tiModulation.enabled=true;
    patch.tiModulation.slots[0]={2,{{97,0,0}},{{42,0,0}}}; // Pressure targets the independent OSC3 volume.

    const auto held=[&](Patch initial,Patch edited,Oscillator3Routing mode,double pressure=0.) {
        auto synth=std::make_unique<Engine>();
        check(synth->setWavetables(&tables),"OSC2 library installs");
        initial.oscillator3Routing=edited.oscillator3Routing=mode;
        check(synth->setPatch(initial),"Off and Slave ignore the inactive independent OSC3 resource");
        synth->prepare(48000.);
        synth->noteOn(60,112);
        render(*synth,2048);
        check(synth->setPatch(edited)&&synth->activeVoices()==1,"OSC3 controls update on the held note");
        synth->aftertouch(pressure);
        render(*synth,8192);
        return render(*synth,1024);
    };
    const auto contribution=[&](const Patch& initial,const Patch& edited,double pressure=0.) {
        const auto primary=held(initial,edited,Oscillator3Routing::off,pressure);
        auto combined=held(initial,edited,Oscillator3Routing::slave,pressure);
        for(size_t i=0;i<combined.left.size();++i) {
            combined.left[i]-=primary.left[i];
            combined.right[i]-=primary.right[i];
        }
        return combined;
    };
    const auto equal=[](const Audio& a,const Audio& b) {
        return a.left==b.left&&a.right==b.right;
    };
    const auto audible=[](const Audio& audio) {
        return power(audio.left,0,audio.left.size())>1.e-6;
    };

    const auto baseline=contribution(patch,patch);
    check(audible(baseline),"Slave adds a Classic voice when OSC2 is audible");
    auto local=patch;
    local.oscillator3Level=1.;
    local.oscillator3Semitones=19.;
    local.oscillator3DetuneCents=-36.;
    check(equal(contribution(patch,local,.48),baseline),
          "Local OSC3 edits and its volume modulation leave the held Slave unchanged");

    auto pitched=patch;
    pitched.oscillator2Semitones=12.;
    check(!equal(contribution(patch,pitched),baseline),"Held OSC2 pitch edits reach the Classic Slave");
    auto reshaped=patch;
    reshaped.classicShapes[1]=.81;
    check(!equal(contribution(patch,reshaped),baseline),"Held OSC2 shape edits reach the Classic Slave");
    auto modulated=patch;
    modulated.tiModulation.slots[0]={2,{{14,11,0}},{{21,17,0}}};
    check(!equal(contribution(patch,modulated,.48),baseline),
          "OSC2 pitch and shape pressure assignments reach the Classic Slave");

    auto muted=patch;
    muted.oscillatorMix=0.;
    check(equal(held(patch,muted,Oscillator3Routing::off),held(patch,muted,Oscillator3Routing::slave)),
          "Settled OSC2 balance mute removes the held Slave contribution");

    auto advanced=patch;
    advanced.oscillator2=Waveform::wavetable;
    advanced.wavetableIds[1]=1;
    auto advancedPhase=advanced;
    advancedPhase.ti2OscInitPhase=64;
    check(audible(contribution(advanced,advanced)),"Slave stays audible with an advanced OSC2 source");
    check(!equal(contribution(advanced,advanced),contribution(advancedPhase,advancedPhase)),
          "The advanced OSC2 Slave has its own Phase Init response");
    auto repositioned=advanced;
    repositioned.wavetablePositions[1]=1.;
    check(!equal(contribution(advanced,advanced),contribution(advanced,repositioned)),
          "The held wavetable position changes the Classic Slave shape");

    auto original=std::make_unique<Engine>();
    patch.oscillator3Routing=Oscillator3Routing::classic;
    patch.oscillator3Level=.7;
    patch.oscillator12Level=0.;
    check(original->setPatch(patch),"Classic can be selected with an old third wavetable setting");
    check(original->patch().oscillator3==Waveform::classic,"Classic resolves its own source to a Classic waveform");
}
void staticPunchIntensity() {
    using namespace virion;
    constexpr double sampleRate = 48000.;
    constexpr std::size_t punchSamples = std::size_t(.008 * sampleRate);
    auto capture = [](bool tiModulationEnabled, std::uint8_t intensity) {
        auto engine = std::make_unique<Engine>();
        Patch patch;
        patch.oscillator1 = Waveform::sine;
        patch.oscillatorMix = 0.;
        patch.gain = .1;
        patch.filter1Mode = patch.filter2Mode = FilterMode::bypass;
        patch.amplitude = {0., 0., 1., .02};
        patch.tiModulation.enabled = tiModulationEnabled;
        patch.tiModulation.punch = intensity;
        check(engine->setPatch(patch), "unassigned Punch Intensity fixture configures");
        engine->prepare(sampleRate);
        engine->noteOn(69, 127);
        return render(*engine, 1024);
    };
    for (const bool tiModulationEnabled : {false, true}) {
        const auto neutral = capture(tiModulationEnabled, 0);
        const auto punched = capture(tiModulationEnabled, 127);
        check(power(punched.left, 0, punchSamples) > 1.25 * power(neutral.left, 0, punchSamples),
              "unassigned Punch Intensity raises the note onset with or without TI modulation");
        check(std::equal(punched.left.begin() + punchSamples, punched.left.end(),
                         neutral.left.begin() + punchSamples) &&
              std::equal(punched.right.begin() + punchSamples, punched.right.end(),
                         neutral.right.begin() + punchSamples),
              "Punch leaves the held-note signal sample-exact after the onset");
    }
}
}

int main() {
    using namespace virion;
    fullMatrixCapacity();matrixModeSelectsOneBank();
    tiSawEnvelope();
    tiAssignableLfoDepth();
    staticNoiseColor();
    staticPunchIntensity();
    oscillator3Modes();
    check(filterPower(FilterMode::lowpass12, 100) > 1000 * filterPower(FilterMode::lowpass12, 5000), "LP12 response");
    check(filterPower(FilterMode::lowpass12, 5000) > 100 * filterPower(FilterMode::lowpass24, 5000), "LP24 steeper slope");
    check(filterPower(FilterMode::highpass12, 5000) > 500 * filterPower(FilterMode::highpass12, 100), "HP12 response");
    check(filterPower(FilterMode::highpass12, 100) > 100 * filterPower(FilterMode::highpass24, 100), "HP24 steeper slope");
    check(filterPower(FilterMode::bandpass, 500) > 10 * filterPower(FilterMode::bandpass, 5000), "bandpass peak");
    check(filterPower(FilterMode::notch, 5000) > 1000 * filterPower(FilterMode::notch, 500), "notch rejection");
    check(std::abs(filterPower(FilterMode::bypass, 100) - 0.5) < 1e-10, "filter bypass");
    Filter moving;
    for (int i = 0; i < 192000; ++i) {
        if (i % 16 == 0) moving.configure(1000.0 * std::exp2(4 * std::sin(i * 0.005)), 10, 48000);
        const double value = moving.process(std::sin(i * 0.13) * 0.1, FilterMode::lowpass24);
        check(std::isfinite(value) && std::abs(value) < 100, "raw high-Q filter remains bounded under fast modulation");
    }

    // Allocate resource banks during setup; processing allocations are checked below.
    auto envelopeStorage = std::make_unique<Engine>(); auto& envelope = *envelopeStorage;
    Patch patch; patch.cutoffHz = 120.0; patch.filterEnvelopeOctaves = 5;
    patch.filterEnvelope = {0.0, 0.25, 0.0, 0.1}; patch.amplitude = {0.0, 0.0, 1.0, 0.01};
    envelope.setPatch(patch); render(envelope, 12000); envelope.noteOn(60, 127);
    const auto sweep = render(envelope, 48000);
    check(power(sweep.left, 480, 4800) > 3 * power(sweep.left, 36000, 48000), "filter envelope opens then closes cutoff");

    auto pannedStorage = std::make_unique<Engine>(); auto& panned = *pannedStorage;
    patch = Patch{}; patch.modulationMatrix[0] = {ModSource::modWheel, {{{ModDestination::pan, 1.0}}}};
    panned.setPatch(patch); panned.modWheel(1.0); panned.noteOn(60, 100); render(panned, 16000);
    const auto pan = render(panned, 4096);
    check(power(pan.left, 0, 4096) < 1e-10 && power(pan.right, 0, 4096) > 0.001, "controller modulation pans voice");

    auto grouped=std::make_unique<Engine>(),separate=std::make_unique<Engine>();
    patch={};
    patch.modulationMatrix[5]={ModSource::modWheel,
        {{{ModDestination::pan,.6},{ModDestination::pitch,-4},{ModDestination::cutoff1,2}}}};
    check(grouped->setPatch(patch),"sixth modulation slot loads with all three targets");
    const auto targets=patch.modulationMatrix[5].targets;
    patch.modulationMatrix={};
    for(std::size_t i=0;i<targets.size();++i)
        patch.modulationMatrix[i]={ModSource::modWheel,{{targets[i]}}};
    check(separate->setPatch(patch),"reference loads the three separate slots");
    for(auto* engine:{grouped.get(),separate.get()}){engine->modWheel(.8);engine->noteOn(60,100);}
    const auto groupAudio=render(*grouped,4096),separateAudio=render(*separate,4096);
    check(groupAudio.left==separateAudio.left && groupAudio.right==separateAudio.right &&
          power(groupAudio.right,0,4096)>power(groupAudio.left,0,4096),
          "one source slot drives all three outputs exactly like three separate slots");
    check(grouped->setPatch(Patch{}),"a held-note edit clears the grouped matrix");
    check(separate->setPatch(Patch{}),"the equivalent held-note edit clears the separate slots");
    const auto clearedGroup=render(*grouped,1024),clearedSeparate=render(*separate,1024);
    check(clearedGroup.left==clearedSeparate.left && clearedGroup.right==clearedSeparate.right,
          "reloading a patch with no matrix clears the live grouped route cache");

    auto serialStorage = std::make_unique<Engine>(), parallelStorage = std::make_unique<Engine>();
    auto& serial = *serialStorage; auto& parallel = *parallelStorage;
    patch = {}; patch.filter1Mode = FilterMode::lowpass24;
    patch.filter2Mode = FilterMode::highpass12; patch.cutoffHz = 1000; patch.cutoff2Hz = 800;
    serial.setPatch(patch); patch.filterRouting = FilterRouting::parallel; parallel.setPatch(patch);
    serial.noteOn(48, 100); parallel.noteOn(48, 100);
    const auto inSeries = render(serial, 12000); const auto inParallel = render(parallel, 12000);
    check(power(inParallel.left, 6000, 12000) > power(inSeries.left, 6000, 12000) * 2,
        "serial and parallel filter routing produce different responses");

    auto eventsStorage = std::make_unique<Engine>(), manualStorage = std::make_unique<Engine>();
    auto& events = *eventsStorage; auto& manual = *manualStorage;
    bindPrimary(events);bindPrimary(manual);
    check(events.setPatch(fullPatch())&&manual.setPatch(fullPatch()),"event full chains include native Light");
    std::array<Event, 7> list{{{0, EventType::modWheel, 0, 0.7}, {0, EventType::aftertouch, 0, 0.6},
        {19, EventType::noteOn, 60, 100}, {511, EventType::pitchBend, 0, 3.0},
        {1000, EventType::sustain, 0, 1}, {2000, EventType::noteOff, 60, 0}, {4096, EventType::sustain, 0, 0}}};
    Audio timed{std::vector<float>(4096), std::vector<float>(4096)};
    check(events.renderEvents(timed.left.data(), timed.right.data(), 4096, list.data(), list.size()), "valid event block");
    manual.modWheel(0.7); manual.aftertouch(0.6);
    Audio reference{std::vector<float>(4096), std::vector<float>(4096)};
    manual.render(reference.left.data(), reference.right.data(), 19); manual.noteOn(60, 100);
    manual.render(reference.left.data()+19, reference.right.data()+19, 492); manual.pitchBend(3);
    manual.render(reference.left.data()+511, reference.right.data()+511, 489); manual.sustain(true);
    manual.render(reference.left.data()+1000, reference.right.data()+1000, 1000); manual.noteOff(60);
    manual.render(reference.left.data()+2000, reference.right.data()+2000, 2096); manual.sustain(false);
    check(timed.left == reference.left && timed.right == reference.right, "sample-accurate events and block independence with full chain");
    const std::array<Event, 2> bad{{{200, EventType::panic, 0, 0}, {100, EventType::noteOn, 60, 100}}};
    const auto saved = timed.left;
    check(!events.renderEvents(timed.left.data(), timed.right.data(), 4096, bad.data(), bad.size()) && timed.left == saved,
        "invalid event block rejected before mutation");
    check(!events.renderEvents(nullptr, nullptr, 0, nullptr, 1), "null event list rejected");
    const Event end{0, EventType::noteOn, 69, 100};
    check(events.renderEvents(nullptr, nullptr, 0, &end, 1), "zero-frame event block");

    Effects effect; effect.prepare(48000);
    EffectsSettings settings; settings.delaySeconds = 0.01; settings.delayFeedback = 0.5; settings.delayMix = 1.0;
    // Isolate the declared delay taps; native Light Mix0 has a real dry gain.
    settings.distortionEnabled=false;
    effect.setSettings(settings, 120, true);
    double early = 0.0;
    for (int i = 0; i <= 960; ++i) {
        const auto value = effect.process({i == 0 ? 1.0 : 0.0, 0.0});
        if (i < 480) early += std::abs(value.left) + std::abs(value.right);
        if (i == 480) check(std::abs(value.left - 1) < 1e-10 && value.right == 0, "delay exact first tap");
        if (i == 960) check(value.left == 0 && std::abs(value.right - 0.5) < 1e-10, "ping-pong feedback tap");
    }
    check(early == 0.0, "delay silent before tap");
    effect.reset(); settings.delaySync = true; settings.delayBeats = 0.25; effect.setSettings(settings, 120, true);
    for (int i = 0; i <= 6000; ++i) {
        const auto value = effect.process({i == 0 ? 1.0 : 0.0, 0.0});
        if (i == 6000) check(std::abs(value.left - 1) < 1e-10, "tempo-synced delay tap");
    }
    effect.reset(); settings = {}; settings.distortionEnabled=false; effect.setSettings(settings, 120, true);
    for (int i = 0; i < 1000; ++i) {
        const Stereo input{std::sin(i * 0.1) * 0.1, std::cos(i * 0.11) * 0.1};
        const auto value = effect.process(input);
        check(value.left == input.left && value.right == input.right, "all-effects bypass is exact");
    }
    effect.reset(); settings.chorusMix = 1.0; effect.setSettings(settings, 120, true);
    double stereoDifference = 0;
    for (int i = 0; i < 48000; ++i) {
        const double input = std::sin(i * 0.1) * 0.1;
        const auto value = effect.process({input, input});
        stereoDifference += std::abs(value.left - value.right);
    }
    check(stereoDifference > 100, "chorus generates stereo modulation");
    effect.reset(); settings = {}; settings.distortionEnabled=false; settings.reverbMix = 1; effect.setSettings(settings, 120, true);
    double tailEarly = 0, tailLate = 0;
    for (int i = 0; i < 480000; ++i) {
        const auto value = effect.process({i == 0 ? 1.0 : 0.0, i == 0 ? 1.0 : 0.0});
        check(std::isfinite(value.left) && std::isfinite(value.right), "reverb impulse finite");
        if (i >= 4800 && i < 48000) tailEarly += value.left * value.left;
        if (i >= 432000) tailLate += value.left * value.left;
    }
    check(tailEarly > 1e-5 && tailLate < tailEarly * 1e-8, "reverb tail exists and decays");
    // Select the remaining Hard approximation explicitly for this harmonic
    // positive control. Native Light fidelity has its independent word checks.
    // Both quadratures retain the shaper's delay without fitting its phase.
    effect.reset(); settings = {}; settings.drive = 10; settings.distortionMix = 1;
    settings.distortionType = 4;
    effect.setSettings(settings, 120, true);
    auto dryDistortion = std::make_unique<Effects>(); dryDistortion->prepare(48000);
    auto drySettings = settings; drySettings.distortionMix = 0;
    dryDistortion->setSettings(drySettings, 120, true);
    double thirdSin = 0, thirdCos = 0, dryThirdSin = 0, dryThirdCos = 0;
    for (int i = 0; i < 48000; ++i) {
        const double input = 0.3 * std::sin(2.0 * pi * 1000 * i / 48000);
        const auto value = effect.process({input, 0.0});
        const auto dry = dryDistortion->process({input, 0.0});
        const double sine = std::sin(2.0 * pi * 3000 * i / 48000);
        const double cosine = std::cos(2.0 * pi * 3000 * i / 48000);
        thirdSin += value.left * sine; thirdCos += value.left * cosine;
        dryThirdSin += dry.left * sine; dryThirdCos += dry.left * cosine;
    }
    check(std::hypot(dryThirdSin, dryThirdCos) / 48000 < 1e-12,
          "dry distortion control has no third harmonic");
    check(std::hypot(thirdSin, thirdCos) / 48000 > 0.02, "distortion generates harmonics");

    auto tailsStorage = std::make_unique<Engine>(); auto& tails = *tailsStorage;
    patch = {}; patch.effects.delaySeconds = 0.1; patch.effects.delayMix = 0.5;
    patch.amplitude = {0.0, 0.0, 1.0, 0.001}; tails.setPatch(patch); render(tails, 12000);
    tails.noteOn(60, 100); render(tails, 2400); tails.allNotesOff(); render(tails, 100);
    check(tails.activeVoices() == 0, "voices finish before effect tail");
    const auto echoes = render(tails, 9600);
    check(power(echoes.left, 2400, 7200) > 1e-5, "effects continue without active voices");
    tails.panic(); check(power(render(tails, 256).left, 0, 256) == 0.0, "panic clears effect tails");
    panicResetDefaults();

    auto realtimeStorage = std::make_unique<Engine>(); auto& realtime = *realtimeStorage;
    bindPrimary(realtime);check(realtime.setPatch(fullPatch()),"realtime full chain includes native Light");
    std::array<float, 512> left{}, right{};
    allocations = 0; trackAllocations = true;
    void* probe = ::operator new(32); ::operator delete(probe);
    trackAllocations = false;
    check(allocations > 0, "allocation instrumentation detects an actual allocation");
    allocations = 0; trackAllocations = true;
    for (int i = 0; i < 48; ++i) {
        realtime.noteOn(40 + i % 40, 100); realtime.pitchBend(1.0); realtime.aftertouch(0.4);
        realtime.modWheel(0.5); realtime.sustain(i % 2 == 0);
        realtime.render(left.data(), right.data(), left.size());
        realtime.noteOff(40 + i % 40);
    }
    auto expanded = fullPatch(); expanded.unison = virion::UnisonCount::eight;
    expanded.oscillator3Level = .3; expanded.oscillator3 = virion::Waveform::triangle;
    expanded.oscillatorSync = true; expanded.fmMode = virion::FmMode::linear; expanded.fmAmount = .5;
    expanded.arpeggiator.mode = virion::ArpMode::up; expanded.arpeggiator.pattern = 0;
    expanded.arpeggiator.userLength = 2;
    check(realtime.setPatch(expanded), "advanced user-arp patch configures");
    realtime.noteOn(60, 100); realtime.noteOn(64, 100);
    for (int i = 0; i < 128; ++i) realtime.render(left.data(), right.data(), left.size());
    realtime.setPatch(fullPatch()); realtime.allNotesOff(); realtime.panic();
    trackAllocations = false;
    check(allocations == 0, "render, events, patch edits and panic do not allocate");

    patch = fullPatch(); const double nan = std::numeric_limits<double>::quiet_NaN();
    patch.subLevel = patch.noiseLevel = patch.cutoff2Hz = patch.resonance2Q = nan;
    patch.filterBalance = patch.filterEnvelopeOctaves = patch.keyTracking = patch.velocityToCutoff = patch.pan = nan;
    patch.effects.drive = patch.effects.distortionMix = patch.effects.chorusMix = patch.effects.delayMix = nan;
    patch.effects.reverbMix = patch.effects.delaySeconds = patch.effects.delayFeedback = patch.effects.delayBeats = nan;
    patch.effects.chorusDepthMs = patch.effects.chorusRateHz = patch.effects.reverbSize = patch.effects.reverbDamping = nan;
    for (auto& slot : patch.modulationMatrix)
        for (auto& target : slot.targets) target.amount = nan;
    for (auto& lfo : patch.lfos) lfo.rateHz = lfo.beatsPerCycle = nan;
    for (auto& env : patch.modulationEnvelopes) env = {nan, nan, nan, nan};
    patch.filterEnvelope = {nan, nan, nan, nan};
    realtime.setPatch(patch); realtime.setTempo(nan); realtime.modWheel(nan); realtime.aftertouch(nan);
    realtime.noteOn(60, 100); render(realtime, 20000);

    for (double rate : {8000.0, 44100.0, 96000.0, 192000.0}) {
        // Wet native Light is48kHz-only. Keep every original rate/filter stress
        // case, with explicit rejection and a separately scoped dry FX chain.
        realtime.panic();patch.effects.distortionEnabled=false;
        check(realtime.setPatch(patch),"rate transition explicitly bypasses native distortion");
        realtime.prepare(rate); patch = fullPatch(); patch.resonanceQ = patch.resonance2Q = 10;
        check(!realtime.setPatch(patch),"wet native Light rejects unsupported Engine rate");
        patch.effects.distortionEnabled=false;
        patch.effects.delayFeedback = 0.95; patch.effects.reverbSize = 1;
        patch.effects.reverbDamping = 0.95; patch.filterEnvelopeOctaves = 8;
        for (const auto mode : {FilterMode::lowpass24, FilterMode::highpass24, FilterMode::bandpass, FilterMode::notch}) {
            patch.filter1Mode = mode; check(realtime.setPatch(patch),"source/filter/other-FX rate stress configures");
            for (int note = 50; note < 66; ++note) realtime.noteOn(note, 127);
            render(realtime, 4096); realtime.allNotesOff(); render(realtime, 4096);
        }
    }
    std::cout << "PASS: filter modes, modulation, events, stereo effects, tails, realtime allocation, rates\n";
}
