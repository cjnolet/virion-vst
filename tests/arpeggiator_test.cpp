#include "virion/arpeggiator.hpp"
#include "virion/engine.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>
#include <tuple>
#include <vector>

namespace {
void check(bool value,const char* message){if(!value){std::cerr<<message<<'\n';std::exit(1);}}
using Note=std::tuple<unsigned,bool,int,int>;
std::vector<Note> run(virion::Arpeggiator& arp,unsigned frames,double tempo=120) {
    std::vector<Note> notes;
    for(unsigned frame=0;frame<frames;++frame)arp.tick(48000,tempo,[&](bool on,int note,int velocity){notes.emplace_back(frame,on,note,velocity);});
    return notes;
}
std::vector<int> pitches(const std::vector<Note>& events){std::vector<int> result;for(const auto& e:events)if(std::get<1>(e))result.push_back(std::get<2>(e));return result;}
virion::ArpSettings settings(virion::ArpMode mode){virion::ArpSettings s;s.mode=mode;s.pattern=0;s.userLength=1;return s;}

void verifyTIArpInputPan() {
    using namespace virion;
    const auto render = [](double sampleRate, ArpMode mode, unsigned stepVelocity, bool routed) {
        auto engine = std::make_unique<Engine>();
        engine->prepare(sampleRate);
        auto patch = engine->patch();
        patch.oscillator1 = Waveform::sine;
        patch.oscillatorMix = 0.;
        patch.filter1Mode = patch.filter2Mode = FilterMode::bypass;
        patch.arpeggiator = settings(mode);
        patch.arpeggiator.steps[0].velocity = static_cast<std::uint8_t>(stepVelocity);
        patch.tiModulation.enabled = true;
        auto& slot = patch.tiModulation.slots[0];
        slot.source = routed ? 28 : 0;
        slot.destinations[0] = 3;
        slot.amounts[0] = 16;
        check(engine->setPatch(patch), "TI Arp Input pan fixture configures");
        std::array<std::array<float, 512>, 2> audio{};
        engine->noteOn(60,100);
        engine->render(audio[0].data(),audio[1].data(),audio[0].size());
        return audio;
    };
    const auto energy = [](const auto& channel) {
        double sum = 0.;
        for (const auto value : channel) sum += double(value)*value;
        return sum;
    };
    for (const auto rate : {44100.,48000.}) {
        const auto neutral = render(rate,ArpMode::up,64,false);
        check(energy(neutral[0])>0. && neutral==render(rate,ArpMode::up,64,true),
              "TI Arp Input centers exactly at step velocity 64");
        const auto low = render(rate,ArpMode::up,11,true);
        const auto high = render(rate,ArpMode::up,115,true);
        const auto idle = render(rate,ArpMode::off,115,true);
        check(energy(low[0])>energy(low[1]) && energy(high[0])<energy(high[1]),
              "TI Arp Input pans in opposite directions across its MIDI midpoint");
        check(energy(idle[0])>energy(idle[1]), "Inactive TI Arp Input keeps the original raw-zero value");
        check(render(rate,ArpMode::up,0,true)==render(rate,ArpMode::up,1,true),
              "Enabled zero-velocity steps keep the scheduler's one-byte floor");
    }
}

void verifyHostTempo() {
    // The default clock division is a sixteenth note. Compare actual event
    // timestamps with musical time, including host BPM outside the old knob.
    for(const double rate:{44100.,48000.})for(const double tempo:{60.,120.,240.})
        for(const bool sync:{false,true})for(const double legacyTempo:{63.,190.}) {
            virion::Arpeggiator arp;auto s=settings(virion::ArpMode::up);
            s.tempoSync=sync;s.tempo=legacyTempo;
            check(arp.configure(s,nullptr),"Host tempo fixture configures");arp.noteOn(60,100);
            const auto frames=static_cast<unsigned>(rate*1.1);
            std::vector<unsigned> actual,expected;
            for(unsigned i=0;i<frames;++i)arp.tick(rate,tempo,[&](bool on,int,int){if(on)actual.push_back(i);});
            for(unsigned step=0;;++step) {
                const auto frame=static_cast<unsigned>(std::llround(step*rate*60/(tempo*4)));
                if(frame>=frames)break;
                expected.push_back(frame);
            }
            check(actual==expected,"Every legacy tempo/sync setting follows the host at both sample rates");
            check(arp.settings().tempoSync==sync && arp.settings().tempo==legacyTempo,
                  "Retired tempo fields remain intact for preset round trips");
        }
    {
        virion::Arpeggiator arp;auto s=settings(virion::ArpMode::up);s.tempoSync=false;s.tempo=190;
        check(arp.configure(s,nullptr),"Live host tempo fixture configures");arp.noteOn(60,100);
        std::vector<unsigned> starts;
        for(unsigned i=0;i<24001;++i)arp.tick(48000,i<3000?120:60,
            [&](bool on,int,int){if(on)starts.push_back(i);});
        check(starts==std::vector<unsigned>({0,9000,21000}),
              "A live host tempo change preserves the remaining musical phase");
    }
    {
        virion::Arpeggiator arp;auto s=settings(virion::ArpMode::up);s.tempoSync=false;s.tempo=190;
        check(arp.configure(s,nullptr),"Legacy tempo edit fixture configures");arp.noteOn(60,100);
        std::vector<unsigned> starts;
        for(unsigned i=0;i<24001;++i) {
            if(i==3500){s.tempoSync=true;s.tempo=63;check(arp.configure(s,nullptr),"Legacy field edit configures");}
            arp.tick(48000,120,[&](bool on,int,int){if(on)starts.push_back(i);});
        }
        check(starts==std::vector<unsigned>({0,6000,12000,18000,24000}),
              "Legacy tempo edits cannot retime or restart host-clocked playback");
    }
    for(const double invalid:{std::numeric_limits<double>::quiet_NaN(),std::numeric_limits<double>::infinity()}) {
        virion::Arpeggiator arp;auto s=settings(virion::ArpMode::up);s.tempoSync=false;s.tempo=190;
        check(arp.configure(s,nullptr),"Invalid host tempo fixture configures");arp.noteOn(60,100);
        const auto notes=run(arp,6001,invalid);
        check(notes==std::vector<Note>({{0,true,60,100},{3000,false,60,0},{6000,true,60,100}}),
              "Nonfinite host tempo uses the safe host fallback, never the saved local BPM");
    }
    {
        // The MPC's shared-bank scheduler uses this entry point rather than
        // each bank rendering its own arpeggiator. It must use the same clock.
        virion::Engine engine;engine.prepare(48000);
        auto patch=engine.patch();patch.arpeggiator=settings(virion::ArpMode::up);
        patch.arpeggiator.tempoSync=false;patch.arpeggiator.tempo=190;
        engine.setPatch(patch);engine.setTempo(60);engine.holdArpeggiatorKey(60,100);
        std::vector<unsigned> starts;
        for(unsigned frame=0;frame<24001;++frame)
            engine.tickBankArpeggiator([&](bool on,int,int){if(on)starts.push_back(frame);});
        check(starts==std::vector<unsigned>({0,12000,24000}),
              "Shared voice-bank arpeggiation follows host BPM despite legacy local tempo settings");
    }
}

void verifyTIMatrixArp() {
    using namespace virion;
    Arpeggiator arp;
    const auto trace = [&](unsigned frames, auto update) {
        std::vector<Note> events;
        for (unsigned i=0; i<frames; ++i) {
            update(i);
            arp.tick(48000,120,[&](bool on,int note,int velocity) { events.emplace_back(i,on,note,velocity); });
        }
        return events;
    };
    auto patch = settings(ArpMode::up);
    patch.userLength = 2;
    check(arp.configure(patch,nullptr),"Matrix gate fixture configures");
    arp.noteOn(60,100);
    const auto gateAndSwing = trace(9001,[&](unsigned frame) {
        if (frame==1000) arp.setTIMatrixModulation(-.25,1,0);
    });
    check(gateAndSwing==std::vector<Note>{{0,true,60,100},{3000,false,60,0},
        {6000,true,60,100},{7500,false,60,0},{9000,true,60,100}},
        "Live gate and swing use the original formulas starting at the next unscheduled step");
    check(arp.settings().noteLength==64 && arp.settings().swing==0,
        "Matrix control does not overwrite preset timing");

    arp.reset();
    arp.noteOn(60,100);
    const auto queued = trace(12501,[&](unsigned frame) {
        // The scheduler has already queued the frame 6000 note by frame 5900.
        if (frame==5900) arp.setTIMatrixModulation(-1,0,0);
    });
    check(queued==std::vector<Note>{{0,true,60,100},{3000,false,60,0},
        {6000,true,60,100},{9000,false,60,0},{12000,true,60,100},{12500,false,60,0}},
        "Live note length retains the in-flight release and all queued event timestamps");

    ArpPatternLibrary library;
    library.patterns[1]={{32768,65536,100},{32768,65536,110}};
    library.patterns[2]={{32768,65536,70}};
    library.patterns[3]={{1,1,55}}; // Unplayable after timing quantization.
    arp.reset();
    patch.pattern=1;
    check(arp.configure(patch,&library),"Matrix pattern fixture configures");
    arp.noteOn(60,100);
    const auto patterns = trace(18001,[&](unsigned frame) {
        if (frame==1000) arp.setTIMatrixModulation(0,0,1./63.);
        if (frame==7000) arp.setTIMatrixModulation(0,0,2./63.);
    });
    check(patterns==std::vector<Note>{{0,true,60,100},{3000,false,60,0},
        {6000,true,60,70},{9000,false,60,0},{12000,true,60,100},{15000,false,60,0},
        {18000,true,60,110}},
        "Live pattern selector keeps timing and the cursor, and falls back for an unplayable pattern");
    check(arp.settings().pattern==1 && arp.programSize()==2 && arp.healthy(),
        "Live pattern selection preserves preset state and scheduler health");
}

void verifyArpSchedulingFeedback() {
    using namespace virion;
    ArpPatternLibrary library;
    library.patterns[1]={{32768,65536,100},{50000,65536,110}};
    library.patterns[2]={{20000,65536,76},{55000,65536,118},{32768,65536,0}};
    library.patterns[3]={{1,1,55}}; // Unplayable when selected by feedback.

    for(const double rate:{44100.,48000.})for(const auto mode:{ArpMode::chord,ArpMode::asPlayed,ArpMode::matrix}) {
        auto patch=settings(mode);
        patch.pattern=1;
        Arpeggiator everySample,atScheduling,unmodulated;
        for(auto* arp:{&everySample,&atScheduling,&unmodulated})
            check(arp->configure(patch,&library),"Scheduling-feedback fixture configures");
        std::vector<Note> expected,actual,unchanged;
        unsigned schedulingSamples=0;
        bool scheduledAhead=false,changedMatrix=false;
        for(unsigned frame=0;frame<48000;++frame) {
            for(auto* arp:{&everySample,&atScheduling,&unmodulated}) {
                if(frame==17)arp->noteOn(60,88);
                if(frame==1301)arp->noteOn(65,106);
                if(frame==12400)arp->noteOff(60);
                if(frame==18111)arp->noteOn(72,118);
                if(frame==32223){arp->noteOff(65);arp->noteOff(72);}
            }
            const double bpm=frame<9117?120:frame<21031?137:84;
            // Supply modulation from the preceding rendered sample. Change all
            // three inputs between steps, including while future hits are queued.
            const unsigned sourceFrame=frame?frame-1:0;
            const double length=double(int(sourceFrame*19%401)-200)/384.;
            const double swing=double(sourceFrame*13%509)/508.;
            const double pattern=double((sourceFrame/2131)%4)-1.;
            const auto apply=[&](Arpeggiator& arp){arp.setTIMatrixModulation(length,swing,pattern/63.);};
            const auto record=[&frame](std::vector<Note>& notes){return [&frame,&notes](bool on,int key,int velocity){
                notes.emplace_back(frame,on,key,velocity);
            };};
            apply(everySample);
            everySample.tick(rate,bpm,record(expected));
            unmodulated.tick(rate,bpm,record(unchanged));
            const auto eventsBefore=actual.size();
            bool scheduled=false;
            atScheduling.tick(rate,bpm,record(actual),[&]{
                check(!scheduled && frame>=17,"Scheduling hook runs once per planning sample and stays idle without keys");
                scheduled=true;
                ++schedulingSamples;
                apply(atScheduling);
            });
            scheduledAhead|=scheduled && frame>17 && actual.size()==eventsBefore;
            check(everySample.matrixValue()==atScheduling.matrixValue(),
                  "Scheduling-boundary feedback preserves the matrix output on every sample");
            changedMatrix|=everySample.matrixValue()!=unmodulated.matrixValue();
        }
        check(expected==actual,"Scheduling-boundary feedback preserves every MIDI event and its order");
        check(schedulingSamples>5 && scheduledAhead && changedMatrix &&
              (mode==ArpMode::matrix || expected!=unchanged),"Fixture exercises look-ahead and audible timing changes");
        check(everySample.healthy() && atScheduling.healthy() && atScheduling.idle(),
              "Scheduling-boundary feedback drains scheduled events without overflow");
    }
}
}
int main(int argc,char** argv){
    using virion::ArpMode;
    verifyHostTempo();
    verifyTIArpInputPan();
    for(const auto mode:{ArpMode::up,ArpMode::down,ArpMode::upDown,ArpMode::asPlayed,ArpMode::random,ArpMode::chord,ArpMode::matrix}){
        virion::Arpeggiator arp;check(arp.configure(settings(mode),nullptr),"User arp configures without firmware data");
        arp.noteOn(60,90);arp.noteOn(64,100);arp.noteOn(67,110);
        const auto events=run(arp,24001);const auto notes=pitches(events);
        if(mode==ArpMode::up)check(notes==std::vector<int>({60,64,67,60,64}),"Up order");
        if(mode==ArpMode::down)check(notes==std::vector<int>({67,64,60,67,64}),"Down order");
        if(mode==ArpMode::upDown)check(notes==std::vector<int>({60,64,67,64,60}),"Up/down endpoint handling");
        if(mode==ArpMode::asPlayed)check(notes==std::vector<int>({64,67,60,64,67}),"TI as-played begins on second key");
        if(mode==ArpMode::chord)check(notes.size()==15,"Chord plays held set each step");
        if(mode==ArpMode::random)check(notes.size()==5,"Random emits every step");
        if(mode==ArpMode::matrix)check(notes.empty()&&arp.matrixValue()>0,"Matrix modulates without generated notes");
        if(mode==ArpMode::up){
            check(std::get<0>(events[0])==0&&std::get<0>(events[1])==3000&&std::get<0>(events[2])==6000,"Sample-timed gate and subdivision");
        }
    }
    {
        auto s=settings(ArpMode::upDown);
        s.octaves=3;
        virion::Arpeggiator arp;
        check(arp.configure(s,nullptr,true),"TI imported Up Down configures");
        arp.noteOn(60,100);
        check(pitches(run(arp,42001))==std::vector<int>({60,72,84,84,72,60,60,72}),
              "TI single-key octave sweep repeats both turning pitches");
        arp.reset();
        arp.noteOn(60,100);arp.noteOn(64,100);
        check(pitches(run(arp,42001))==std::vector<int>({60,64,72,76,84,88,84,76}),
              "TI chords reverse without repeating the turning pitch");
        arp.reset();
        check(arp.configure(s,nullptr),"Native Up Down configures");
        arp.noteOn(60,100);
        check(pitches(run(arp,42001))==std::vector<int>({60,72,84,72,60,72,84,72}),
              "Native single-key Up Down retains its existing order");
    }
    virion::Arpeggiator arp;auto s=settings(ArpMode::up);s.octaves=2;
    check(arp.configure(s,nullptr),"Octave config");arp.noteOn(60,90);arp.noteOn(64,90);
    check(pitches(run(arp,18001))==std::vector<int>({60,64,72,76}),"Octave expansion");
    arp.reset();s.octaves=1;s.swing=127;s.userLength=2;check(arp.configure(s,nullptr),"Swing config");arp.noteOn(60,90);
    auto events=run(arp,12001);std::vector<unsigned> starts;
    for(auto e:events)if(std::get<1>(e))starts.push_back(std::get<0>(e));
    check(starts==std::vector<unsigned>({0,9000,12000}),"Swing lengthens then shortens the pair");
    arp.reset();s=settings(ArpMode::up);s.userLength=2;s.steps[1].enabled=false;s.steps[0].velocity=110;
    check(arp.configure(s,nullptr),"Rest config");arp.noteOn(60,90);events=run(arp,12001);
    check(std::get<3>(events.front())==100,"Pattern velocity offsets key velocity");
    check(std::get<0>(events[1])==6000&&std::get<0>(events[2])==12000,"User rest extends preceding event duration and gate share");
    arp.noteOff(60);events=run(arp,1);check(events.empty(),"Last key release preserves the current gate");
    events=run(arp,6000);check(!events.empty()&&!std::get<1>(events[0]),"Released arpeggio ends at its gate without new steps");
    arp.reset();s=settings(ArpMode::up);s.hold=true;check(arp.configure(s,nullptr),"Hold config");
    arp.noteOn(60,100);run(arp,1);arp.noteOff(60);check(!pitches(run(arp,6000)).empty(),"Hold retains released key");
    arp.noteOn(72,100);events=run(arp,6000);check(pitches(events)==std::vector<int>({72}),"New held chord replaces latched keys");
    virion::ArpPatternLibrary library;
    for(std::size_t p=1;p<64;++p)library.patterns[p]={{65536,65536,100}};
    const std::array<unsigned,18> expected{{2,2,3,6,12,24,48,4,9,18,36,4,8,16,32,64,72,96}};
    for(unsigned clock=0;clock<18;++clock){s=settings(ArpMode::up);s.pattern=1;s.clock=static_cast<std::uint8_t>(clock);check(arp.configure(s,&library),"Factory arp compiles");check(arp.programStep(0).duration==expected[clock],"All TI clock divisions and half-even rounding");}
    virion::Engine engine;virion::Patch patch;patch.arpeggiator=settings(ArpMode::up);patch.arpeggiator.pattern=1;
    check(!engine.setPatch(patch)&&engine.patch().arpeggiator.mode==ArpMode::off,"Missing pattern resource rejects patch atomically");
    check(engine.setArpPatterns(&library)&&engine.setPatch(patch),"Factory library attaches outside rendering");
    engine.noteOn(60,100);std::array<float,8192> left{},right{};engine.render(left.data(),right.data(),left.size());
    check(engine.activeVoices()>0,"Arp drives native voices");engine.panic();check(engine.activeVoices()==0,"Panic clears arp and voices");
    if(argc==2){std::ifstream input(argv[1]);std::string error;check(virion::loadArpPatterns(input,library,&error),"User firmware pattern library loads");for(unsigned p=1;p<64;++p){s=settings(ArpMode::up);s.pattern=static_cast<std::uint8_t>(p);check(arp.configure(s,&library),"Every extracted factory pattern compiles");}}
    verifyTIMatrixArp();
    verifyArpSchedulingFeedback();
    std::cout<<"PASS: arp modes, user patterns/rests, hold, octaves, swing, velocity, 18 clocks, resource checks, native voices and live matrix timing\n";
}
