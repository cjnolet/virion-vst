#include "ti2_distortion_common_fixture.hpp"
#define VIRION_ADAPTER_TEST
#define VIRION_EFFECTS_TEST_COUNTERS
#define VIRION_PRESET_FEATURE_AUDIT
#include "../mpc/Virion/src/Virion.cpp"
#include "allocation_probe.hpp"
#include "ti2_phaser_fixture.hpp"

#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <iomanip>
#include <iostream>
#include <thread>
#include <vector>

namespace {

constexpr int maxFrames = 512;

void check(bool condition, const char* message) {
    if (condition)
        return;
    std::cerr << "FAIL: " << message << '\n';
    std::exit(1);
}

template <typename Predicate>
bool waitFor(Predicate ready) {
    const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(3);
    do {
        if (ready())
            return true;
        std::this_thread::sleep_for(std::chrono::microseconds(100));
    } while (std::chrono::steady_clock::now() < deadline);
    return ready();
}

struct Block {
    std::array<float, maxFrames> left{}, right{};

    bool silent() const {
        const auto zero = [](float sample) { return sample == 0.f; };
        return std::all_of(left.begin(), left.end(), zero) &&
               std::all_of(right.begin(), right.end(), zero);
    }
};

struct Midi {
    int offset;
    unsigned char status, data1, data2;
};

struct Instance {
    AEffect* effect = createVirionEffect(&callback);
    VstTimeInfo clock{};
    std::atomic<unsigned> healthUpdates{0}, healthUpdatesFromAudio{0};
    std::atomic<unsigned> callbackCountUpdates{0},callbackCountUpdatesFromAudio{0},displayRefreshes{0};
    std::atomic<bool> pauseVisualNotifications{false},visualNotificationsPaused{false};
    std::atomic<int> resizeOnIoChanged{0};
    std::atomic<unsigned> reentrantBlockChanges{0};
    inline static thread_local bool inAudioCallback = false;

    explicit Instance(size_t workers=1) {
        check(effect && effect->dispatcher, "open Virion through the VST factory");
        effect->user = this;
        dispatch(effOpen);
        check(virion().engineWorkerCountRequested()==2,"new projects default to two render workers");
        if (workers != 2)
            virion().set(kEngineWorkerCountIndex,float(workers));
    }

    ~Instance() { dispatch(effClose); }
    Instance(const Instance&) = delete;
    Instance& operator=(const Instance&) = delete;

    Virion& virion() const { return *static_cast<Virion*>(effect->object); }

    static VstIntPtr callback(AEffect* effect, VstInt32 opcode, VstInt32 index,
                              VstIntPtr, void*, float) {
        if (opcode == audioMasterVersion)
            return 2400;
        if (opcode == audioMasterGetTime && effect && effect->user)
            return reinterpret_cast<VstIntPtr>(&static_cast<Instance*>(effect->user)->clock);
        if(opcode==audioMasterUpdateDisplay && effect && effect->user)
            static_cast<Instance*>(effect->user)->displayRefreshes.fetch_add(1,std::memory_order_relaxed);
        if (opcode == audioMasterIOChanged && effect && effect->user) {
            auto& instance = *static_cast<Instance*>(effect->user);
            const int blockSize=instance.resizeOnIoChanged.exchange(0,std::memory_order_acq_rel);
            if(blockSize>0) {
                instance.reentrantBlockChanges.fetch_add(1,std::memory_order_relaxed);
                instance.dispatch(effSetBlockSize,0,blockSize);
                instance.dispatch(effStartProcess);
            }
            return 1;
        }
        if (opcode == audioMasterAutomate && effect && effect->user) {
            auto& instance = *static_cast<Instance*>(effect->user);
            if(!inAudioCallback && instance.pauseVisualNotifications.load(std::memory_order_acquire)) {
                instance.visualNotificationsPaused.store(true,std::memory_order_release);
                while(instance.pauseVisualNotifications.load(std::memory_order_acquire))
                    std::this_thread::sleep_for(std::chrono::microseconds(100));
                instance.visualNotificationsPaused.store(false,std::memory_order_release);
            }
            if (instance.virion().canonicalHostParameter(index) == kSettingsHealthIndex) {
                if (inAudioCallback) instance.healthUpdatesFromAudio.fetch_add(1,std::memory_order_relaxed);
                instance.healthUpdates.fetch_add(1,std::memory_order_release);
            }
            if(instance.virion().canonicalHostParameter(index)==kSettingsMissedCallbacksIndex) {
                if(inAudioCallback)instance.callbackCountUpdatesFromAudio.fetch_add(1,std::memory_order_relaxed);
                instance.callbackCountUpdates.fetch_add(1,std::memory_order_release);
            }
        }
        return 0;
    }

    int health() const {
        const int index = virion().hostParameter(kSettingsHealthIndex);
        check(index >= 0 && index < kNativeMpcParameterLimit && index < effect->numParams,
              "Settings health has an addressable native handle");
        return int(virion().param(kSettingsHealthIndex).toPlain(effect->getParameter(effect,index)));
    }

    bool voiceStealLight() const {
        const int index=virion().hostParameter(kSettingsVoiceStealIndex);
        check(index>=0 && index<kNativeMpcParameterLimit && index<effect->numParams,
              "the independent voice-steal light has an addressable native handle");
        return effect->getParameter(effect,index)>=.5f;
    }

    std::string parameterDisplay(int canonical) const {
        const int index=virion().hostParameter(canonical);
        check(index>=0 && index<effect->numParams,"the display is on the host parameter surface");
        std::array<char,32> value{};
        dispatch(effGetParamDisplay,index,0,value.data());
        return value.data();
    }

    void waitForDisplay() const {
        const auto tick = virion().visualWorkerTick();
        check(waitFor([&] { return virion().visualWorkerTick() >= tick+2; }),"display worker publishes its next edges");
    }

    VstIntPtr dispatch(VstInt32 opcode, int index = 0, VstIntPtr value = 0,
                       void* data = nullptr, float option = 0) const {
        return effect->dispatcher(effect, opcode, index, value, data, option);
    }

    // Workload recipes identify original bank slots, independently of menu order.
    void selectFactoryProgram(int program) const {
        dispatch(effSetProgram,0,virion().presetHostSlot(program));
    }

    void requestThread(bool enabled) const {
        const int index = virion().hostParameter(kEngineThreadIndex);
        check(index >= 0 && index < effect->numParams, "Engine Thread is on the host parameter surface");
        effect->setParameter(effect, index, enabled ? 1.f : 0.f);
        check(virion().engineThreadRequested() == enabled, "host option reaches the instance");
    }

    void start(double rate, int blockSize, bool threaded) {
        clock = {};
        clock.sampleRate = rate;
        clock.tempo = 123;
        clock.flags = kVstTransportPlaying | kVstTempoValid;
        requestThread(threaded);
        dispatch(effSetSampleRate, 0, 0, nullptr, float(rate));
        dispatch(effSetBlockSize, 0, blockSize);
        dispatch(effMainsChanged, 0, 1);
    }

    void loadTone(virion::UnisonCount unison = virion::UnisonCount::one, bool linkedLfo = false, bool phaser = false) {
        virion::Patch tone;
        tone.oscillator1 = tone.oscillator2 = virion::Waveform::sine;
        tone.filter1Mode = tone.filter2Mode = virion::FilterMode::bypass;
        tone.unison = unison;
        tone.amplitude = {.002, .051, .8, .076};
        tone.gain = .05;
        if(phaser) {
            tone.effects.phaserMix=.5;
            tone.effects.phaserDepth=.7;
            tone.effects.phaserRateHz=.8;
            tone.effects.phaserFeedback=.2;
        }
        if(linkedLfo) {
            tone.tiModulation.enabled=true;
            tone.tiModulation.unisonLfoPhase=96;
            tone.tiModulation.lfo1Depths[0]=24;
            tone.tiModulation.lfos[0].trigger=1;
            tone.lfos[0].waveform=virion::LfoWave::triangle;
            tone.lfos[0].rateHz=7;
        }
        const auto values = valuesForPatch(tone);
        const Virion::ChoiceRestoreScope scope(virion());
        for (int index = 0; index < kParamCount; ++index)
            if (index != kEngineWorkerCountIndex)
                virion().set(index, values[size_t(index)]);
    }

    void setUnison(int count) {
        auto& plugin=virion();
        int index=0;
        while(index<kParamCount && plugin.param(index).id!="unison")++index;
        check(index<kParamCount,"Unison is available");
        plugin.set(index,float(count));
    }

    std::vector<uint8_t> savePreset() const {
        void* data = nullptr;
        const auto length = dispatch(effGetChunk, 1, 0, &data);
        check(length > 0 && data, "save an authored preset through the VST dispatcher");
        const auto* bytes = static_cast<const uint8_t*>(data);
        return {bytes, bytes + length};
    }

    void queueMidi(std::initializer_list<Midi> midi) {
        check(midi.size() <= 2,"test event batch fits the VST event structure");
        std::array<VstMidiEvent, 2> bytes{};
        VstEvents events{};
        for (const auto& message : midi) {
            auto& event = bytes[size_t(events.numEvents)];
            event.type = kVstMidiType;
            event.byteSize = sizeof(event);
            event.deltaFrames = message.offset;
            event.midiData[0] = char(message.status);
            event.midiData[1] = char(message.data1);
            event.midiData[2] = char(message.data2);
            events.events[events.numEvents++] = reinterpret_cast<VstEvent*>(&event);
        }
        dispatch(effProcessEvents, 0, 0, &events);
    }

    Block process(int frames, std::initializer_list<Midi> midi = {}) {
        check(frames > 0 && frames <= maxFrames, "test block fits its host buffers");
        Block block;
        if(midi.size())queueMidi(midi);
        float* outputs[]{block.left.data(), block.right.data()};
        allocation_probe::allocations = 0;
        allocation_probe::trackAllocations = true;
        inAudioCallback = true;
        effect->processReplacing(effect, nullptr, outputs, frames);
        inAudioCallback = false;
        allocation_probe::trackAllocations = false;
        check(allocation_probe::allocations == 0, "the VST callback does not allocate");
        clock.samplePos += frames;
        return block;
    }

    void waitForWorker() const {
        check(waitFor([&] { return virion().engineWorkerIdleForTest(); }),
              "worker finishes admitted audio within the test timeout");
    }
};

using Stream = std::array<std::vector<float>, 2>;

void append(Stream& stream, const Block& block, int frames) {
    stream[0].insert(stream[0].end(), block.left.begin(), block.left.begin() + frames);
    stream[1].insert(stream[1].end(), block.right.begin(), block.right.begin() + frames);
}

void testAlignedPlayback(double rate, bool requireNative, bool linkedLfo = false, bool phaser = false) {
    Instance direct, threaded;
    check(threaded.virion().engineThreadRequested(), "the real factory defaults Engine Thread to On");
    direct.loadTone(linkedLfo?virion::UnisonCount::four:virion::UnisonCount::one,linkedLfo,phaser);
    threaded.loadTone(linkedLfo?virion::UnisonCount::four:virion::UnisonCount::one,linkedLfo,phaser);
    direct.start(rate, maxFrames, false);
    threaded.start(rate, maxFrames, true);
    if (requireNative) {
        check(direct.virion().nativeOscillatorsReady() && threaded.virion().nativeOscillatorsReady(),
              "the actual-resource cohort loads its 48 kHz engine tables");
        if (rate == 44100)
            check(direct.effect->initialDelay > 0, "44.1 kHz actual-resource cohort exercises output SRC");
    }
    const auto delay = threaded.effect->initialDelay - direct.effect->initialDelay;
    check(delay == maxFrames, "the host reports the configured render latency plus existing SRC latency");

    auto preset = direct.savePreset();
    Stream reference, candidate;
    const auto render = [&](int frames, std::initializer_list<Midi> midi = {}) {
        append(reference, direct.process(frames, midi), frames);
        append(candidate, threaded.process(frames, midi), frames);
        threaded.waitForWorker();
    };
    render(37, {{11, 0x90, 60, 104}, {5, 0xb0, 1, 127}});
    if(linkedLfo)
        check(direct.virion().audiblePatch().tiModulation.unisonLfoPhase==96 &&
              threaded.virion().audiblePatch().tiModulation.unisonLfoPhase==96,
              "direct and worker paths retain the linked LFO phase control");
    // Dispatched in both halves of a callback, including the exact split.
    render(512, {{256, 0x90, 67, 96}, {470, 0xe0, 0, 72}});
    render(1);
    for (const auto* instance : {&direct, &threaded}) {
        instance->virion().set(kAmpParameters[1], 25.f);
        instance->virion().set(kMasterVolumeIndex, kMasterVolumeUnity + 4.f);
    }
    render(64, {{13, 0x80, 60, 0}});
    render(251);
    for (auto* instance : {&direct, &threaded}) {
        instance->clock.tempo = 96;
        instance->clock.flags = kVstTempoValid;
    }
    render(91);
    for (auto* instance : {&direct, &threaded}) {
        check(instance->dispatch(effSetChunk, 1, VstIntPtr(preset.size()), preset.data()),
              "VST preset reload succeeds after held-note and transport edits");
        instance->clock.flags = kVstTransportPlaying | kVstTempoValid;
    }
    check(threaded.virion().engineThreadRequested(), "a preset does not replace the project Engine Thread option");
    render(19, {{3, 0x90, 64, 115}});
    render(333, {{273, 0xb0, 120, 0}});
    render(128, {{51, 0x90, 57, 116}});
    render(255, {{251, 0x80, 57, 0}});
    render(512);
    render(256);

    if(phaser)for(auto* instance:{&direct,&threaded})
        check(instance->virion().presetEngineForAudit().presetEffectWorkForAudit()[size_t(virion::EffectModule::phaser)]>0,
              "private Phaser resource loads and performs shared bus work through the real wrapper");

    const size_t compared = reference[0].size() - size_t(delay);
    for (size_t channel = 0; channel < candidate.size(); ++channel) {
        const auto silent = [](float sample) { return sample == 0.f; };
        check(std::all_of(candidate[channel].begin(), candidate[channel].begin() + delay, silent),
              "worker emits silence during its advertised startup latency");
        check(std::any_of(reference[channel].begin(), reference[channel].begin() + compared,
                          [](float sample) { return std::abs(sample) > 1e-6f; }),
              "alignment oracle contains audible output");
        if (std::memcmp(reference[channel].data(), candidate[channel].data() + delay, compared * sizeof(float))) {
            for (size_t frame = 0; frame < compared; ++frame) {
                const float* expected = reference[channel].data() + frame;
                const float* actual = candidate[channel].data() + delay + frame;
                if (std::memcmp(expected, actual, sizeof(float))) {
                    std::cerr << "First shifted difference at " << rate << " Hz, channel " << channel
                              << ", frame " << frame << ": " << *expected << " vs " << *actual << '\n';
                    break;
                }
            }
            check(false, "threaded audio matches the direct path at the reported latency");
        }
    }
    threaded.requestThread(false);
    check(threaded.effect->initialDelay == direct.effect->initialDelay + delay,
          "live preference writes defer the thread change to host resume");
    threaded.dispatch(effMainsChanged);
    threaded.dispatch(effMainsChanged, 0, 1);
    check(threaded.effect->initialDelay == direct.effect->initialDelay,
          "suspend and resume with Engine Thread Off restores unthreaded latency");
    check(!threaded.process(128, {{0, 0x90, 62, 104}}).silent(),
          "direct path sounds during the first callback after deactivation");
}

void testMatrixArpAlignedPlayback(double rate) {
    Instance direct, threaded;
    virion::Patch tone;
    tone.oscillator1 = tone.oscillator2 = virion::Waveform::sine;
    tone.oscillator12Level = .125;
    tone.filter1Mode = tone.filter2Mode = virion::FilterMode::bypass;
    // With unity patch gain and a restrained source level, the two-bank
    // mix can match the single-bank sum exactly without output clipping.
    tone.gain = 1.0;
    tone.amplitude = {.001, .002, .25, .025};
    tone.tiModulation.enabled = true;
    tone.tiModulation.slots[0].source = 28;
    tone.tiModulation.slots[0].destinations[0] = 3;
    tone.tiModulation.slots[0].amounts[0] = 48;
    tone.arpeggiator.mode = virion::ArpMode::matrix;
    tone.arpeggiator.pattern = 0;
    tone.arpeggiator.clock = 0;
    tone.arpeggiator.userLength = 4;
    tone.arpeggiator.steps[0].velocity = 20;
    tone.arpeggiator.steps[1].velocity = 112;
    tone.arpeggiator.steps[2].velocity = 45;
    tone.arpeggiator.steps[3].velocity = 90;

    const auto values = valuesForPatch(tone);
    for (auto* instance : {&direct, &threaded}) {
        auto& plugin = instance->virion();
        {
            const Virion::ChoiceRestoreScope scope(plugin);
            for (int index = 0; index < kParamCount; ++index)
                plugin.set(index, values[size_t(index)]);
        }
        plugin.set(kAdaptivePolyphonyIndex, 0);
    }
    threaded.virion().set(kEngineWorkerCountIndex, 2);
    constexpr int blockFrames = 256;
    direct.start(rate, blockFrames, false);
    threaded.start(rate, blockFrames, true);
    const auto delay = threaded.effect->initialDelay - direct.effect->initialDelay;
    check(delay == blockFrames, "Matrix playback reports the fixed worker latency");

    for (int block = 0; block < 32; ++block) {
        direct.process(blockFrames);
        threaded.process(blockFrames);
        threaded.waitForWorker();
    }
    const auto& patch = threaded.virion().audiblePatch();
    check(threaded.virion().activeVoiceBanksForTest() == 2 &&
          patch.arpeggiator.mode == virion::ArpMode::matrix &&
          patch.tiModulation.slots[0].source == 28 &&
          patch.tiModulation.slots[0].destinations[0] == 3,
          "authored Matrix pan fixture reaches two live render banks and the intended TI route");

    Stream reference, candidate;
    const auto render = [&](std::initializer_list<Midi> midi = {}) {
        append(reference, direct.process(blockFrames, midi), blockFrames);
        append(candidate, threaded.process(blockFrames, midi), blockFrames);
        threaded.waitForWorker();
    };
    render({{13, 0x90, 60, 105}, {101, 0x90, 67, 92}});
    const auto lanes = threaded.virion().activeLanesPerBankForTest();
    check(lanes[0] == 1 && lanes[1] == 1,
          "the two direct Matrix-mode notes are apportioned to different banks");
    for (int block = 0; block < 16; ++block) render();
    render({{39, 0xb0, 64, 127}, {127, 0x80, 60, 12}});
    for (int block = 0; block < 4; ++block) render();
    check(threaded.virion().activeVoices() == 2,
          "sustain holds the released Matrix-mode note across clock steps");
    render({{27, 0xb0, 64, 0}, {179, 0x90, 67, 0}});
    check(!threaded.virion().heldRenderNoteForTest(60) && !threaded.virion().heldRenderNoteForTest(67),
          "the physical key releases reach both Matrix-mode render banks");
    for (int block = 0; block < 256 && threaded.virion().activeVoices(); ++block) render();
    render(); // Drain the last release block through the declared worker delay.

    // These windows fall comfortably inside the first and second programmed
    // steps at both host rates. A constant or ignored matrix source fails this
    // observation even if both renderers agree on the resulting audio.
    const auto stereoPowerRatio = [&](size_t begin, size_t end) {
        double left = 0.0, right = 0.0;
        for (size_t frame = begin; frame < end; ++frame) {
            const double l = reference[0][frame], r = reference[1][frame];
            left += l*l;
            right += r*r;
        }
        check(left > 1e-5 && right > 1e-5, "the Matrix pan observation contains audible stereo");
        return right/left;
    };
    check(stereoPowerRatio(1250, 1570) > 1.5 * stereoPowerRatio(350, 700),
          "the raw Arp Matrix source changes stereo pan between user steps");
    const auto compared = reference[0].size() - size_t(delay);
    for (size_t channel = 0; channel < candidate.size(); ++channel) {
        if (std::memcmp(reference[channel].data(), candidate[channel].data() + delay,
                        compared * sizeof(float))) {
            for (size_t frame = 0; frame < compared; ++frame) {
                const float* expected = reference[channel].data() + frame;
                const float* actual = candidate[channel].data() + delay + frame;
                if (!std::memcmp(expected, actual, sizeof(float))) continue;
                std::cerr << "First Matrix difference at " << rate << " Hz, channel " << channel
                          << ", frame " << frame << ": " << *expected << " vs " << *actual << '\n';
                break;
            }
            check(false, "two-bank Matrix playback matches direct PCM at the reported latency");
        }
    }
    const auto stats = threaded.virion().engineThreadDiagnosticsForTest();
    if (stats.missingFrames || stats.requestsWithVoiceSteals || stats.finalActiveNotes)
        std::cerr << "Matrix at " << rate << " Hz ended with " << stats.missingFrames << " missing frames, "
                  << stats.requestsWithVoiceSteals << " steals and " << stats.finalActiveNotes << " active notes\n";
    check(stats.missingFrames == 0 && stats.requestsWithVoiceSteals == 0 && stats.finalActiveNotes == 0,
          "the exact Matrix-mode stream finishes with no missed frames, steals, or sounding notes");

    // A live route back into the clock must preserve both the shared clock
    // and the active bank selection.
    auto& plugin = threaded.virion();
    const auto& route = kTIRawMatrixSlots[0];
    plugin.set(route.destinations[1], 114);
    plugin.set(route.amounts[1], 32);
    check(plugin.getInt(route.destinations[1]) == 114 && plugin.engineWorkerCountRequested() == 2,
          "edit the feedback destination without changing the selected workers");
    threaded.process(blockFrames, {{73, 0x90, 72, 95}});
    threaded.waitForWorker();
    const auto destination = plugin.audiblePatch().tiModulation.slots[0].destinations[1];
    if (destination != 114 || plugin.activeVoiceBanksForTest() != 2 || !plugin.heldRenderNoteForTest(72))
        std::cerr << "Matrix feedback at " << rate << " Hz has destination " << int(destination)
                  << ", active banks " << plugin.activeVoiceBanksForTest()
                  << " and held key " << plugin.heldRenderNoteForTest(72) << '\n';
    check(destination == 114 && plugin.activeVoiceBanksForTest() == 2 && plugin.heldRenderNoteForTest(72),
          "Arp Matrix feedback keeps the shared clock and both render banks");
}

virion::Patch coupledArpTone(bool feedsScheduler) {
    virion::Patch tone;
    tone.oscillator1 = tone.oscillator2 = virion::Waveform::sine;
    tone.oscillator12Level = .125;
    tone.filter1Mode = tone.filter2Mode = virion::FilterMode::bypass;
    tone.gain = 1.0;
    tone.amplitude = {.001, .002, .25, .008};
    tone.arpeggiator.mode = virion::ArpMode::chord;
    tone.arpeggiator.pattern = 0;
    tone.arpeggiator.clock = 3;
    tone.arpeggiator.userLength = 4;
    tone.arpeggiator.steps[0].velocity = 60;
    tone.arpeggiator.steps[1].velocity = 112;
    tone.arpeggiator.steps[2].velocity = 79;
    tone.arpeggiator.steps[3].velocity = 105;
    tone.tiModulation.enabled = true;
    auto& slot = tone.tiModulation.slots[0];
    // Use each generated note's velocity to shorten subsequent gates, or
    // use the note-generating arp's step value as a stereo-pan source.
    slot.source = feedsScheduler ? 24 : 28;
    slot.destinations[0] = feedsScheduler ? 114 : 3;
    slot.amounts[0] = feedsScheduler ? -40 : 48;
    return tone;
}

void loadCoupledArp(Instance& instance, const virion::Patch& tone, double rate) {
    auto& plugin = instance.virion();
    const auto values = valuesForPatch(tone);
    {
        const Virion::ChoiceRestoreScope scope(plugin);
        for (int index = 0; index < kParamCount; ++index)
            if (index != kEngineWorkerCountIndex)
                plugin.set(index, values[size_t(index)]);
    }
    plugin.set(kAdaptivePolyphonyIndex, 0);
    instance.start(rate, 256, true);
    instance.process(256);
    instance.waitForWorker();
}

void testCoupledArpPcm(double rate, bool feedsScheduler) {
    Instance reference(1), candidate(4), control(1);
    const auto tone = coupledArpTone(feedsScheduler);
    loadCoupledArp(reference, tone, rate);
    loadCoupledArp(candidate, tone, rate);
    auto unmodulated = tone;
    unmodulated.tiModulation.slots[0].amounts[0] = 0;
    loadCoupledArp(control, unmodulated, rate);
    check(reference.effect->initialDelay >= 256 &&
          reference.effect->initialDelay == candidate.effect->initialDelay,
          "coupled arp preserves the reported worker and SRC latency");
    const auto& patch = candidate.virion().audiblePatch();
    const auto& slot = patch.tiModulation.slots[0];
    const auto& expected = tone.tiModulation.slots[0];
    check(candidate.virion().activeVoiceBanksForTest() == 4 &&
          patch.arpeggiator.mode == virion::ArpMode::chord && slot.source == expected.source &&
          slot.destinations[0] == expected.destinations[0] && slot.amounts[0] == expected.amounts[0],
          "the authored coupled Chord route reaches four active render banks");

    using ArpEvent = std::array<uint64_t,4>;
    struct ArpTrace {
        std::array<ArpEvent, 1024> events{};
        size_t size=0;
        static void record(void* context,uint64_t frame,bool on,int note,int velocity) {
            auto& trace=*static_cast<ArpTrace*>(context);
            check(trace.size<trace.events.size(),"the coupled Arp trace has bounded storage");
            trace.events[trace.size++]={frame,uint64_t(on),uint64_t(note),uint64_t(velocity)};
        }
    } singleEvents,sharedEvents,routeOffEvents;
    reference.virion().setArpeggiatorObserverForTest(ArpTrace::record,&singleEvents);
    candidate.virion().setArpeggiatorObserverForTest(ArpTrace::record,&sharedEvents);
    control.virion().setArpeggiatorObserverForTest(ArpTrace::record,&routeOffEvents);
    Stream original, parallel, routeOff;
    const auto render = [&](std::initializer_list<Midi> midi = {}) {
        append(original, reference.process(256, midi), 256);
        reference.waitForWorker();
        append(parallel, candidate.process(256, midi), 256);
        candidate.waitForWorker();
        append(routeOff, control.process(256, midi), 256);
        control.waitForWorker();
    };
    render({{17, 0x90, 60, 75}, {17, 0x90, 67, 112}});
    const auto lanes = candidate.virion().activeLanesPerBankForTest();
    check(lanes[0] == 1 && lanes[1] == 1,
          "a single generated chord sounds on two different render banks");
    // Keep both paths below the single bank's capacity with the actual TI2
    // amplitude release, even at the longer 44.1-kHz host block duration.
    for (int block = 0; block < 56; ++block) {
        if (block == 30)
            for (auto* instance : {&reference, &candidate, &control}) instance->clock.tempo = 157;
        render();
    }
    render({{27, 0x80, 60, 0}, {27, 0x90, 67, 0}});
    for (int block = 0; block < 32; ++block) render();
    // At a tempo change, already queued arp events keep their gate times.
    // Continue in lockstep until all three sets of releases have retired.
    for (int block = 32; block < 256 && (reference.virion().activeVoices() ||
             candidate.virion().activeVoices() || control.virion().activeVoices()); ++block)
        render();
    render(); // Deliver the final engine block through the fixed worker delay.
    for(auto* instance:{&reference,&candidate,&control})
        instance->virion().setArpeggiatorObserverForTest(nullptr,nullptr);
    check(singleEvents.size>8 && singleEvents.size==sharedEvents.size &&
          std::equal(singleEvents.events.begin(),singleEvents.events.begin()+singleEvents.size,sharedEvents.events.begin()),
          "four banks reproduce the source clock's exact note times, order, and velocities");
    if(feedsScheduler)
        check(singleEvents.size!=routeOffEvents.size ||
              !std::equal(singleEvents.events.begin(),singleEvents.events.begin()+singleEvents.size,routeOffEvents.events.begin()),
              "the feedback control detects changes in generated note timing");

    // Test the unfitted audio separately from the exact event trace. Bound
    // summation and sample-rate conversion rounding at the original offsets.
    const double absoluteCeiling = rate==48000 ? 1e-9 : 2e-8;
    double peak = 0.0, routeDifference = 0.0, maxDelta = 0.0;
    size_t changedSamples = 0, beyondRoundoff = 0;
    for (size_t channel = 0; channel < original.size(); ++channel) {
        for (size_t frame = 0; frame < original[channel].size(); ++frame) {
            const float expectedSample = original[channel][frame];
            const float actualSample = parallel[channel][frame];
            const float unmodulatedSample = routeOff[channel][frame];
            check(std::isfinite(expectedSample) && std::isfinite(actualSample) &&
                  std::isfinite(unmodulatedSample), "coupled arp PCM is finite in all three paths");
            peak = std::max(peak, std::abs(double(expectedSample)));
            routeDifference = std::max(routeDifference,
                std::abs(double(expectedSample) - double(unmodulatedSample)));
            const double delta = std::abs(double(expectedSample) - double(actualSample));
            maxDelta = std::max(maxDelta, delta);
            if (std::memcmp(&expectedSample, &actualSample, sizeof(float)) == 0) continue;
            ++changedSamples;
            if (delta > absoluteCeiling && beyondRoundoff++ == 0) {
                std::cerr << "First coupled arp difference above the PCM bound at " << rate << " Hz, route "
                          << int(expected.destinations[0]) << ", channel " << channel << ", frame "
                          << frame << ": " << expectedSample << " vs " << actualSample
                          << " (absolute delta " << delta << ")\n";
            }
        }
    }
    check(peak > 1e-3 && peak < .9 && routeDifference > 1e-3,
          "the PCM fixture is audible, unsaturated, and sensitive to its arp modulation route");
    std::cout << "Coupled arp PCM at " << rate << " Hz, route " << int(expected.destinations[0])
              << ": " << singleEvents.size << " identical events, " << changedSamples
              << " changed samples, maximum absolute delta " << maxDelta << '\n';
    check(beyondRoundoff == 0, "coupled arp audio stays within the sample-rate-specific PCM bound");
    for (const auto& role : {std::make_pair("single bank", &reference),
                            std::make_pair("four banks", &candidate),
                            std::make_pair("route off", &control)}) {
        auto* instance = role.second;
        const auto stats = instance->virion().engineThreadDiagnosticsForTest();
        if (stats.missingFrames || stats.missingCallbacks || stats.requestsWithVoiceSteals ||
            stats.finalActiveNotes) {
            std::cerr << "Coupled arp at " << rate << " Hz, route "
                      << int(expected.destinations[0]) << ", " << role.first << ": "
                      << stats.missingFrames << " missing frames, " << stats.missingCallbacks
                      << " missing callbacks, " << stats.requestsWithVoiceSteals
                      << " render requests with steals, " << stats.finalActiveNotes
                      << " remaining notes\n";
        }
        check(stats.missingFrames == 0 && stats.missingCallbacks == 0 &&
              stats.requestsWithVoiceSteals == 0 && stats.finalActiveNotes == 0,
              "coupled arp comparison completes without missing audio, steals, or hung notes");
    }
}

void testCoupledArpCapacity(double rate) {
    Instance reference(1), candidate(4);
    auto tone = coupledArpTone(true);
    tone.unison = virion::UnisonCount::four;
    for (auto* instance : {&reference, &candidate}) {
        loadCoupledArp(*instance, tone, rate);
        for (unsigned char note = 48; note < 60; note += 2)
            instance->queueMidi({{11, 0x90, note, 95},
                                 {11, 0x90, static_cast<unsigned char>(note + 1), 108}});
        instance->process(256);
        instance->waitForWorker();
        instance->process(256); // Deliver the first chord block after worker prefill.
        instance->waitForWorker();
    }
    const auto single = reference.virion().engineThreadDiagnosticsForTest();
    const auto parallel = candidate.virion().engineThreadDiagnosticsForTest();
    check(reference.virion().activeVoiceBanksForTest() == 1 && single.finalActiveNotes == 4 &&
          single.finalSynthesisVoices == 16 && single.requestsWithVoiceSteals > 0,
          "single-bank coupled Arp reaches four Unison-4 notes and steals the rest");
    check(candidate.virion().activeVoiceBanksForTest() == 4 && parallel.finalActiveNotes == 12 &&
          parallel.finalSynthesisVoices == 48 && parallel.requestsWithVoiceSteals == 0 &&
          candidate.virion().activeLanesPerBankForTest() == std::array<size_t, 4>{{12, 12, 12, 12}},
          "four banks retain twelve Unison-4 generated notes without stealing");
    check(single.missingFrames == 0 && parallel.missingFrames == 0 &&
          single.missingCallbacks == 0 && parallel.missingCallbacks == 0,
          "both capacity fixtures deliver their due frames");
    std::cout << "Coupled Chord arp at " << rate << " Hz: " << single.finalActiveNotes << " vs "
              << parallel.finalActiveNotes << " notes, " << single.finalSynthesisVoices << " vs "
              << parallel.finalSynthesisVoices << " synthesis voices, " << single.requestsWithVoiceSteals
              << " vs " << parallel.requestsWithVoiceSteals << " render requests with steals\n";
}

void testFactoryAquarionCoupledArp(double rate) {
    constexpr int program = 76;
    constexpr size_t notesPerBank = 4;
    constexpr size_t lanesPerNote = 2;
    Instance reference(1), candidate(4);
    constexpr int blockFrames = 256;
    const auto render = [&](Instance& instance) {
        instance.process(blockFrames);
        instance.waitForWorker();
    };
    const auto play = [&](Instance& instance, size_t workers) {
        auto& plugin = instance.virion();
        instance.selectFactoryProgram(program);
        std::array<char, 256> name{};
        instance.dispatch(effGetProgramName, 0, 0, name.data());
        check(std::string(name.data()).find("AquarionKS") != std::string::npos,
              "the stock coupled Arp case selects AquarionKS");
        instance.start(rate, blockFrames, true);
        render(instance);
        const auto& patch = plugin.audiblePatch();
        const auto& settings = patch.tiModulation;
        const auto patternSlot = [](const auto& slot) {
            return slot.source && std::find(slot.destinations.begin(), slot.destinations.end(), 116) !=
                slot.destinations.end();
        };
        const bool patternFeedback = std::any_of(settings.slots.begin(), settings.slots.end(), patternSlot) ||
            settings.lfos[0].destination == 116 || settings.lfos[1].destination == 116;
        check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex) == 0 &&
              patch.arpeggiator.mode == virion::ArpMode::chord && settings.enabled &&
              virion::usesTIMatrix(patch) && patternFeedback &&
              plugin.voiceBudgetActiveForTest() && plugin.activeVoiceBanksForTest() == workers &&
              patch.oscillator3Routing == virion::Oscillator3Routing::slave &&
              virion::analogFilterMode(patch.filter1Mode) && patch.unison == virion::UnisonCount::two &&
              plugin.noteLimitPerBankForTest() == notesPerBank,
              "stock AquarionKS has Pattern feedback and four adaptive notes per bank");
        // Slave mixes the existing OSC2 signal. Analog Filter 1 and
        // two-lane Unison each halve the 16-slot bank: 16 / 2 / 2 = 4.
        for (unsigned char note = 48; note < 64; note += 2)
            instance.queueMidi({{0, 0x90, note, 100},
                                 {0, 0x90, static_cast<unsigned char>(note + 1), 100}});
        for (int block = 0; block < 300 && plugin.activeVoices() < notesPerBank * workers; ++block) render(instance);
        return plugin.engineThreadDiagnosticsForTest();
    };
    const auto single = play(reference, 1);
    const auto parallel = play(candidate, 4);
    check(single.finalActiveNotes == notesPerBank &&
          single.finalSynthesisVoices == notesPerBank * lanesPerNote &&
          single.requestsWithVoiceSteals > 0 && parallel.finalActiveNotes == notesPerBank * 4 &&
          parallel.finalSynthesisVoices == notesPerBank * lanesPerNote * 4 &&
          parallel.requestsWithVoiceSteals == 0,
          "stock AquarionKS retains four vs sixteen generated notes before a steal");
    check(single.missingFrames == 0 && parallel.missingFrames == 0 &&
          single.missingCallbacks == 0 && parallel.missingCallbacks == 0 &&
          reference.effect->initialDelay == candidate.effect->initialDelay,
          "stock coupled Arp keeps the same latency and delivers both streams");
    std::cout << "AquarionKS at " << rate << " Hz: " << single.finalActiveNotes << " vs "
              << parallel.finalActiveNotes << " notes, " << single.finalSynthesisVoices << " vs "
              << parallel.finalSynthesisVoices << " synthesis voices, " << single.requestsWithVoiceSteals
              << " vs " << parallel.requestsWithVoiceSteals << " render requests with steals\n";
}

void testStalledWorker() {
    Instance instance;
    instance.virion().setHostCallbackDurationForTest(std::chrono::nanoseconds(0));
    instance.loadTone();
    instance.start(48000, 256, true);
    check(instance.process(256, {{0, 0x90, 60, 100}}).silent(),
          "first worker block is delayed");
    instance.waitForWorker();
    const auto startup=instance.virion().engineThreadDiagnosticsForTest();
    check(startup.submitted==1 && startup.completed==1 && startup.expectedFrames==0 &&
          startup.deliveredFrames==0 && startup.missingFrames==0,
          "declared startup latency is not reported as missing audio");
    instance.waitForDisplay();
    check(instance.health()==0 && instance.healthUpdates==0,"latency lead-in keeps both lights green");
    instance.virion().pauseEngineWorkerForTest(true);
    check(waitFor([&] { return instance.virion().engineWorkerPausedForTest(); }),
          "fault injection pauses the engine worker before consuming requests");

    std::atomic<bool> returned{false};
    bool consumedReadyBlock = false, silentWhenStarved = true;
    std::thread host([&] {
        constexpr int pending = 64;
        for (int block = 0; block < pending + 5; ++block) {
            const auto audio = block == pending ? instance.process(256, {{0, 0x80, 60, 0}})
                                                : instance.process(256);
            if (block == 0)
                consumedReadyBlock = !audio.silent();
            else
                silentWhenStarved &= audio.silent();
        }
        returned.store(true, std::memory_order_release);
    });
    const bool returnedWhilePaused = waitFor([&] { return returned.load(std::memory_order_acquire); });
    instance.virion().pauseEngineWorkerForTest(false);
    host.join();
    check(returnedWhilePaused, "the MPC callback returns with a stalled worker and a full request queue");
    check(consumedReadyBlock && silentWhenStarved, "starvation emits silence after the ready response is consumed");
    instance.waitForWorker();
    check(instance.process(256).silent(), "late queued audio is discarded instead of replayed");
    instance.waitForWorker();
    check(instance.virion().activeVoices() == 0, "overflow recovery clears the voice whose note-off was dropped");
    check(instance.process(256, {{0, 0x90, 55, 107}}).silent(), "new note preserves render latency after recovery");
    instance.waitForWorker();
    check(!instance.process(256).silent(), "the worker renders new notes after recovery");
    instance.waitForWorker();
    const auto delivery=instance.virion().engineThreadDiagnosticsForTest();
    check(delivery.expectedFrames==delivery.deliveredFrames+delivery.missingFrames,
          "delivery counters partition every post-latency frame");
    check(delivery.missingFrames>0 && delivery.missingCallbacks>0 && delivery.rejectedRequests>0 &&
          delivery.rejectedFrames>0 && delivery.staleFrames>0,
          "nonblocking starvation records missing output, rejected work and stale responses");
    check(delivery.peakActiveNotes>=1 && delivery.submitted==delivery.completed,
          "worker telemetry observes actual admitted voices and completed work");
    check(waitFor([&] { return instance.health()==1 && instance.healthUpdates==1 &&
                              instance.parameterDisplay(kSettingsAudioIssueIndex)=="Buffer underrun"; }),
          "missing post-latency output turns only the engine light red and identifies the gap");
    check(waitFor([&] { return instance.health()==0 && instance.healthUpdates==2 &&
                              instance.parameterDisplay(kSettingsAudioIssueIndex)=="Ready"; }),
          "the engine warning and gap reason expire together");
    check(instance.healthUpdatesFromAudio==0,"worker starvation sends no health notification from audio");
}

void testCallbackOverrunHealth(size_t workers=1) {
    using namespace std::chrono_literals;
    Instance instance(workers);
    auto& plugin=instance.virion();
    instance.loadTone();
    plugin.setHostCallbackDurationForTest(0ns);
    instance.start(44100,256,true);
    instance.process(256,{{0,0x90,60,100}});
    instance.waitForWorker();
    for(int block=0;block<3;++block) {
        instance.process(256);
        instance.waitForWorker();
    }

    // The host configured 256 frames, but this callback delivers 32.
    // At 44.1 kHz its available period is between 725 and 726 us.
    plugin.setHostCallbackDurationForTest(725us);
    check(!instance.process(32).silent(),"on-budget callback delivers the held note");
    instance.waitForWorker();
    instance.waitForDisplay();
    check(instance.health()==0 && instance.parameterDisplay(kSettingsAudioIssueIndex)=="Ready",
          "an on-budget callback leaves the Audio Engine light green");

    plugin.setHostCallbackDurationForTest(726us);
    check(!instance.process(32).silent(),"over-budget callback still delivers audio");
    instance.waitForWorker();
    check(plugin.engineThreadDiagnosticsForTest().missingFrames==0,"the worker delivered every expected sample");
    check(waitFor([&] { return instance.health()==1 &&
                              instance.parameterDisplay(kSettingsAudioIssueIndex)=="Late callback"; }),
          "an overrun without a gap turns only the Audio Engine light red");
    const int index=plugin.hostParameter(kSettingsAudioIssueIndex);
    instance.effect->setParameter(instance.effect,index,0.f);
    check(instance.dispatch(effCanBeAutomated,index)==0 && plugin.getInt(kSettingsAudioIssueIndex)==0 &&
          instance.parameterDisplay(kSettingsAudioIssueIndex)=="Late callback",
          "the live reason is read-only and kept out of saved parameter values");

    plugin.pauseEngineWorkerForTest(true);
    check(waitFor([&] {return plugin.engineWorkerPausedForTest();}),"pause the worker for a combined incident");
    for(int block=0;block<10;++block)instance.process(32);
    check(plugin.engineThreadDiagnosticsForTest().missingFrames>0,"the combined incident contains missing audio");
    check(waitFor([&] { return instance.health()==1 &&
                              instance.parameterDisplay(kSettingsAudioIssueIndex)=="Underrun + late"; }),
          "both issues appear together without triggering the Voice Steal light");
    plugin.pauseEngineWorkerForTest(false);
    instance.waitForWorker();
    check(waitFor([&] { return instance.health()==0 &&
                              instance.parameterDisplay(kSettingsAudioIssueIndex)=="Ready"; }),
          "the Audio Engine light and reason return to Ready");
    check(instance.healthUpdatesFromAudio==0,"overrun reporting sends no notification from audio");
}

void testHealthNotificationPriority(bool underrun=false) {
    using namespace std::chrono_literals;
    Instance instance(4);
    auto& plugin=instance.virion();
    plugin.setHostCallbackDurationForTest(0ns);
    instance.loadTone();
    instance.start(48000,256,true);
    instance.process(256,{{0,0x90,60,100}});
    instance.waitForWorker();
    instance.waitForDisplay();
    check(instance.health()==0,"queued-update health test starts Ready");
    check(plugin.activeVoiceBanksForTest()==4,"queued-update health test uses four active banks");
    if(underrun) {
        plugin.pauseEngineWorkerForTest(true);
        check(waitFor([&] {return plugin.engineWorkerPausedForTest();}),
              "priority test pauses the four-bank coordinator before forcing a gap");
    }

    // A preset/control refresh can fill the ordinary notification queue.
    // Its backlog must not consume the complete 16-update display budget
    // until a 750 ms incident has expired without ever reaching the host.
    for(int index=0;index<kParamCount;++index)plugin.queueTestHostUpdate(index);
    plugin.setHostCallbackDurationForTest(underrun?0ns:6ms);
    instance.process(256);
    if(underrun) {
        instance.process(256);
        instance.process(256);
        check(plugin.engineThreadDiagnosticsForTest().missingFrames>0,
              "priority gap test contains actually undelivered samples");
        check(plugin.missedCallbacksForTest()==plugin.engineThreadDiagnosticsForTest().missingCallbacks,
              "underrun-only callbacks are counted without an execution overrun");
        plugin.pauseEngineWorkerForTest(false);
    }
    plugin.setHostCallbackDurationForTest(0ns);
    instance.waitForWorker();
    check(waitFor([&] {return instance.health()==1 &&
        instance.parameterDisplay(kSettingsAudioIssueIndex)==(underrun?"Buffer underrun":"Late callback");}),
        "four-worker engine warning reaches the host despite a full control-update queue");
    check(waitFor([&] {return instance.health()==0 &&
        instance.parameterDisplay(kSettingsAudioIssueIndex)=="Ready";}),
        "priority engine warning still clears after its hold interval");
    check(instance.healthUpdatesFromAudio==0,"priority warning notifications remain off the audio callback");
}

void testCumulativeCallbackCount() {
    using namespace std::chrono_literals;
    Instance instance(4);
    auto& plugin=instance.virion();
    plugin.setHostCallbackDurationForTest(0ns);
    instance.loadTone();
    instance.start(48000,256,true);
    instance.process(256,{{0,0x90,60,100}});
    instance.waitForWorker();
    instance.waitForDisplay();
    const bool compactBuiltIn=instance.effect->numParams<kParamCount && !plugin.usesFactoryPresetFiles();
    const auto initialDisplayRefreshes=instance.displayRefreshes.load(std::memory_order_relaxed);
    check(plugin.activeVoiceBanksForTest()==4 && plugin.missedCallbacksForTest()==0,
          "four-bank counter starts at zero and excludes startup latency");
    auto preset=instance.savePreset();
    instance.pauseVisualNotifications.store(true,std::memory_order_release);
    plugin.queueTestHostUpdate(0);
    check(waitFor([&] {return instance.visualNotificationsPaused.load(std::memory_order_acquire);}),
          "counter test holds the UI publisher independently of audio");
    plugin.setHostCallbackDurationForTest(6ms);
    for(int callback=0;callback<10;++callback) {
        instance.process(256);
        instance.waitForWorker();
        check(plugin.missedCallbacksForTest()==unsigned(callback+1),
              "every late callback is retained while UI publication is blocked");
    }
    plugin.setHostCallbackDurationForTest(0ns);
    instance.pauseVisualNotifications.store(false,std::memory_order_release);
    check(waitFor([&] {return instance.parameterDisplay(kSettingsMissedCallbacksIndex).find(" / 10 missed")!=std::string::npos;}),
          "one later UI refresh displays ten callbacks, not one coalesced event");

    plugin.pauseEngineWorkerForTest(true);
    check(waitFor([&] {return plugin.engineWorkerPausedForTest();}),"counter test pauses the render coordinator");
    plugin.setHostCallbackDurationForTest(6ms);
    instance.process(256);
    instance.process(256);
    check(plugin.engineThreadDiagnosticsForTest().missingFrames>0 && plugin.missedCallbacksForTest()==12,
          "a callback with both an underrun and overrun increments the total once");
    plugin.setHostCallbackDurationForTest(12ms);
    instance.process(512);
    check(plugin.missedCallbacksForTest()==13,"split internal spans still count as one host callback");
    plugin.setHostCallbackDurationForTest(0ns);
    plugin.pauseEngineWorkerForTest(false);
    instance.waitForWorker();
    check(waitFor([&] {return instance.health()==0 &&
        instance.parameterDisplay(kSettingsMissedCallbacksIndex)=="Ready / 13 missed";}),
        "the total remains after the live warning clears");
    if(compactBuiltIn)check(instance.displayRefreshes.load(std::memory_order_relaxed)==initialDisplayRefreshes,
          "compact status updates and reason changes never rebuild the editor");
    const int host=plugin.hostParameter(kSettingsMissedCallbacksIndex);
    instance.effect->setParameter(instance.effect,host,0.f);
    check(instance.dispatch(effCanBeAutomated,host)==0 && plugin.missedCallbacksForTest()==13 &&
          plugin.getInt(kSettingsMissedCallbacksIndex)==0,"counter is readonly and excluded from saved parameter values");
    check(instance.dispatch(effSetChunk,1,VstIntPtr(preset.size()),preset.data())!=0 &&
          plugin.missedCallbacksForTest()==13,"preset restore does not reset the per-instance counter");
    instance.selectFactoryProgram(11);
    check(plugin.missedCallbacksForTest()==13,"factory program changes do not reset the counter");
    instance.dispatch(effMainsChanged);
    instance.dispatch(effMainsChanged,0,1);
    check(plugin.missedCallbacksForTest()==13,"restarting plugin audio does not reset the counter");
    instance.clock.flags&=~kVstTransportPlaying;
    instance.process(256);instance.waitForWorker();
    instance.clock.flags|=kVstTransportPlaying;
    instance.process(256);instance.waitForWorker();
    check(plugin.missedCallbacksForTest()==13,"Stop and Play do not clear the cumulative total");
    void* state=nullptr;const auto length=instance.dispatch(effGetChunk,0,0,&state);
    check(length>0 && state,"save the project after incidents");
    std::vector<uint8_t> project(static_cast<uint8_t*>(state),static_cast<uint8_t*>(state)+length);
    {Instance fresh;
        check(fresh.virion().missedCallbacksForTest()==0,"a newly opened instance starts at zero");
        check(fresh.dispatch(effSetChunk,0,length,project.data())!=0 && fresh.virion().missedCallbacksForTest()==0,
              "opening a saved project does not reload historical callback incidents");
    }

    plugin.seedMissedCallbacksForTest(16777216);
    plugin.setHostCallbackDurationForTest(6ms);
    instance.process(256);instance.waitForWorker();
    check(waitFor([&] {return instance.parameterDisplay(kSettingsMissedCallbacksIndex).find(" / 16777217 missed")!=std::string::npos;}),
          "counter text retains exact integer precision beyond float's numeric range");
    const auto displays=instance.displayRefreshes.load(std::memory_order_relaxed);
    const auto previousNormal=instance.effect->getParameter(instance.effect,host);
    instance.process(256);instance.waitForWorker();
    check(waitFor([&] {return instance.parameterDisplay(kSettingsMissedCallbacksIndex).find(" / 16777218 missed")!=std::string::npos &&
        (compactBuiltIn ? instance.effect->getParameter(instance.effect,host)!=previousNormal :
                         instance.displayRefreshes.load(std::memory_order_relaxed)>displays);}),
        "the exact counter label refreshes beyond the range of the numeric count");
    if(compactBuiltIn)check(instance.displayRefreshes.load(std::memory_order_relaxed)==displays,
          "the compact counter refreshes locally beyond float's numeric count range");
    plugin.seedMissedCallbacksForTest(std::numeric_limits<uint32_t>::max()-1);
    instance.process(256);instance.waitForWorker();
    check(waitFor([&] {return instance.parameterDisplay(kSettingsMissedCallbacksIndex).find(" / 4294967295+ missed")!=std::string::npos;}),
          "counter saturation is explicit rather than wrapping to zero");
    instance.process(256);instance.waitForWorker();
    check(plugin.missedCallbacksForTest()==std::numeric_limits<uint32_t>::max(),"counter never wraps");
    check(instance.callbackCountUpdatesFromAudio==0,"count publication never notifies the host from audio");
}

void testExpiredBacklog() {
    constexpr int frames=32, delay=256, pauseAt=10, resumeAt=30;
    Instance direct,threaded;
    direct.loadTone();
    threaded.loadTone();
    direct.start(44100,frames,false);
    Virion::fixedEngineDelayForTest=delay;
    threaded.start(44100,frames,true);
    Virion::fixedEngineDelayForTest=0;
    check(threaded.effect->initialDelay-direct.effect->initialDelay==delay,
          "expired recovery retains the reported engine delay in addition to SRC latency");
    Stream reference;
    for(int block=0;block<48;++block) {
        if(block==pauseAt) {
            threaded.virion().pauseEngineWorkerForTest(true);
            check(waitFor([&] {return threaded.virion().engineWorkerPausedForTest();}),
                  "hold queued requests long enough for their output to expire");
        }
        if(block==resumeAt) {
            threaded.virion().pauseEngineWorkerForTest(false);
            threaded.waitForWorker();
        }
        const auto render=[&](Instance& instance) {
            if(block==0)return instance.process(frames,{{0,0x90,60,100}});
            if(block==12)return instance.process(frames,{{7,0x80,60,0},{16,0x90,67,100}});
            if(block==24)return instance.process(frames,{{11,0x90,73,95}});
            return instance.process(frames);
        };
        append(reference,render(direct),frames);
        const auto actual=render(threaded);
        if(block<pauseAt || block>=resumeAt)threaded.waitForWorker();
        if(block>=resumeAt) {
            const auto origin=size_t(block*frames-delay);
            check(std::memcmp(actual.left.data(),reference[0].data()+origin,frames*sizeof(float))==0 &&
                  std::memcmp(actual.right.data(),reference[1].data()+origin,frames*sizeof(float))==0,
                  "playable audio remains byte-identical after expired work and sample-offset MIDI");
        }
    }
    const auto result=threaded.virion().engineThreadDiagnosticsForTest();
    check(result.expiredRequestsCoalesced>0 && result.expiredFramesSkipped>0,
          "recovery batches stale requests and skips their output");
    check(result.missingCallbacks==resumeAt-pauseAt-delay/frames && result.rejectedRequests==0 &&
          result.submitted==result.completed,
          "only the explicitly stalled output is missing and every request advances engine state");
}

void testAdaptiveDelayRecovery(bool useRescue) {
    constexpr int frames=32, startupBlocks=3, pauseAt=10, resumeAt=pauseAt+startupBlocks+1;
    Virion::disableCallbackRescueForTest=!useRescue;
    Instance direct,threaded;
    direct.loadTone();
    threaded.loadTone();
    direct.start(44100,frames,false);
    threaded.start(44100,frames,true);
    check(threaded.effect->initialDelay-direct.effect->initialDelay==startupBlocks*frames,
          "a 32-frame host declares a three-block adaptive prefill");
    Stream reference,candidate;
    for(int block=0;block<40;++block) {
        if(block==pauseAt) {
            threaded.virion().pauseEngineWorkerForTest(true);
            check(waitFor([&] {return threaded.virion().engineWorkerPausedForTest();}),"pause the initialized engine");
        }
        if(block==resumeAt) {
            threaded.virion().pauseEngineWorkerForTest(false);
            threaded.waitForWorker();
        }
        const auto process=[&](Instance& instance) {
            if(block==0)return instance.process(frames,{{7,0x90,60,100}});
            if(block==pauseAt)return instance.process(frames,{{11,0x90,65,100}});
            if(block==resumeAt)return instance.process(frames,{{19,0x80,60,0}});
            return instance.process(frames);
        };
        append(reference,process(direct),frames);
        const auto output=process(threaded);
        if(block<pauseAt || block>=resumeAt)threaded.waitForWorker();
        if(!useRescue && block==resumeAt-1)check(output.silent(),"late worker block returns silence");
        else if(block>=startupBlocks)append(candidate,output,frames);
    }
    for(size_t channel=0;channel<candidate.size();++channel)
        check(std::memcmp(reference[channel].data(),candidate[channel].data(),
                          candidate[channel].size()*sizeof(float))==0,
              "recovered samples and sample-offset MIDI play in order and byte-exact");
    const auto result=threaded.virion().engineThreadDiagnosticsForTest();
    const auto gaps=unsigned(!useRescue);
    check(result.missingCallbacks==gaps && result.missingFrames==gaps*frames &&
          result.playbackDelay==(startupBlocks+gaps)*frames &&
          result.rejectedRequests==0 && result.expiredFramesSkipped==0,
          "adaptive playback uses the expected delay without dropping source samples");
    check((threaded.virion().rescuedBlocksForTest()>0)==useRescue,
          "callback rescue supplies audio while the worker is paused");
    Virion::disableCallbackRescueForTest=false;
}

void testAdaptiveBacklogKeepsNotes() {
    constexpr int frames=32;
    Virion::disableCallbackRescueForTest=true;
    Instance instance;
    instance.loadTone();
    auto& plugin=instance.virion();
    // Use the shortest release in both the portable and recovered envelopes.
    plugin.set(kAmpParameters[3],0.f);
    instance.start(44100,frames,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(frames,midi);
        instance.waitForWorker();
    };
    render({{0,0x90,60,100}});
    render({{0,0x90,65,100}});
    check(plugin.activeVoices()==2,"both held notes are active before stalling the worker");
    const auto pause=[&] {
        plugin.pauseEngineWorkerForTest(true);
        check(waitFor([&] {return plugin.engineWorkerPausedForTest();}),"pause the warmed worker");
    };
    const auto resume=[&] {
        plugin.pauseEngineWorkerForTest(false);
        instance.waitForWorker();
        render();
    };

    pause();
    for(int block=0;block<24;++block) {
        if(block==12)instance.process(frames,{{0,0x80,65,0},{19,0x90,67,100}});
        else instance.process(frames);
    }
    resume();
    const auto finishRelease=[&] {
        for(int i=0;i<192;++i)render();
    };
    finishRelease();
    auto stats=plugin.engineThreadDiagnosticsForTest();
    check(stats.rejectedRequests==0 && stats.missingCallbacks>0 && stats.expiredFramesSkipped>0 &&
          stats.playbackDelay<=256 && stats.finalActiveNotes==2,
          "backlog beyond eight blocks keeps held notes and accepts sample-offset MIDI while expiring audio");
    render({{0,0x80,67,0}});
    finishRelease();
    check(plugin.engineThreadDiagnosticsForTest().finalActiveNotes==1,"queued note on is still releasable");

    pause();
    for(int block=0;block<70;++block)instance.process(frames);
    resume();
    stats=plugin.engineThreadDiagnosticsForTest();
    check(stats.rejectedRequests>0 && stats.finalActiveNotes==1,
          "audio-only overflow of the full queue does not clear voices");
    render({{0,0x80,60,0}});
    finishRelease();
    check(plugin.engineThreadDiagnosticsForTest().finalActiveNotes==0,"original held note survives both stalls and releases");
    Virion::disableCallbackRescueForTest=false;
}

void testCallbackRescueDefersAllSoundOff() {
    Instance instance;
    instance.loadTone();
    constexpr int frames=32;
    instance.start(44100,frames,true);
    auto& plugin=instance.virion();
    instance.process(frames,{{0,0x90,60,100}});
    instance.waitForWorker();
    for(int block=0;block<5;++block) {
        instance.process(frames);
        instance.waitForWorker();
    }

    plugin.pauseEngineWorkerForTest(true);
    check(waitFor([&] {return plugin.engineWorkerPausedForTest();}),"pause the worker before All Sound Off");
    instance.process(frames,{{11,0xb0,120,0}});
    for(int block=0;block<3;++block)instance.process(frames);
    check(plugin.rescuedBlocksForTest()==0 && plugin.activeVoices()==1,
          "callback rescue leaves All Sound Off and its reset queued for the worker");

    plugin.pauseEngineWorkerForTest(false);
    instance.waitForWorker();
    check(plugin.activeVoices()==0,"the resumed worker applies the queued All Sound Off event");
}

void testSettingsVoiceHealth(bool threaded) {
    Instance instance;
    instance.virion().setHostCallbackDurationForTest(std::chrono::nanoseconds(0));
    instance.loadTone();
    instance.virion().set(kAdaptivePolyphonyIndex,0);
    instance.start(48000,256,threaded);
    for(int block=0;block<3;++block) {
        check(instance.process(256).silent(),"idle output is intentionally silent");
        if(threaded)instance.waitForWorker();
    }
    instance.waitForDisplay();
    check(instance.health()==0 && instance.healthUpdates==0,"delivered silence raises no engine warning");

    for(unsigned char note=48; note<64; ++note) {
        instance.process(256,{{0,0x90,note,100}});
        if(threaded)instance.waitForWorker();
    }
    instance.waitForDisplay();
    check(instance.virion().activeVoices()==16 && instance.health()==0 && instance.healthUpdates==0,
          "reaching the note limit without stealing keeps both lights green");
    instance.process(256,{{0,0x90,64,100}});
    if(threaded)instance.waitForWorker();
    check(waitFor([&] { return instance.health()==3 && instance.healthUpdates==1; }),
          "replacing a note turns only the voice steal light red");
    check(instance.parameterDisplay(kSettingsNoteAllocationIndex)=="Note stolen" &&
          instance.parameterDisplay(kSettingsAudioIssueIndex)=="Ready",
          "the separate allocation readout identifies the held note replacement");
    const int index=instance.virion().hostParameter(kSettingsHealthIndex);
    instance.effect->setParameter(instance.effect,index,1.f);
    check(instance.health()==3 && instance.virion().getInt(kSettingsHealthIndex)==0 &&
          instance.dispatch(effCanBeAutomated,index)==0,
          "live status is read-only and separate from the SDK's saved value");
    check(waitFor([&] { return instance.health()==0 && instance.healthUpdates==2; }),
          "exactly one recovery notification clears the voice light");
    check(instance.healthUpdatesFromAudio==0,"voice stealing sends no health notification from audio");
}

void testOneFrameCallbacks() {
    Instance direct, threaded;
    direct.loadTone();
    threaded.loadTone();
    direct.start(48000, maxFrames, false);
    threaded.start(48000, maxFrames, true);
    constexpr int callbacks = 1200;
    const int delay = threaded.effect->initialDelay - direct.effect->initialDelay;
    check(delay == maxFrames, "short callbacks retain the configured maximum-block latency");
    Stream reference, candidate;
    for (int frame = 0; frame < callbacks; ++frame) {
        const auto run = [&](Instance& instance) {
            if (frame == 0)
                return instance.process(1, {{0, 0x90, 65, 108}});
            if (frame == 564)
                return instance.process(1, {{0, 0x80, 65, 0}});
            return instance.process(1);
        };
        append(reference, run(direct), 1);
        append(candidate, run(threaded), 1);
        threaded.waitForWorker();
    }
    for (size_t channel = 0; channel < candidate.size(); ++channel) {
        check(std::any_of(reference[channel].begin(), reference[channel].begin() + 400,
                          [](float sample) { return std::abs(sample) > 1e-6f; }),
              "one-frame control renders a sustained note");
        check(std::memcmp(reference[channel].data(), candidate[channel].data() + delay,
                          (callbacks - delay) * sizeof(float)) == 0,
              "the worker retains exact PCM through more than 256 pending one-frame responses");
    }
    const auto delivery=threaded.virion().engineThreadDiagnosticsForTest();
    check(delivery.expectedFrames==callbacks-unsigned(delay) &&
          delivery.deliveredFrames==delivery.expectedFrames && delivery.missingFrames==0 &&
          delivery.missingCallbacks==0 && delivery.staleFrames==0 && delivery.rejectedRequests==0 &&
          delivery.droppedResponseFrames==0,
          "sample-count telemetry treats delivered zero-valued samples as valid output");
    check(direct.virion().engineThreadDiagnosticsForTest().submitted==0,
          "the direct audio path has no fictitious worker delivery statistics");
}

void testParallelVoiceBanks(int workers) {
    Instance instance;
    instance.loadTone();
    auto& plugin=instance.virion();
    plugin.set(kAmpParameters[3],0.f);
    const int workerSetting=plugin.hostParameter(kEngineWorkerCountIndex);
    check(workerSetting>=0 && workerSetting<kNativeMpcParameterLimit,
          "the worker count is addressable by a native MPC handle");
    const float setting=float(workers-1)/3.f;
    instance.effect->setParameter(instance.effect,workerSetting,setting);
    plugin.set(kAdaptivePolyphonyIndex,0);
    instance.start(48000,256,true);
    check(instance.effect->initialDelay==256,"parallel workers retain the existing host latency");

    const auto render=[&](std::initializer_list<Midi> midi={}) {
        const auto audio=instance.process(256,midi);
        instance.waitForWorker();
        return audio;
    };
    for(int note=0;note<16*workers;++note)
        render({{32,0x90,static_cast<unsigned char>(32+note),100}});
    const auto full=plugin.engineThreadDiagnosticsForTest();
    check(plugin.activeVoiceBanksForTest()==size_t(workers),"all configured note banks render");
    check(full.finalActiveNotes==uint64_t(16*workers),"all requested notes remain active in one plugin");
    check(full.missingCallbacks==0 && !render().silent(),"all banks reach the shared stereo output");
    render({{40,0xb0,120,0}});
    check(plugin.activeVoices()==0,"all-sound-off clears every bank");

    // Repeated note-offs pair with the same bank, one note at a time.
    render({{0,0x90,60,100},{3,0x90,60,100}});
    render({{0,0x80,60,0}});
    for(int block=0;block<50;++block)render();
    check(plugin.activeVoices()==1,"a repeated key retains its second voice after one release");
    render({{0,0x80,60,0}});
    for(int block=0;block<50;++block)render();
    check(plugin.activeVoices()==0,"the second matching release ends the repeated key");

    plugin.set(kKeyModeIndex,float(virion::KeyMode::mono3));
    render({{0,0x90,60,100},{3,0x90,67,100}});
    check(plugin.activeVoiceBanksForTest()==1 && plugin.activeVoices()==1,
          "legato patches keep one mono voice and a single note history");
    render({{0,0xb0,120,0}});
    plugin.set(kKeyModeIndex,float(virion::KeyMode::poly));
    check(waitFor([&] {
        render();
        return plugin.activeVoiceBanksForTest()==size_t(workers);
    }),"returning to poly provisions the selected helpers on the live engine");
    render({{0,0x90,60,100},{3,0x90,67,100}});
    check(plugin.activeVoiceBanksForTest()==size_t(workers) && plugin.activeVoices()==2,
          "switching back to poly restores the requested worker count");

    void* bytes=nullptr;
    const auto size=instance.dispatch(effGetChunk,0,0,&bytes);
    check(size>0 && bytes,"save a bank with the worker count");
    Instance restored;
    check(restored.dispatch(effSetChunk,0,size,bytes)!=0,"restore the worker count from a project chunk");
    check(restored.virion().engineWorkerCountRequested()==size_t(workers),"worker count persists in projects");
    instance.effect->setParameter(instance.effect,workerSetting,0.f);
    render();
    check(plugin.activeVoiceBanksForTest()==size_t(workers),"live edits keep the existing bank count while notes are held");
    instance.dispatch(effMainsChanged);
    instance.dispatch(effMainsChanged,0,1);
    render();
    check(plugin.activeVoiceBanksForTest()==1,"audio restart applies the new worker count");
}

void testWorkerVoiceBudget(int workers,bool adaptive=true) {
    Instance instance;
    instance.loadTone(virion::UnisonCount::eight);
    auto& plugin=instance.virion();
    plugin.set(kAmpParameters[3],0.f);
    const int workerParameter=plugin.hostParameter(kEngineWorkerCountIndex);
    check(workerParameter>=0 && workerParameter<instance.effect->numParams,
          "the worker selector is on the host parameter surface");
    instance.effect->setParameter(instance.effect,workerParameter,float(workers-1)/3.f);
    check(plugin.getBool(kAdaptivePolyphonyIndex),"the voice budget is on by default");
    if(!adaptive)plugin.set(kAdaptivePolyphonyIndex,0);
    instance.start(48000,256,true);

    const auto render=[&](std::initializer_list<Midi> midi={}) {
        const auto audio=instance.process(256,midi);
        instance.waitForWorker();
        return audio;
    };
    const int expectedNotes=2*workers;
    const auto expectedVoices=uint64_t(16*workers);
    for(int note=0;note<expectedNotes;++note)
        render({{32,0x90,static_cast<unsigned char>(48+note),100}});
    check(plugin.activeVoiceBanksForTest()==size_t(workers) && plugin.noteLimitPerBankForTest()==2,
          "each active worker contributes two note slots at Unison 8");
    const auto full=plugin.engineThreadDiagnosticsForTest();
    check(full.finalActiveNotes==uint64_t(expectedNotes) && full.finalSynthesisVoices==expectedVoices &&
          full.requestsWithVoiceSteals==0 && full.missingFrames==0 && !render().silent(),
          "all worker voice budgets can fill without stealing or losing audio");
    const auto lanes=plugin.activeLanesPerBankForTest();
    for(size_t bank=0;bank<lanes.size();++bank)
        check(lanes[bank]==(bank<size_t(workers)?16u:0u),"each active bank renders exactly sixteen lanes");
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit "+std::to_string(expectedVoices) &&
            instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes "+std::to_string(expectedNotes)+
                " / "+std::to_string(expectedVoices);
    }),"Settings reports the aggregate synthesis voice and note limits");

    render({{32,0x90,static_cast<unsigned char>(48+expectedNotes),100}});
    const auto overflow=plugin.engineThreadDiagnosticsForTest();
    check(overflow.finalActiveNotes==uint64_t(expectedNotes) && overflow.finalSynthesisVoices==expectedVoices &&
          overflow.requestsWithVoiceSteals==1 && overflow.missingFrames==0,
          "the next note steals once at the combined worker budget");
    render({{32,0xb0,120,0}});
    check(plugin.activeVoices()==0,"all sound off clears the expanded worker budget");

    instance.setUnison(1);
    for(int note=0;note<16*workers;++note)
        render({{32,0x90,static_cast<unsigned char>(32+note),100}});
    const auto beforeEdit=plugin.engineThreadDiagnosticsForTest();
    check(beforeEdit.finalActiveNotes==expectedVoices && beforeEdit.finalSynthesisVoices==expectedVoices,
          "Unison 1 fills the entire worker budget with distinct held notes");
    instance.setUnison(8);
    render();
    const auto afterEdit=plugin.engineThreadDiagnosticsForTest();
    check(afterEdit.finalActiveNotes==uint64_t(expectedNotes) && afterEdit.finalSynthesisVoices==expectedVoices &&
          afterEdit.requestsWithVoiceSteals==beforeEdit.requestsWithVoiceSteals+1 && afterEdit.missingFrames==0,
          "a held Unison increase retires excess notes before rendering on every worker");
    for(int note=0;note<16*workers;++note)
        render({{0,0x80,static_cast<unsigned char>(32+note),0}});
    for(int block=0;block<50;++block)render();
    check(plugin.activeVoices()==0,"note-offs clear the surviving keys after a budget trim");

    for(int note=0;note<expectedNotes;++note)render({{0,0x90,60,100}});
    const auto repeated=plugin.engineThreadDiagnosticsForTest();
    check(repeated.finalActiveNotes==uint64_t(expectedNotes) &&
          repeated.requestsWithVoiceSteals==afterEdit.requestsWithVoiceSteals,
          "repeated pitches can fill every worker without an early steal");
    for(int note=0;note<expectedNotes-1;++note)render({{0,0x80,60,0}});
    for(int block=0;block<50;++block)render();
    check(plugin.activeVoices()==1,"cross-bank note-offs leave one live copy of a repeated key");
    render({{0,0x90,60,0}});
    for(int block=0;block<50;++block)render();
    check(plugin.activeVoices()==0,"velocity zero releases the last cross-bank copy");

    const auto selectedLimit=workers==4?16:64;
    const auto selectedNotes=selectedLimit/8;
    instance.effect->setParameter(instance.effect,workerParameter,workers==4?0.f:1.f);
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit "+std::to_string(expectedVoices)+
            " ("+std::to_string(selectedLimit)+" selected)" &&
            instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes "+std::to_string(expectedNotes)+
                " / "+std::to_string(expectedVoices)+" -> "+std::to_string(selectedNotes)+"/"+std::to_string(selectedLimit);
    }),"changing the selector recalculates usable notes before audio resumes");
    check(plugin.getInt(kVoiceLimitIndex)==1,"live voice limits do not enter the stored project field");
    instance.dispatch(effMainsChanged);
    instance.dispatch(effMainsChanged,0,1);
    render();
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit "+std::to_string(selectedLimit) &&
            instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes "+std::to_string(selectedNotes)+
                " / "+std::to_string(selectedLimit);
    }),"audio resume applies the recalculated limit and clears the preview");
}

void testWorkerProjectMigration() {
    // The old project field was a three-choice index for 1, 2, and 4.
    const auto legacyProject = [](int choice) {
        std::vector<uint8_t> chunk{'M','P','C','P',2,0,0,0,uint8_t(choice>=0),0,0,0};
        if (choice >= 0) {
            constexpr std::string_view id="project.engineWorkerCount";
            chunk.push_back(uint8_t(id.size()));
            chunk.insert(chunk.end(),id.begin(),id.end());
            for (float value : {float(choice),float(choice)/2.f}) {
                uint32_t word=0;
                std::memcpy(&word,&value,sizeof(word));
                for (unsigned shift=0;shift<32;shift+=8)
                    chunk.push_back(uint8_t(word>>shift));
            }
        }
        chunk.insert(chunk.end(),{0,0,0,0});
        return chunk;
    };
    Instance target;
    for (int choice=0;choice<3;++choice) {
        auto old=legacyProject(choice);
        target.virion().set(kEngineWorkerCountIndex,3.f);
        check(target.dispatch(effSetChunk,0,VstIntPtr(old.size()),old.data())!=0 &&
              target.virion().engineWorkerCountRequested()==(1u<<choice),
              "old one-, two-, and four-worker projects keep their saved counts");
    }
    auto old=legacyProject(-1);
    check(target.dispatch(effSetChunk,0,VstIntPtr(old.size()),old.data())!=0 &&
          target.virion().engineWorkerCountRequested()==2,
          "a project without a worker record uses the new two-worker default");

    Instance source(3);
    source.virion().set(kLegacyEngineWorkerCountIndex,2.f);
    void* bytes=nullptr;
    const auto size=source.dispatch(effGetChunk,0,0,&bytes);
    check(size>0 && bytes && target.dispatch(effSetChunk,0,size,bytes)!=0 &&
          target.virion().engineWorkerCountRequested()==3,
          "three workers round-trip through a project and take precedence over the legacy record");
    auto preset=source.savePreset();
    for (const std::string_view id : {"project.engineWorkers","project.engineWorkerCount"})
        check(std::search(preset.begin(),preset.end(),id.begin(),id.end())==preset.end(),
              "preset chunks omit both current and legacy worker settings");
    auto legacyPreset=legacyProject(0);
    check(target.dispatch(effSetChunk,1,VstIntPtr(legacyPreset.size()),legacyPreset.data())!=0 &&
          target.virion().engineWorkerCountRequested()==3,
          "loading an old preset leaves the selected project worker count intact");
}

#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
using WorkerCpus = std::array<int, VirionVoiceWorkers::maxBanks>;
constexpr WorkerCpus inheritedWorkerCpus{-1, -1, -1, -1};

cpu_set_t callbackAffinity() {
    cpu_set_t mask;
    CPU_ZERO(&mask);
    check(::sched_getaffinity(0, sizeof(mask), &mask) == 0,
          "read actual callback affinity from Linux");
    return mask;
}

std::vector<int> mpcCpuPreference(const cpu_set_t& inherited) {
    std::vector<int> preferred;
    for (int cpu : {4, 5, 6, 7, 0, 1, 2, 3})
        if (CPU_ISSET(cpu, &inherited))
            preferred.push_back(cpu);
    check(int(preferred.size()) == CPU_COUNT(&inherited), "MPC XL fixture uses the known eight cores");
    return preferred;
}

WorkerCpus expectedPlacement(const std::vector<int>& preferred, size_t banks, size_t occupied=0) {
    auto result = inheritedWorkerCpus;
    if (preferred.size() >= occupied + banks)
        std::copy_n(preferred.begin() + occupied, banks, result.begin());
    return result;
}

WorkerCpus workerAffinity(const Instance& instance, const cpu_set_t& inherited, size_t banks) {
    auto cpus = inheritedWorkerCpus;
    size_t pinned = 0;
    for (size_t bank = 0; bank < cpus.size(); ++bank) {
        cpu_set_t actual;
        CPU_ZERO(&actual);
        const bool live = instance.virion().renderWorkerAffinityForTest(bank, actual);
        check(bank >= banks || live, "every active worker has a live thread");
        if (!live)
            continue;
        const bool singleton = CPU_COUNT(&actual) == 1;
        if (bank >= banks || !singleton || (banks > 1 && CPU_COUNT(&inherited) == 1)) {
            check(CPU_EQUAL(&actual, &inherited), "an idle worker or worker in fallback keeps its inherited mask");
            continue;
        }
        for (int cpu = 0; cpu < CPU_SETSIZE; ++cpu) {
            if (!CPU_ISSET(cpu, &actual))
                continue;
            check(CPU_ISSET(cpu, &inherited), "a dedicated core is within the worker's inherited mask");
            check(std::find(cpus.begin(), cpus.end(), cpu) == cpus.end(),
                  "active render threads of a placed instance use distinct cores");
            cpus[bank] = cpu;
            ++pinned;
            break;
        }
    }
    check(pinned == 0 || pinned == banks, "a pool uses complete dedicated placement or complete inherited fallback");
    const auto callback = callbackAffinity();
    check(CPU_EQUAL(&inherited, &callback), "host callback keeps its inherited affinity");
    return cpus;
}

constexpr int placementBlockFrames = 128;

Block renderPlacementBlock(Instance& instance, std::initializer_list<Midi> midi={}) {
    const auto block = instance.process(placementBlockFrames, midi);
    instance.waitForWorker();
    return block;
}

void waitPlacementWorkers(Instance& instance, size_t banks, const char* message) {
    check(waitFor([&] {
        renderPlacementBlock(instance);
        if (instance.virion().activeVoiceBanksForTest() != banks)
            return false;
        for (size_t bank = 0; bank < VirionVoiceWorkers::maxBanks; ++bank) {
            cpu_set_t mask{};
            if (instance.virion().renderWorkerAffinityForTest(bank, mask) != (bank < banks))
                return false;
        }
        return true;
    }), message);
}

void testLiveWorkerPlacement(const cpu_set_t& inherited, const std::vector<int>& preferred) {
    Instance instance(2);
    instance.loadTone(virion::UnisonCount::eight);
    auto& plugin = instance.virion();
    const auto checkFresh = [&](size_t banks) {
        const auto actual = workerAffinity(instance, inherited, banks);
        if (!preferred.empty()) {
            check(actual == expectedPlacement(preferred, banks),
                  "MPC XL chooses the most capable permitted distinct cores for the active worker count");
        } else {
            const auto known = dsp_lab::rt::discoverDedicatedCpus<VirionVoiceWorkers::maxBanks>(banks);
            if (known.count() == banks)
                check(actual[0] >= 0, "a complete known CPU group activates placement");
        }
        return actual;
    };
    const auto chooseWhileIdle = [&](size_t banks) {
        plugin.set(kEngineWorkerCountIndex, float(banks));
        waitPlacementWorkers(instance, banks, "the live worker configuration provisions or joins helpers");
        return checkFresh(banks);
    };

    instance.start(44100, placementBlockFrames, true);
    waitPlacementWorkers(instance, 2, "the project's two-worker default applies at startup");
    checkFresh(2);
    check(plugin.voiceBudgetActiveForTest(), "live worker changes start with Voice Budget on");
    const auto one = chooseWhileIdle(1);
    renderPlacementBlock(instance, {{0, 0x90, 60, 100}});
    plugin.set(kEngineWorkerCountIndex, 2.f);
    renderPlacementBlock(instance);
    check(plugin.activeVoiceBanksForTest() == 1 && plugin.heldRenderNoteForTest(60),
          "a pending expansion preserves the sounding note and its current worker");
    check(workerAffinity(instance, inherited, 1) == one, "pending expansion keeps the existing affinity");
    renderPlacementBlock(instance, {{0, 0xb0, 120, 0}});
    waitPlacementWorkers(instance, 2, "the second helper activates without a project reload");
    const auto two = checkFresh(2);
    if (two[0] >= 0)
        check(two[0] == one[0], "adding a helper preserves the coordinator's core");

    chooseWhileIdle(3);
    chooseWhileIdle(4);
    renderPlacementBlock(instance, {{0, 0x90, 60, 100}});
    const auto four = checkFresh(4);
    plugin.set(kEngineWorkerCountIndex, 3.f);
    renderPlacementBlock(instance);
    check(plugin.activeVoiceBanksForTest() == 4 && plugin.heldRenderNoteForTest(60),
          "a pending reduction preserves the sounding note and four-bank routing");
    check(workerAffinity(instance, inherited, 4) == four, "pending retirement keeps all active affinities");
    renderPlacementBlock(instance, {{0, 0xb0, 120, 0}});
    waitPlacementWorkers(instance, 3, "the idle fourth worker is joined without suspending audio");
    const auto three = checkFresh(3);
    if (four[0] >= 0)
        check(std::equal(three.begin(), three.begin() + 3, four.begin()),
              "retiring one helper preserves all three surviving cores");

    chooseWhileIdle(2);
    chooseWhileIdle(1);
    chooseWhileIdle(4);
    plugin.set(kKeyModeIndex, float(virion::KeyMode::mono3));
    waitPlacementWorkers(instance, 1, "mono keeps the render coordinator and joins dormant helpers");
    checkFresh(1);
    plugin.set(kKeyModeIndex, float(virion::KeyMode::poly));
    waitPlacementWorkers(instance, 4, "poly reprovisions the four selected workers");
    checkFresh(4);

    instance.dispatch(effMainsChanged, 0, 0);
    for (size_t bank = 0; bank < VirionVoiceWorkers::maxBanks; ++bank) {
        cpu_set_t mask{};
        check(!plugin.renderWorkerAffinityForTest(bank, mask), "suspend joins all render threads");
    }
    instance.start(44100, placementBlockFrames, true);
    waitPlacementWorkers(instance, 4, "audio resume reprovisions the selected workers");
    checkFresh(4);
    std::cout << "PASS: one through four workers, live affinity changes, helper retirement, and mono/poly resume\n";
}

void testWorkerPlacement(bool mpcXl) {
    const auto inherited = callbackAffinity();
    const auto preferred = mpcXl ? mpcCpuPreference(inherited) : std::vector<int>{};
    testLiveWorkerPlacement(inherited, preferred);

    Instance first, second;
    const auto checkDisjoint = [](const WorkerCpus& a, const WorkerCpus& b) {
        for (const auto cpu : a)
            if (cpu >= 0)
                check(std::find(b.begin(), b.end(), cpu) == b.end(),
                      "two placed instances never claim the same core");
    };
    for (auto* instance : {&first, &second}) {
        instance->loadTone(virion::UnisonCount::eight);
        instance->virion().set(kEngineWorkerCountIndex, 4.f);
        instance->start(44100, placementBlockFrames, true);
        waitPlacementWorkers(*instance, 4, "each instance provisions four banks");
        check(instance->virion().voiceBudgetActiveForTest(), "each instance has Voice Budget on");
    }
    const auto firstCpus = workerAffinity(first, inherited, 4);
    const auto secondCpus = workerAffinity(second, inherited, 4);
    if (mpcXl) {
        check(firstCpus == expectedPlacement(preferred, 4), "the first instance takes the fastest complete set");
        check(secondCpus == expectedPlacement(preferred, 4, 4),
              "a second instance takes remaining cores or uses inherited fallback");
    }
    checkDisjoint(firstCpus, secondCpus);

    check(first.effect->initialDelay == second.effect->initialDelay,
          "placement does not change reported latency");
    bool audible = false;
    const auto compare = [&](std::initializer_list<Midi> midi={}) {
        const auto a = renderPlacementBlock(first, midi), b = renderPlacementBlock(second, midi);
        check(std::memcmp(a.left.data(), b.left.data(), placementBlockFrames * sizeof(float)) == 0 &&
              std::memcmp(a.right.data(), b.right.data(), placementBlockFrames * sizeof(float)) == 0,
              "different affinities produce identical stereo PCM");
        audible |= !a.silent();
    };
    for (unsigned char note = 48; note < 56; ++note)
        compare({{0, 0x90, note, 100}});
    for (int block = 0; block < 4; ++block)
        compare();
    check(audible, "placement comparison includes audible polyphonic output");
    for (const auto* instance : {&first, &second}) {
        const auto rendered = instance->virion().engineThreadDiagnosticsForTest();
        check(rendered.finalSynthesisVoices == 64 && rendered.finalActiveNotes == 8 &&
              rendered.missingCallbacks == 0 && rendered.requestsWithVoiceSteals == 0,
              "placement comparison fills the 64-voice budget without steals or delivery gaps");
        for (size_t lanes : instance->virion().activeLanesPerBankForTest())
            check(lanes == 16, "each bank renders exactly sixteen voices");
    }

    first.dispatch(effMainsChanged, 0, 0);
    const auto secondAfterRelease = [&] {
        renderPlacementBlock(second);
        return workerAffinity(second, inherited, 4);
    }();
    if (firstCpus[0] >= 0)
        check(secondAfterRelease == (secondCpus[0] < 0 ? firstCpus : secondCpus),
              "a waiting pool claims released cores and a placed pool keeps its existing cores");

    second.dispatch(effMainsChanged, 0, 0);
    for (auto* instance : {&first, &second}) {
        instance->virion().set(kEngineWorkerCountIndex, 1.f);
        instance->start(44100, placementBlockFrames, true);
        waitPlacementWorkers(*instance, 1, "each instance resumes as a single-worker pool");
    }
    const auto firstSingle = workerAffinity(first, inherited, 1);
    const auto secondSingle = workerAffinity(second, inherited, 1);
    if (CPU_COUNT(&inherited) > 1) {
        checkDisjoint(firstSingle, secondSingle);
        if (mpcXl) {
            check(firstSingle == expectedPlacement(preferred, 1), "the first singleton takes the fastest core");
            check(secondSingle == expectedPlacement(preferred, 1, 1), "the second singleton takes a distinct core");
        }
    }
    std::cout << "PASS: disjoint instance placement, callback affinity, and 64-voice stereo PCM\n";
}

#endif

void testDisplayedCapacityWaitsForRender() {
    Instance instance;
    instance.loadTone(virion::UnisonCount::eight);
    auto& plugin=instance.virion();
    plugin.set(kAdaptivePolyphonyIndex,1.f);
    plugin.set(kEngineWorkerCountIndex,1.f);
    instance.start(48000,256,true);
    for(int block=0;block<3;++block) {
        instance.process(256);
        instance.waitForWorker();
    }
    check(waitFor([&] {
        return instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes 2 / 16";
    }),"Settings starts with the renderer's confirmed two-note capacity");

    plugin.pauseEngineWorkerForTest(true);
    check(waitFor([&] {return plugin.engineWorkerPausedForTest();}),
          "the capacity regression pauses before consuming a queued patch edit");
    instance.setUnison(1);
    instance.process(256);
    check(plugin.noteLimitPerBankForTest()==2 && waitFor([&] {
        return instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes 2 / 16 -> 16/16";
    }),"a queued UI edit previews sixteen notes while confirmed capacity stays at two");
    plugin.pauseEngineWorkerForTest(false);
    instance.waitForWorker();
    instance.process(256);
    instance.waitForWorker();
    check(plugin.noteLimitPerBankForTest()==16 && waitFor([&] {
        return instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes 16 / 16";
    }),"Settings publishes the new sixteen-note capacity only after rendering accepts it");
}

void testFactoryMwaveVoiceBudget() {
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(11);
    std::array<char,256> name{};
    instance.dispatch(effGetProgramName,0,0,name.data());
    check(std::string(name.data()).find("MwaveLd BB")!=std::string::npos,
          "the regression selects the original MwaveLd BB factory program");
    plugin.set(kEngineWorkerCountIndex,4.f);
    plugin.set(kAdaptivePolyphonyIndex,1.f);
    instance.start(48000,256,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        const auto audio=instance.process(256,midi);
        instance.waitForWorker();
        return audio;
    };
    for(int block=0;block<3;++block)render();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0,
          "the factory regression uses the complete original resource cohort");
    const auto& patch=plugin.audiblePatch();
    check(patch.unison==virion::UnisonCount::three &&
          patch.filter1Mode==virion::FilterMode::analog2 && patch.oscillator3Level>0 &&
          patch.keyMode==virion::KeyMode::poly && patch.arpeggiator.mode==virion::ArpMode::off &&
          patch.tiModulation.portamento==0 && patch.tiModulation.slots[2].source==3 &&
          patch.tiModulation.slots[2].destinations[0]==102 &&
          patch.tiModulation.slots[2].amounts[0]==35,
          "MwaveLd retains its authored three-lane, Analog, OSC3 and wheel-to-phaser controls");
    check(plugin.engineWorkerCountRequested()==4 && plugin.activeVoiceBanksForTest()==4 &&
          plugin.noteLimitPerBankForTest()==2,
          "shared FX modulation lets MwaveLd use all four selected two-note banks");
    check(waitFor([&] {
        return instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes 8 / 64";
    }),"Settings reports the eight-note combined MwaveLd capacity");

    // Admit the chord quickly so the factory's zero sustain does not turn a
    // short decaying note into an accidental free-slot control.
    for(unsigned char note=48;note<56;note+=2)
        render({{0,0x90,note,100},{1,0x90,static_cast<unsigned char>(note+1),100}});
    const auto full=plugin.engineThreadDiagnosticsForTest();
    check(plugin.activeVoices()==8 && full.finalActiveNotes==8 &&
          full.requestsWithVoiceSteals==0 && full.missingFrames==0,
          "all eight MwaveLd notes fit before any voice is stolen");
    instance.waitForDisplay();
    check(!instance.voiceStealLight(),"the native MwaveLd voice-steal light stays off for the first eight notes");
    for(int note=48;note<56;++note)
        check(plugin.heldRenderNoteForTest(note),"every MwaveLd chord note retains its own held slot");

    render({{0,0xb0,1,100}});
    for(int block=0;block<3;++block)render();
    check(plugin.activeVoiceBanksForTest()==4 &&
          plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==0,
          "a nonzero mod wheel preserves the authored phaser route without collapsing the banks");
    render({{0,0x90,56,100}});
    const auto overflow=plugin.engineThreadDiagnosticsForTest();
    check(plugin.activeVoices()==8 && overflow.requestsWithVoiceSteals==1 &&
          overflow.missingFrames==0 && !plugin.heldRenderNoteForTest(48) &&
          plugin.heldRenderNoteForTest(56) && waitFor([&] {return instance.voiceStealLight();}),
          "MwaveLd steals its globally oldest held note only when the ninth note arrives");

    render({{0,0xb0,1,0}});
    for(unsigned char note=48;note<56;note+=2)
        render({{0,0x80,note,0},{1,0x80,static_cast<unsigned char>(note+1),0}});
    render({{0,0x80,56,0}});
    for(int block=0;block<2000 && plugin.activeVoices();++block)render();
    check(plugin.activeVoices()==0 && plugin.activeVoiceBanksForTest()==4 &&
          plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==1,
          "wheel reset and note releases finish every factory voice without extra steals");
}

void testFactoryMwaveSequentialPlayback(int activeBanks) {
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(11);
    plugin.set(kEngineWorkerCountIndex,float(activeBanks));
    instance.start(48000,256,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(256,midi);
        instance.waitForWorker();
    };
    for(int block=0;block<3;++block)render();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          plugin.activeVoiceBanksForTest()==size_t(activeBanks) && plugin.noteLimitPerBankForTest()==2,
          "sequential regression loads MwaveLd with the active two-note banks");
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)==
            (activeBanks==4?"Voice limit 64":"Voice limit 16") &&
            instance.parameterDisplay(kPatchNoteLimitIndex)==
            (activeBanks==4?"Usable notes 8 / 64":"Usable notes 2 / 16");
    }),"worker selection does not overstate the current allocator capacity");

    const auto notes=2*activeBanks;
    for(int i=0;i<=notes;++i) {
        const auto pitch=static_cast<unsigned char>(48+i);
        render({{0,0x90,pitch,100}});
        check(plugin.heldRenderNoteForTest(pitch),"the current key sounds throughout sequential playback");
        for(int earlier=48;earlier<pitch;++earlier)
            check(!plugin.heldRenderNoteForTest(earlier),"each previous key has already been released");
        if(i==0) {
            plugin.requestVoiceOccupancyForTest();
            render();
            check(waitFor([&] {
                return instance.parameterDisplay(kSettingsActiveVoicesIndex)=="Active 1 note / 3 voices";
            }),"the live counter samples the one-note three-lane MwaveLd allocation");
        }
        if(i<notes) {
            check(plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==0,
                  "new notes use free slots before a release is replaced");
            render({{0,0x80,pitch,0}});
        }
    }
    check(plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==1 &&
          waitFor([&] {return instance.parameterDisplay(kSettingsNoteAllocationIndex)=="Release tail reused";}),
          "a full bank still counts release-tail reuse and the Settings text identifies the victim");
    check(instance.health()==0,"reusing a release with only one held key does not warn of an interrupted note");
    plugin.requestVoiceOccupancyForTest();
    render();
    const auto expected="Active "+std::to_string(notes)+" notes / "+std::to_string(3*notes)+" voices";
    check(waitFor([&] {return instance.parameterDisplay(kSettingsActiveVoicesIndex)==expected;}),
          "active occupancy includes releasing notes across the actual worker banks");
    plugin.requestVoiceOccupancyForTest();
    render({{0,0xb0,120,0}});
    check(waitFor([&] {return instance.parameterDisplay(kSettingsActiveVoicesIndex)=="Active 0 notes / 0 voices";}),
          "All Sound Off clears the live occupancy");
}

void testFactoryMwaveLiveWorkerSelection() {
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(11);
    instance.start(48000,256,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(256,midi);
        instance.waitForWorker();
    };
    for(int block=0;block<3;++block)render();
    check(plugin.activeVoiceBanksForTest()==1 && plugin.noteLimitPerBankForTest()==2,
          "MwaveLd starts on one bank with two note slots");
    render({{0,0x90,48,100}});
    const auto workerSetting=plugin.hostParameter(kEngineWorkerCountIndex);
    instance.effect->setParameter(instance.effect,workerSetting,1.f);
    render();
    check(plugin.heldRenderNoteForTest(48) && plugin.activeVoiceBanksForTest()==1 &&
          instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit 16 (64 selected)" &&
          instance.parameterDisplay(kPatchNoteLimitIndex).find("Usable notes 2 / 16")==0,
          "the pending increase reports the running budget and preserves a sounding note");
    render({{0,0x80,48,0}});
    check(!plugin.heldRenderNoteForTest(48),"a note started before the selection still receives its note-off");
    render({{0,0xb0,120,0}});
    check(waitFor([&] {render();return plugin.activeVoiceBanksForTest()==4;}),
          "the idle renderer activates all four banks without restarting host audio");
    check(instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit 64" &&
          instance.parameterDisplay(kPatchNoteLimitIndex).find("Usable notes 8 / 64")==0,
          "the live Settings rows reflect the newly active capacity");

    for(unsigned char note=48;note<56;++note)render({{0,0x90,note,100}});
    check(plugin.activeVoices()==8 && plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==0,
          "the live worker increase admits all eight distinct notes without stealing");
    render({{0,0x90,56,100}});
    check(plugin.activeVoices()==8 && plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==1 &&
          !plugin.heldRenderNoteForTest(48) && plugin.heldRenderNoteForTest(56),
          "the ninth note is the first real steal with four live banks");
    instance.effect->setParameter(instance.effect,workerSetting,1.f/3.f);
    render();
    check(plugin.activeVoiceBanksForTest()==4 && plugin.heldRenderNoteForTest(56),
          "a pending reduction does not retire any sounding notes");
    render({{0,0xb0,120,0}});
    check(waitFor([&] {render();return plugin.activeVoiceBanksForTest()==2;}),
          "after release the same running renderer adopts the smaller pool");
    instance.effect->setParameter(instance.effect,workerSetting,0.f);
    check(waitFor([&] {render();return plugin.activeVoiceBanksForTest()==1;}) &&
          plugin.engineThreadDiagnosticsForTest().missingFrames==0,
          "the initialized pool can return to one worker without losing callbacks");
}

void testFactoryPacificSharedArp(double hostRate,int workers) {
    constexpr int notesPerBank = 4;
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(18);
    std::array<char,256> name{};
    instance.dispatch(effGetProgramName,0,0,name.data());
    check(std::string(name.data()).find("Pacific KS")!=std::string::npos,
          "the shared scheduler regression uses stock Pacific KS");
    plugin.set(kEngineWorkerCountIndex,float(workers));
    instance.start(hostRate,256,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(256,midi);
        instance.waitForWorker();
    };
    for(int block=0;block<3;++block)render();
    const auto& patch=plugin.audiblePatch();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          patch.arpeggiator.mode==virion::ArpMode::chord &&
          patch.oscillator3Routing==virion::Oscillator3Routing::slave &&
          virion::analogFilterMode(patch.filter1Mode) && patch.unison==virion::UnisonCount::two &&
          plugin.activeVoiceBanksForTest()==size_t(workers) && plugin.noteLimitPerBankForTest()==notesPerBank,
          "stock Pacific Chord mode admits four notes on each active bank");
    const auto capacity=notesPerBank*workers;
    const auto extraPitch=static_cast<unsigned char>(48+capacity);
    const auto queueChord=[&] {
        for(unsigned char note=48;note<extraPitch;note+=2)
            instance.queueMidi({{0,0x90,note,100},{0,0x90,static_cast<unsigned char>(note+1),100}});
    };
    queueChord();
    render();
    for(int block=0;block<300 && plugin.activeVoices()<size_t(capacity);++block)render();
    const auto full=plugin.engineThreadDiagnosticsForTest();
    std::cout<<"Pacific chord rate="<<hostRate<<" notes="<<full.finalActiveNotes
             <<" voices="<<full.finalSynthesisVoices<<" swaps="<<full.requestsWithVoiceSteals
             <<" missing="<<full.missingFrames<<'\n'<<std::flush;
    check(full.finalActiveNotes==uint64_t(capacity) && full.finalSynthesisVoices==uint64_t(2*capacity) &&
          full.requestsWithVoiceSteals==0 && full.missingFrames==0,
          "a single arp chord fills all banks without stealing");
    const auto voiceLimit=std::to_string(16*workers);
    check(instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit "+voiceLimit &&
          instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes "+std::to_string(capacity)+" / "+voiceLimit,
          "Settings reads the shared arpeggiator's running capacity");
    for(unsigned char note=48;note<extraPitch;++note)
        check(plugin.heldRenderNoteForTest(note),"one scheduler retains every generated pitch");
    // Reset the chord clock so the additional pitch follows its initial step
    // by one sample, before a short gate can leave tails in the pool.
    render({{0,0xb0,120,0}});
    queueChord();
    render({{1,0x90,extraPitch,100}});
    for(int block=0;block<300 && plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==0;++block)render();
    check(plugin.activeVoices()==size_t(capacity) &&
          plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==1 &&
          waitFor([&] {return instance.parameterDisplay(kSettingsNoteAllocationIndex)=="Note stolen";}),
          "the next generated pitch after filling every bank causes the first replacement");

    render({{0,0xb0,120,0}});
    for(int block=0;block<12;++block)render();
    check(plugin.activeVoices()==0,"All Sound Off clears both the scheduler and every bank");
    render({{23,0x90,67,100}});
    check(plugin.activeVoices()==1 && plugin.heldRenderNoteForTest(67),
          "the cleared scheduler produces one note across all banks");
    render({{255,0x80,67,0}});
    for(int block=0;block<400 && plugin.activeVoices();++block)render();
    check(plugin.activeVoices()==0,"generated gate release and physical key-up retire all voices");
    std::cout<<"PASS: stock Pacific KS shared Chord arp, "<<capacity<<"-note capacity and MIDI release at "
             <<hostRate<<" Hz with "<<workers<<" workers\n";
}

enum class MwaveHostLifecycle { redundantHints, changedBlock, lateProjectRestore, reentrantIoChanged };

void testFactoryMwaveHostLifecycle(MwaveHostLifecycle lifecycle) {
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(11);
    plugin.set(kAdaptivePolyphonyIndex,1.f);
    plugin.set(kEngineWorkerCountIndex,lifecycle==MwaveHostLifecycle::lateProjectRestore?1.f:4.f);
    if(lifecycle==MwaveHostLifecycle::reentrantIoChanged)instance.resizeOnIoChanged.store(512);
    instance.start(48000,256,true);
    int frames=lifecycle==MwaveHostLifecycle::reentrantIoChanged?512:256;
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        const auto audio=instance.process(frames,midi);
        instance.waitForWorker();
        return audio;
    };
    for(int block=0;block<3;++block)render();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          plugin.noteLimitPerBankForTest()==2,
          "host-lifecycle regression loads original MwaveLd resources and its two-note bank budget");

    if(lifecycle==MwaveHostLifecycle::redundantHints) {
        render({{0,0x90,48,100}});
        check(plugin.heldRenderNoteForTest(48),"a factory note is sounding before duplicate configuration hints");
        instance.dispatch(effSetBlockSize,0,256);
        instance.dispatch(effSetSampleRate,0,0,nullptr,48000.f);
    } else if(lifecycle==MwaveHostLifecycle::changedBlock) {
        frames=512;
        instance.dispatch(effSetBlockSize,0,frames);
    } else if(lifecycle==MwaveHostLifecycle::lateProjectRestore) {
        check(plugin.activeVoiceBanksForTest()==1,"the late-restore fixture initially has one worker");
        Instance saved;
        saved.selectFactoryProgram(11);
        saved.virion().set(kAdaptivePolyphonyIndex,1.f);
        saved.virion().set(kEngineWorkerCountIndex,4.f);
        saved.requestThread(true);
        void* bytes=nullptr;
        const auto length=saved.dispatch(effGetChunk,0,0,&bytes);
        check(length>0 && bytes,"save the four-worker factory project for a post-mains restore");
        std::vector<uint8_t> chunk(static_cast<const uint8_t*>(bytes),static_cast<const uint8_t*>(bytes)+length);
        check(instance.dispatch(effSetChunk,0,length,chunk.data())!=0 &&
              plugin.engineWorkerCountRequested()==4,
              "a project restored after mains requests four workers before StartProcess");
    } else {
        check(instance.reentrantBlockChanges.load()==1 && plugin.maxBlockSize()==512 &&
              plugin.activeVoiceBanksForTest()==4,
              "IOChanged synchronously rebuilds all four banks before any later StartProcess");
    }
    instance.dispatch(effStartProcess);
    for(int block=0;block<3;++block)render();
    if(lifecycle==MwaveHostLifecycle::lateProjectRestore)
        check(waitFor([&] {render();return plugin.activeVoiceBanksForTest()==4;}),
              "late project restore provisions and activates the selected banks");
    if(lifecycle==MwaveHostLifecycle::redundantHints)
        check(plugin.heldRenderNoteForTest(48),"redundant rate/block hints and StartProcess preserve a held factory note");
    check(plugin.engineWorkerCountRequested()==4 && plugin.activeVoiceBanksForTest()==4 &&
          plugin.noteLimitPerBankForTest()==2,
          "StartProcess activates four requested banks after configuration or late restore");
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit 64" &&
            instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes 8 / 64";
    }),"Settings reports the active four-worker mode after each host lifecycle ordering");
    std::cout<<"Mwave lifecycle mode="<<int(lifecycle)<<" requested="<<plugin.engineWorkerCountRequested()
             <<" active="<<plugin.activeVoiceBanksForTest()<<" per-bank="<<plugin.noteLimitPerBankForTest()
             <<" status="<<instance.parameterDisplay(kVoiceLimitIndex)
             <<" notes="<<instance.parameterDisplay(kPatchNoteLimitIndex)<<'\n'<<std::flush;
    if(lifecycle!=MwaveHostLifecycle::redundantHints)render({{0,0x90,48,100}});
    instance.dispatch(effStartProcess);
    render();
    check(plugin.heldRenderNoteForTest(48),"repeated StartProcess is idempotent for a sounding factory note");
    for(unsigned char note=49;note<56;++note)render({{0,0x90,note,100}});
    const auto full=plugin.engineThreadDiagnosticsForTest();
    check(plugin.activeVoices()==8 && full.finalActiveNotes==8 &&
          full.requestsWithVoiceSteals==0 && full.missingFrames==0,
          "all host lifecycle orderings admit eight factory notes before any steal");
    for(int note=48;note<56;++note)
        check(plugin.heldRenderNoteForTest(note),"host lifecycle changes retain every admitted factory note");
    instance.waitForDisplay();
    check(instance.health()==0 && !instance.voiceStealLight(),
          "neither Settings warning lights before the ninth factory note");
    render({{0,0x90,56,100}});
    check(plugin.activeVoices()==8 && plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==1 &&
          waitFor([&] {return instance.health()==3 && instance.voiceStealLight();}),
          "the ninth factory note raises the first voice-steal event after every host ordering");
    render({{0,0xb0,120,0}});
    check(plugin.activeVoices()==0,"all-sound-off clears every lifecycle regression bank");
}

void testFactoryHappyVoiceBudget(int workers) {
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(15);
    std::array<char,256> name{};
    instance.dispatch(effGetProgramName,0,0,name.data());
    check(std::string(name.data()).find("HappyLd BB")!=std::string::npos,
          "the second factory regression selects original HappyLd BB");
    plugin.set(kEngineWorkerCountIndex,float(workers));
    plugin.set(kAdaptivePolyphonyIndex,1.f);
    instance.start(48000,256,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(256,midi);
        instance.waitForWorker();
    };
    for(int block=0;block<3;++block)render();
    const auto& patch=plugin.audiblePatch();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          patch.unison==virion::UnisonCount::two && patch.oscillator3Level>0 &&
          !virion::analogFilterMode(patch.filter1Mode) && !virion::analogFilterMode(patch.filter2Mode),
          "HappyLd retains its authored two-lane OSC3 patch and ordinary filters");
    const int capacity=6*workers,voices=16*workers;
    check(plugin.activeVoiceBanksForTest()==size_t(workers) && plugin.noteLimitPerBankForTest()==6,
          "HappyLd contributes six usable notes per active worker");
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit "+std::to_string(voices) &&
            instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes "+std::to_string(capacity)+
                " / "+std::to_string(voices);
    }),"HappyLd Settings distinguishes synthesis voices from six notes per worker");
    for(int note=48;note<48+capacity;note+=2)
        render({{0,0x90,static_cast<unsigned char>(note),100},
                {1,0x90,static_cast<unsigned char>(note+1),100}});
    const auto full=plugin.engineThreadDiagnosticsForTest();
    check(plugin.activeVoices()==size_t(capacity) && full.finalActiveNotes==uint64_t(capacity) &&
          full.requestsWithVoiceSteals==0 && full.missingFrames==0,
          "HappyLd fills its combined note capacity without any premature steal");
    for(int note=48;note<48+capacity;++note)
        check(plugin.heldRenderNoteForTest(note),"every HappyLd factory note retains its own held slot");
    instance.waitForDisplay();
    check(!instance.voiceStealLight(),"the HappyLd native light stays off until its note capacity is exceeded");
    render({{0,0x90,static_cast<unsigned char>(48+capacity),100}});
    check(plugin.activeVoices()==size_t(capacity) &&
          plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==1 &&
          waitFor([&] {return instance.voiceStealLight();}),
          "the seventh or twenty-fifth HappyLd note raises the first actual voice-steal light");
    render({{0,0xb0,120,0}});
    check(plugin.activeVoices()==0,"all-sound-off clears every HappyLd worker");
}

void testFactoryPheonixVoiceBudget(int program, int workers) {
    constexpr int frames=256, firstNote=48, notesPerBank=2, lanesPerNote=3;
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(program);
    std::array<char,256> name{};
    instance.dispatch(effGetProgramName,0,0,name.data());
    check(plugin.currentProgram()==program && std::string(name.data()).find("Pheonix")!=std::string::npos,
          "the factory regression selects Pheonix from the requested original bank");
    plugin.set(kEngineWorkerCountIndex,float(workers));
    check(plugin.getBool(kAdaptivePolyphonyIndex),"Pheonix starts with the default voice budget enabled");
    instance.start(48000,frames,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        auto audio=instance.process(frames,midi);
        instance.waitForWorker();
        return audio;
    };
    for(int block=0;block<3;++block)render();
    const auto& patch=plugin.audiblePatch();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          patch.unison==virion::UnisonCount::three && patch.ti2GrainMode[0]==5 &&
          patch.keyMode==virion::KeyMode::poly && patch.arpeggiator.mode==virion::ArpMode::matrix &&
          patch.arpeggiator.pattern==22 &&
          patch.tiModulation.slots[0].source==28 && patch.tiModulation.slots[1].source==28,
          "Pheonix preserves its authored grain and matrix routes with arpeggiator pattern 22");
    const int capacity=notesPerBank*workers, voices=16*workers;
    check(plugin.engineWorkerCountRequested()==size_t(workers) && plugin.activeVoiceBanksForTest()==size_t(workers) &&
          plugin.noteLimitPerBankForTest()==notesPerBank,
          "Pheonix activates all selected render banks with two usable notes per bank");
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit "+std::to_string(voices) &&
            instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes "+std::to_string(capacity)+
                " / "+std::to_string(voices);
    }),"the host Settings rows show the allocator's Pheonix budget");

    for(int index=0;index<capacity;index+=2) {
        render({{index,0x90,static_cast<unsigned char>(firstNote+index),100},
                {37+index,0x90,static_cast<unsigned char>(firstNote+index+1),100}});
        const auto prefix=plugin.engineThreadDiagnosticsForTest();
        check(prefix.finalActiveNotes==uint64_t(index+2) &&
              prefix.finalSynthesisVoices==uint64_t(lanesPerNote*(index+2)) &&
              prefix.requestsWithVoiceSteals==0 && prefix.missingFrames==0,
              "each sample-offset Pheonix chord prefix fits without a steal or delivery gap");
        for(int note=firstNote;note<=firstNote+index+1;++note)
            check(plugin.heldRenderNoteForTest(note),"each admitted Pheonix key remains held");
    }
    const auto lanes=plugin.activeLanesPerBankForTest();
    for(size_t bank=0;bank<lanes.size();++bank)
        check(lanes[bank]==(bank<size_t(workers)?size_t(lanesPerNote*notesPerBank):0u),
              "the full Pheonix chord occupies six synthesis lanes on each enabled bank");
    plugin.requestVoiceOccupancyForTest();
    check(!render().silent(),"the full Pheonix chord produces audio through the queued renderer");
    const auto occupancy="Active "+std::to_string(capacity)+" notes / "+
        std::to_string(lanesPerNote*capacity)+" voices";
    check(waitFor([&] {return instance.parameterDisplay(kSettingsActiveVoicesIndex)==occupancy;}),
          "the native occupancy readout counts every Pheonix synthesis lane");
    instance.waitForDisplay();
    check(!instance.voiceStealLight() && instance.parameterDisplay(kSettingsNoteAllocationIndex)=="Ready",
          "the native Pheonix warning stays off while the chord fits the combined budget");

    const auto extra=static_cast<unsigned char>(firstNote+capacity);
    render({{113,0x90,extra,100}});
    const auto overflow=plugin.engineThreadDiagnosticsForTest();
    check(overflow.finalActiveNotes==uint64_t(capacity) &&
          overflow.finalSynthesisVoices==uint64_t(lanesPerNote*capacity) &&
          overflow.requestsWithVoiceSteals==1 && overflow.missingFrames==0 &&
          !plugin.heldRenderNoteForTest(firstNote) && plugin.heldRenderNoteForTest(extra),
          "the first Pheonix note above capacity replaces only the globally oldest held note");
    check(waitFor([&] {
        return instance.voiceStealLight() && instance.parameterDisplay(kSettingsNoteAllocationIndex)=="Note stolen";
    }),"the first actual Pheonix steal sets both native Settings indications");
    for(int note=firstNote;note<firstNote+capacity;note+=2)
        render({{13,0x80,static_cast<unsigned char>(note),0},
                {183,0x80,static_cast<unsigned char>(note+1),0}});
    render({{27,0x90,extra,0}});
    for(int block=0;block<256 && plugin.activeVoices();++block)render();
    const auto released=plugin.engineThreadDiagnosticsForTest();
    check(released.finalActiveNotes==0 && released.finalSynthesisVoices==0 &&
          plugin.activeVoiceBanksForTest()==size_t(workers) &&
          released.requestsWithVoiceSteals==1 && released.missingFrames==0,
          "Pheonix note-offs retire the chord across all workers without additional steals or gaps");
}

void testFactoryPheonixVoiceBudgets() {
    for(int program:{115,245})
        for(int workers:{1,2,4})
            testFactoryPheonixVoiceBudget(program,workers);
}

void testAggregateVoiceStealPriority() {
    Instance instance;
    instance.loadTone(virion::UnisonCount::eight);
    auto& plugin=instance.virion();
    plugin.set(kAmpParameters[3],0.f);
    plugin.set(kEngineWorkerCountIndex,2);
    instance.start(48000,256,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(256,midi);
        instance.waitForWorker();
    };
    const auto fill=[&] {
        for(unsigned char note=60;note<64;++note)render({{0,0x90,note,100}});
    };
    fill();
    render({{0,0x80,61,0},{0,0x90,64,100}});
    check(plugin.heldRenderNoteForTest(60) && plugin.heldRenderNoteForTest(62) &&
          plugin.heldRenderNoteForTest(63) && plugin.heldRenderNoteForTest(64),
          "a releasing note in another bank is stolen before any held note");

    render({{0,0xb0,120,0}});
    fill();
    render({{0,0x80,62,0}});
    for(int block=0;block<50;++block)render();
    check(plugin.activeVoices()==3,"one bank has room after the release settles");
    render({{0,0x90,64,100}});
    check(plugin.activeVoices()==4 && plugin.heldRenderNoteForTest(60),
          "the free bank admits a new note without stealing");
    render({{0,0x90,65,100}});
    check(!plugin.heldRenderNoteForTest(60) && plugin.heldRenderNoteForTest(61) &&
          plugin.heldRenderNoteForTest(65),"overflow steals the globally oldest note regardless of the next bank");

    plugin.set(kKeyModeIndex,float(virion::KeyMode::mono3));
    render();
    check(waitFor([&] {
        return instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit 16 (32 selected)" &&
            instance.parameterDisplay(kPatchNoteLimitIndex)=="Usable notes 1 / 16";
    }),"Settings exposes a one-bank fallback when the patch is monophonic");
}

void testDefaultVoiceBudgetWithoutResume() {
    Instance instance;
    instance.loadTone(virion::UnisonCount::eight);
    instance.dispatch(effSetBlockSize,0,256);
    for(unsigned char note=60;note<63;++note)instance.process(256,{{0,0x90,note,100}});
    check(instance.virion().noteLimitPerBankForTest()==2 && instance.virion().activeVoices()==2,
          "lazy host prepare applies the default single-bank voice budget before explicit resume");

    Instance optedOut;
    optedOut.loadTone(virion::UnisonCount::eight);
    optedOut.virion().set(kAdaptivePolyphonyIndex,0.f);
    optedOut.dispatch(effSetBlockSize,0,256);
    for(unsigned char note=60;note<63;++note)optedOut.process(256,{{0,0x90,note,100}});
    check(optedOut.virion().noteLimitPerBankForTest()==2 && optedOut.virion().activeVoices()==2 &&
          optedOut.virion().activeLanesPerBankForTest()[0]==16,
          "lazy host prepare enforces sixteen synthesis lanes even when Voice Budget is off");
}

void testSparseTwoBankSpans() {
    Instance instance;
    instance.loadTone();
    auto& plugin=instance.virion();
    plugin.set(kAmpParameters[3],0.f);
    plugin.set(kEngineWorkerCountIndex,2);
    instance.start(48000,32,true);
    const auto render=[&](int frames,std::initializer_list<Midi> midi={}) {
        instance.process(frames,midi);
        instance.waitForWorker();
    };
    for(int block=0;block<512 && !plugin.inlineVoiceSpansForTest();++block)render(32);
    const auto warmHelpers=plugin.helperVoiceSpansForTest()[0];
    const auto warmInline=plugin.inlineVoiceSpansForTest();
    check(warmInline>0,"settled empty banks enter short-span inline rendering");
    render(32,{{0,0x90,60,100}});
    check(plugin.activeVoiceBanksForTest()==2 && plugin.activeVoices()==1 &&
          plugin.inlineVoiceSpansForTest()==warmInline+1 && plugin.helperVoiceSpansForTest()[0]==warmHelpers,
          "one occupied bank renders a short span without waking the helper");
    render(64);
    check(plugin.helperVoiceSpansForTest()[0]==warmHelpers+1,"long spans retain helper dispatch");

    render(32,{{16,0x80,60,0},{16,0x90,67,100}});
    check(plugin.inlineVoiceSpansForTest()==warmInline+2 && plugin.helperVoiceSpansForTest()[0]==warmHelpers+2,
          "a MIDI-split span dispatches the helper as soon as both banks have work, including releases");
    for(int block=0;block<256 && plugin.activeVoices()>1;++block)render(64);
    check(plugin.activeVoices()==1,"the first bank's release retires while the helper still has a note");
    const auto helperSpans=plugin.helperVoiceSpansForTest();
    const auto inlineSpans=plugin.inlineVoiceSpansForTest();
    render(32);
    check(plugin.inlineVoiceSpansForTest()==inlineSpans+1 && plugin.helperVoiceSpansForTest()==helperSpans &&
          plugin.engineThreadDiagnosticsForTest().missingFrames==0,
          "a short span with only the non-primary bank occupied also returns to inline rendering");
    render(32,{{0,0xb0,1,127}});
    check(plugin.helperVoiceSpansForTest()[0]==helperSpans[0]+1,
          "moving controls keep their own bank even when a release has retired");
}

void testShortFourBankSpans() {
    Instance instance;
    instance.loadTone();
    auto& plugin=instance.virion();
    plugin.set(kEngineWorkerCountIndex,4);
    plugin.set(kAdaptivePolyphonyIndex,0);
    // Keep host and engine span sizes equal even when native resources enable SRC.
    instance.start(48000,32,true);
    check(instance.effect->initialDelay==96,"a 32-frame host starts three blocks behind");
    for(int i=0;i<16;++i) {
        instance.process(32,{{0,0x90,static_cast<unsigned char>(48+i),100}});
        instance.waitForWorker();
    }
    check(plugin.activeVoiceBanksForTest()==4 && plugin.activeVoices()==16,
          "short inline rendering keeps all four voice banks and all held notes");
    const auto inlineSpans=plugin.inlineVoiceSpansForTest();
    check(inlineSpans==16,"the coordinator renders short four-bank spans within the voice budget");
    instance.process(64);
    instance.waitForWorker();
    check(plugin.inlineVoiceSpansForTest()==inlineSpans,"long spans retain helper dispatch");

    instance.setUnison(8);
    instance.process(32);
    instance.waitForWorker();
    check(plugin.inlineVoiceSpansForTest()==inlineSpans,"short spans above the voice budget retain helper dispatch");
    const auto diagnostic=plugin.engineThreadDiagnosticsForTest();
    check(diagnostic.finalActiveNotes==8 && diagnostic.finalSynthesisVoices==64 &&
          diagnostic.requestsWithVoiceSteals==1 && diagnostic.missingCallbacks==0,
          "live Unison trims each bank to sixteen lanes before rendering with Voice Budget off");
}

void testFactoryKissMeReleaseReuse(double rate,size_t workers) {
    using namespace std::chrono_literals;
    Instance instance(workers);
    auto& plugin=instance.virion();
    plugin.setHostCallbackDurationForTest(0ns);
    instance.selectFactoryProgram(62);
    std::array<char,256> name{};
    instance.dispatch(effGetProgramName,0,0,name.data());
    check(std::string(name.data()).find("Kiss Me KS")!=std::string::npos,
          "the release-reuse fixture selects the factory Kiss Me KS");
    instance.start(rate,128,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        const auto block=instance.process(128,midi);
        instance.waitForWorker();
        return block;
    };
    render();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          plugin.activeVoiceBanksForTest()==workers,"Kiss Me KS uses the selected resource-backed workers");
    constexpr unsigned char first=36;
    constexpr unsigned char released=first+1;
    const unsigned capacity=unsigned(workers*plugin.noteLimitPerBankForTest());
    for(unsigned i=0;i<capacity;++i)render({{0,0x90,static_cast<unsigned char>(first+i),100}});
    check(plugin.activeVoices()==capacity &&
          plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==0,
          "Kiss Me KS fills its capacity before reuse");
    for(int block=0;block<8;++block)render();
    const auto incoming=static_cast<unsigned char>(first+capacity);
    const auto before=plugin.engineThreadDiagnosticsForTest();
    check(!render({{0,0x80,released,0},{16,0x90,incoming,100}}).silent(),
          "Kiss Me KS is audible entering the release reuse");
    for(int block=0;block<8;++block)
        check(!render().silent(),"Kiss Me KS stays audible through the replacement and worker latency");
    const auto after=plugin.engineThreadDiagnosticsForTest();
    check(after.requestsWithVoiceSteals==before.requestsWithVoiceSteals+1 &&
          plugin.heldRenderNoteForTest(first) && plugin.heldRenderNoteForTest(incoming),
          "the releasing slot is replaced while the oldest held note survives");
    check(after.expectedFrames-before.expectedFrames==after.deliveredFrames-before.deliveredFrames &&
          after.missingFrames==before.missingFrames && plugin.missedCallbacksForTest()==0,
          "release reuse delivers every due frame and leaves the missed callback count at zero");
    check(waitFor([&] {
        return instance.parameterDisplay(kSettingsNoteAllocationIndex)=="Release tail reused" &&
               instance.parameterDisplay(kSettingsMissedCallbacksIndex)=="Ready / 0 missed" &&
               instance.health()==0;
    }),"release reuse and callback health are separately visible on Settings");

    plugin.setHostCallbackDurationForTest(6ms);
    render();
    plugin.setHostCallbackDurationForTest(0ns);
    check(waitFor([&] {
        return instance.parameterDisplay(kSettingsMissedCallbacksIndex)=="Late / 1 missed";
    }),"a late callback on Kiss Me KS updates the same Settings counter");
    std::cout<<"PASS: Kiss Me KS release reuse at "<<rate<<" Hz with "<<workers
             <<" worker(s), "<<capacity<<" slots, zero missing frames across the steal\n";
}

void testDenseFactoryVoiceBanks(double rate,bool adaptive=true) {
    Instance instance;
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(62);
    std::array<char,256> name{};
    instance.dispatch(effGetProgramName,0,0,name.data());
    check(std::string(name.data()).find("Kiss Me KS")!=std::string::npos,
          "the dense bank fixture selects original Kiss Me KS");
    plugin.set(kEngineWorkerCountIndex,4.f);
    plugin.set(kAdaptivePolyphonyIndex,adaptive?1.f:0.f);
    instance.start(rate,32,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(32,midi);
        instance.waitForWorker();
    };
    render();
    const unsigned notesPerBank=adaptive?12:16;
    const auto capacity=notesPerBank*4;
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          plugin.activeVoiceBanksForTest()==4 && plugin.noteLimitPerBankForTest()==notesPerBank,
          "Kiss Me KS enables all four banks with the selected patch budget");
    for(unsigned char note=36;note<52;++note)render({{0,0x90,note,100}});
    const auto light=plugin.engineThreadDiagnosticsForTest();
    check(light.finalSynthesisVoices==16 && light.requestsWithVoiceSteals==0,
          "the light chord occupies sixteen synthesis lanes");
    const auto helpers=plugin.helperVoiceSpansForTest();
    const auto inlineSpans=plugin.inlineVoiceSpansForTest();
    // At both rates, a host32 span fits the rate-aware inline geometry.
    // Only the first bank's resource-weighted budget can be consolidated.
    const size_t weightedDense=16>notesPerBank?16-notesPerBank:0;
    check(inlineSpans>0 && std::all_of(helpers.begin(),helpers.end(),[&](size_t count){return count==weightedDense;}),
          "short requests use helpers once their notes exceed one bank's current budget");
    render({{0,0x90,52,100}});
    const auto denseHelpers=plugin.helperVoiceSpansForTest();
    for(size_t i=0;i<helpers.size();++i)
        check(denseHelpers[i]==helpers[i]+1,"every helper renders its bank on the dense request");
    check(plugin.inlineVoiceSpansForTest()==inlineSpans,"the dense request does not render inline");
    constexpr unsigned firstNote=36;
    for(unsigned note=53;note<firstNote+capacity;++note)
        render({{0,0x90,static_cast<unsigned char>(note),100}});
    const auto full=plugin.engineThreadDiagnosticsForTest();
    check(full.finalSynthesisVoices==capacity && full.requestsWithVoiceSteals==0,
          "the dense route fills the combined budget before stealing");
    for(const auto lanes:plugin.activeLanesPerBankForTest())
        check(lanes==notesPerBank,"the factory chord spreads evenly across all four banks");
    const auto fullHelpers=plugin.helperVoiceSpansForTest();
    for(size_t i=0;i<helpers.size();++i)
        check(fullHelpers[i]==denseHelpers[i]+capacity-17,"each dense request advances every helper bank");
    render({{16,0xb0,1,0}});
    const auto splitHelpers=plugin.helperVoiceSpansForTest();
    for(size_t i=0;i<helpers.size();++i)
        check(splitHelpers[i]==fullHelpers[i]+2,"dense MIDI-split spans keep every helper bank running");
    check(plugin.inlineVoiceSpansForTest()==inlineSpans,"dense split spans do not render inline");
    render({{0,0x90,static_cast<unsigned char>(firstNote+capacity),100}});
    const auto overflow=plugin.engineThreadDiagnosticsForTest();
    check(overflow.missingFrames==0 && overflow.finalSynthesisVoices==capacity &&
          overflow.requestsWithVoiceSteals==1 && !plugin.heldRenderNoteForTest(firstNote),
          "the first note beyond the combined limit replaces the oldest note");
    const auto resetInlineSpans=plugin.inlineVoiceSpansForTest();
    render({{0,0xb0,120,0}});
    check(plugin.activeVoices()==0,"a reset clears every rendered bank");
    if(rate==48000)
        check(plugin.inlineVoiceSpansForTest()==resetInlineSpans+1,
              "the empty native render returns to the coordinator");
}

void testSharedDistortionPatchVolume() {
    using namespace virion;
    Patch patch;
    patch.oscillator1=patch.oscillator2=Waveform::sine;
    patch.filter1Mode=patch.filter2Mode=FilterMode::bypass;
    patch.amplitude={0,0,1,.02};
    patch.gain=virusPatchVolume(94);
    patch.effects.distortionType=16;
    patch.effects.distortionMix=0;
    patch.effects.drive=12;
    patch.tiModulation.enabled=true;
    auto& slot=patch.tiModulation.slots[0];
    slot.source=3;
    slot.destinations[0]=127;
    slot.amounts[0]=63;

    auto direct=std::make_unique<Engine>();
    auto primary=std::make_unique<Engine>();
    const auto commonTables=distortion_native_fixture::commonTables();
    for(auto* engine:{direct.get(),primary.get()}) {
        check(engine->setTI2CommonDistortionTables(&commonTables),"native shared distortion resources bind");
        check(engine->setPatch(patch),"the wheel-to-distortion patch configures");
        engine->prepare(48000);
    }
    VirionVoiceWorkers workers(*primary);
    for(std::size_t i=1;i<workers.maxBanks;++i) {
        auto helper=primary->prepareVoiceBank(48000,false,false,false);
        check(helper && helper->syncIdleVoiceBankFrom(*primary),
              "admit a synchronized helper with the primary's patch and controls");
        workers.addBank(std::move(helper));
    }
    workers.setCount(workers.maxBanks);
    direct->noteOn(60,100);
    workers.bank(1).noteOnInVoiceBank(60,100,1);

    Block reference, actual;
    bool hasAudio=false;
    for(int span=0;span<24;++span) {
        if(span==4 || span==12) {
            patch.gain=span==4 ? virusPatchVolume(120) : 0.0;
            const auto wheel=span==4 ? .9 : .25;
            check(direct->setPatch(patch),"automate the direct Patch Volume");
            direct->modWheel(wheel);
            for(std::size_t bank=0;bank<workers.count();++bank) {
                check(workers.bank(bank).setPatch(patch),"automate the matching bank Patch Volume");
                workers.bank(bank).modWheel(wheel);
            }
        }
        const std::size_t count=span%2 ? 512 : 32;
        direct->render(reference.left.data(),reference.right.data(),count);
        workers.render(actual.left.data(),actual.right.data(),count);
        check(std::equal(reference.left.begin(),reference.left.begin()+count,actual.left.begin()) &&
              std::equal(reference.right.begin(),reference.right.begin()+count,actual.right.begin()),
              "shared insert and Patch Volume remain exact across helper dispatch and short inline blocks");
        hasAudio |= !actual.silent();
    }
    check(hasAudio,"the shared insert test renders a sounding voice in a helper bank");
}

void testPolyphonicGlideBanks() {
    Instance instance(4);
    instance.loadTone();
    auto& plugin=instance.virion();
    int glide=-1;
    for(int i=0;i<kParamCount;++i)
        if(plugin.param(i).id=="tiModulation.portamento")glide=i;
    check(glide>=0,"the authored portamento binding exists");
    plugin.set(glide,1);
    plugin.set(kAdaptivePolyphonyIndex,0);
    instance.start(48000,256,true);
    for(int block=0;block<4;++block) {
        instance.process(256);
        instance.waitForWorker();
    }
    check(plugin.activeVoiceBanksForTest()==4,
          "polyphonic static portamento uses all four selected voice banks");
    check(plugin.audiblePatch().tiModulation.portamento==1,
          "parallel rendering preserves the authored portamento");
    check(!plugin.voiceBudgetActiveForTest(),"the exact pitch reference uses unstaggered controls in both engines");
    plugin.set(glide,127);
    instance.process(256);instance.waitForWorker();
    auto reference=plugin.prepareRenderReferenceForTest();
    check(reference && virion::samePatch(reference->patch(),plugin.audiblePatch()),
          "the single-bank pitch reference copies actual resources, controls and the rendered patch");
    std::cout<<"Glide reference TI AMP="<<reference->patch().ti2Amplitude
             <<" release="<<reference->patch().amplitude.release
             <<" raw release="<<unsigned(reference->patch().ti2AmplitudeControls[4])<<'\n';
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        int position=0;
        std::array<float,256> left{},right{};
        for(const auto& message:midi) {
            if(message.offset>position)reference->render(left.data(),right.data(),size_t(message.offset-position));
            position=message.offset;
            if(message.status==0x90)reference->noteOn(message.data1,message.data2);
            else if(message.status==0x80)reference->noteOff(message.data1,message.data2);
            else if(message.status==0xb0 && message.data1==120)reference->panic();
            else if(message.status==0xb0 && message.data1==123)reference->allNotesOff();
        }
        if(position<256)reference->render(left.data(),right.data(),size_t(256-position));
        instance.process(256,midi);instance.waitForWorker();
        if(plugin.previousRenderNotePitchForTest()!=reference->previousNotePitch())
            std::cerr<<"glide mismatch actual="<<std::setprecision(17)<<plugin.previousRenderNotePitchForTest()
                     <<" expected="<<reference->previousNotePitch()<<" events="<<midi.size()
                     <<" activebanks="<<plugin.activeVoiceBanksForTest()<<'\n';
        check(plugin.previousRenderNotePitchForTest()==reference->previousNotePitch(),
              "the MPC coordinator shares exact current glide pitch across banks and MIDI offsets");
    };
    render({{0,0x90,60,100}});render({{17,0x90,84,100}});
    render({{31,0x90,48,100},{31,0x90,72,100}});
    render({{0,0x90,72,100},{127,0x80,72,0}});
    render({{0,0xb0,123,0}});
    for(int i=0;i<4096 && plugin.activeVoices();++i)render();
    check(plugin.activeVoices()==0,"idle-resize test retires every release");
    for(int workers:{1,4,2,1,4}) {
        plugin.set(kEngineWorkerCountIndex,float(workers));
        check(waitFor([&] {
            render();return plugin.activeVoiceBanksForTest()==size_t(workers);
        }),"idle worker changes use the requested bank count after control-thread provisioning");
        render({{7,0x90,79,100},{200,0x80,79,0}});
        for(int i=0;i<4096 && plugin.activeVoices();++i)render();
        check(plugin.activeVoices()==0,"each worker transition finishes its detached phrase");
    }
    render({{0,0xb0,120,0}});render({{0,0x90,81,100}});
    check(plugin.previousRenderNotePitchForTest()==81.,"All Sound Off clears history on every bank");
}

void testFactoryHyperGlideBanks(double hostRate) {
    Instance instance(4);
    auto& plugin=instance.virion();
    instance.selectFactoryProgram(148);
    std::array<char,256> name{};
    instance.dispatch(effGetProgramName,0,0,name.data());
    check(std::string(name.data()).find("HyperLd QR")!=std::string::npos,
          "the regression selects original HyperLd QR");
    instance.start(hostRate,256,true);
    const auto render=[&](std::initializer_list<Midi> midi={}) {
        instance.process(256,midi);instance.waitForWorker();
    };
    for(int i=0;i<4;++i)render();
    const auto patch=plugin.audiblePatch();
    check(plugin.nativeOscillatorsReady() && plugin.getInt(kResourceStatusIndex)==0 &&
          patch.keyMode==virion::KeyMode::poly && patch.tiModulation.portamento==1 &&
          patch.arpeggiator.mode==virion::ArpMode::off,
          "HyperLd retains original resources, poly key mode and raw portamento one");
    const auto perBank=plugin.noteLimitPerBankForTest();
    check(plugin.activeVoiceBanksForTest()==4,"original HyperLd activates four selected workers");
    check(waitFor([&] {
        return instance.parameterDisplay(kPatchNoteLimitIndex)==
            "Usable notes "+std::to_string(perBank*4)+" / 64" &&
            instance.parameterDisplay(kVoiceLimitIndex)=="Voice limit 64";
    }),"HyperLd capacity labels describe the actual four-bank allocator");
    for(size_t i=0;i<perBank*4;++i)render({{0,0x90,static_cast<unsigned char>(48+i),100}});
    check(plugin.activeVoices()==perBank*4 &&
          plugin.engineThreadDiagnosticsForTest().requestsWithVoiceSteals==0,
          "HyperLd fills every bank without premature stealing");
    check(virion::samePatch(patch,plugin.audiblePatch()),"worker admission leaves the complete HyperLd patch unchanged");
    render({{0,0xb0,120,0}});
    check(plugin.activeVoices()==0,"All Sound Off clears all HyperLd workers");
    std::cout<<"PASS: HyperLd QR at "<<hostRate<<" Hz uses "<<perBank*4<<" / 64 notes\n";
}

void testUnpacedHost() {
    Instance instance,direct;
    instance.loadTone();
    direct.loadTone();
    direct.start(44100,maxFrames,false);
    instance.start(44100, maxFrames, true);
    check(instance.virion().engineThreadRequested(), "the offline host keeps the project setting");
    check(instance.effect->initialDelay==direct.effect->initialDelay,
          "the unpaced host adds no worker delay to synchronous playback");
    check(!instance.process(maxFrames, {{0, 0x90, 60, 100}}).silent(),
          "the unpaced host receives the rendered note in its first block");
}


void testSharedArpPhaserQ16() {
    using namespace virion;
    const auto tables=virion::test::phaserFixture();check(bool(tables),"authored Phaser table validates");
    Patch patch;patch.oscillator1=patch.oscillator2=Waveform::saw;
    patch.filter1Mode=patch.filter2Mode=FilterMode::bypass;patch.amplitude={0,0,1,.02};patch.gain=.1;
    patch.effects.expanded=true;patch.effects.ti2PhaserRawValid=true;
    patch.effects.ti2PhaserFrequencyRaw=14;patch.effects.ti2PhaserDepthRaw=32;
    patch.effects.ti2PhaserMixRaw=64;patch.effects.ti2PhaserFeedbackRaw=64;
    patch.effects.ti2PhaserSpreadRaw=64;patch.effects.ti2PhaserRateRaw=37;
    patch.tiModulation.enabled=true;auto& route=patch.tiModulation.slots[0];
    route.source=28;route.destinations[0]=105;route.amounts[0]=-24;
    auto direct=std::make_unique<Engine>(),primary=std::make_unique<Engine>();
    for(auto* e:{direct.get(),primary.get()}) {
        check(e->setTI2PhaserTables(&*tables)&&e->setPatch(patch),"native Arp105 worker patch binds");
        e->prepare(48000);
    }
    VirionVoiceWorkers workers(*primary);
    for(std::size_t i=1;i<workers.maxBanks;++i) {
        auto helper=primary->prepareVoiceBank(48000,false,false,false);
        check(helper&&helper->syncIdleVoiceBankFrom(*primary),"Arp105 worker helper copies its immutable resource");
        workers.addBank(std::move(helper));
    }
    workers.setCount(workers.maxBanks);direct->noteOn(60,100);workers.bank(1).noteOnInVoiceBank(60,100,1);
    Block expected,actual;bool heard=false;
    for(unsigned span=0;span<24;++span) {
        if(span==4||span==8||span==12||span==16||span==20) {
            if(span==4)patch.effects.ti2PhaserFrequencyRaw=35;
            if(span==8)patch.effects.ti2PhaserFrequencyRaw=71;
            if(span==12)patch.tiModulation.slots[0].destinations[0]=0;
            if(span==16)patch.tiModulation.slots[0].destinations[0]=105;
            if(span==20)patch.tiModulation.slots[0].source=24;
            check(direct->setPatch(patch),"held direct Arp105 base/route edit");
            for(std::size_t bank=0;bank<workers.count();++bank)
                check(workers.bank(bank).setPatch(patch),"held helper Arp105 base/route edit");
        }
        const std::size_t count=span%3==0?32:span%3==1?128:512;
        const double step=std::array<double,4>{{100.,31.5,0.,127.}}[span%4];
        for(std::size_t i=0;i<count;++i) {
            Stereo dry;direct->renderVoiceBank(&dry,1,nullptr,true,false,false,nullptr,step/127.);
            direct->renderEffectsBus(&dry,expected.left.data()+i,expected.right.data()+i,1);
        }
        workers.render(actual.left.data(),actual.right.data(),count,true,false,step/127.);
        check(std::equal(expected.left.begin(),expected.left.begin()+count,actual.left.begin())&&
              std::equal(expected.right.begin(),expected.right.begin()+count,actual.right.begin()),
              "actual VoiceWorkers preserve Arp105 Q16 words, clears and held UI base edits");
        heard|=!actual.silent();
    }
    check(heard,"Arp105 worker test contains nonzero native audio");
}

} // namespace

int main(int argc, char** argv) {
    if(argc==2 && std::strcmp(argv[1],"--arp-phaser-q16")==0) {
        testSharedArpPhaserQ16();
        std::cout<<"PASS: actual VoiceWorkers Arp105 Q16 shared frame, held edits and bypass\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--phaser-resource")==0) {
        testAlignedPlayback(48000,false,false,true);
        testAlignedPlayback(44100,true,true,true);
        std::cout<<"PASS: resource-backed Phaser has exact direct/worker audio at declared latency\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--unison-lfo")==0) {
        testAlignedPlayback(48000,false,true);
        testAlignedPlayback(44100,false,true);
        std::cout<<"PASS: independent Unison LFO phase has exact direct/worker audio at declared latency\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--poly-glide")==0) {
        testPolyphonicGlideBanks();
        std::cout<<"PASS: polyphonic glide uses selected render banks\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--factory-hyper-glide")==0) {
        testFactoryHyperGlideBanks(48000);
        testFactoryHyperGlideBanks(44100);
        return 0;
    }
    if (argc >= 2 && std::strcmp(argv[1], "--worker-placement") == 0) {
        check(argc == 2 || (argc == 3 && std::strcmp(argv[2], "mpc-xl") == 0),
              "optional worker placement topology is mpc-xl");
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        testWorkerPlacement(argc == 3);
#else
        std::cout << "SKIP: worker placement requires Linux ARM64 affinity support\n";
#endif
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--audio-engine-status")==0) {
        testStalledWorker();
        testCallbackOverrunHealth();
        testCallbackOverrunHealth(4);
        testHealthNotificationPriority();
        testHealthNotificationPriority(true);
        testCumulativeCallbackCount();
        testSettingsVoiceHealth(false);
        testSettingsVoiceHealth(true);
        std::cout<<"PASS: Audio Engine status distinguishes underruns and late callbacks from voice steals\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--matrix-arp-pcm")==0) {
        testMatrixArpAlignedPlayback(48000);
        testMatrixArpAlignedPlayback(44100);
        std::cout<<"PASS: Arp Matrix shares sample-accurate modulation across both voice banks\n";
        return 0;
    }
    if(argc==2 && (std::strcmp(argv[1],"--coupled-arp-banks")==0 ||
                  std::strcmp(argv[1],"--actual-coupled-arp-banks")==0)) {
        const bool actualResources = std::strcmp(argv[1], "--actual-coupled-arp-banks") == 0;
        for (double rate : {48000., 44100.}) {
            for (bool feedsScheduler : {true, false}) testCoupledArpPcm(rate, feedsScheduler);
            testCoupledArpCapacity(rate);
            if (actualResources) testFactoryAquarionCoupledArp(rate);
        }
        std::cout << "PASS: sample-aligned coupled Arp rendering and four-bank polyphony\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--factory-pheonix")==0) {
        testFactoryPheonixVoiceBudgets();
        std::cout<<"PASS: both Pheonix factory slots use the selected banks and steal only past the combined budget\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--dense-factory-banks")==0) {
        testDenseFactoryVoiceBanks(48000);
        testDenseFactoryVoiceBanks(44100);
        testDenseFactoryVoiceBanks(48000,false);
        std::cout<<"PASS: stock Kiss Me KS dense helper dispatch, capacity, and MIDI-split spans\n";
        return 0;
    }
    if(argc==2 && std::strcmp(argv[1],"--factory-kiss-me-release")==0) {
        for(double rate:{44100.,48000.})
            for(size_t workers:{1u,4u})testFactoryKissMeReleaseReuse(rate,workers);
        return 0;
    }
    if(argc==3 && std::strcmp(argv[1],"--factory-happy")==0) {
        check(std::strcmp(argv[2],"1")==0 || std::strcmp(argv[2],"4")==0,
              "HappyLd factory worker count is one or four");
        testFactoryHappyVoiceBudget(std::strcmp(argv[2],"4")==0?4:1);
        std::cout<<"PASS: actual HappyLd factory capacity and native voice-steal light\n";
        return 0;
    }
    if(argc==3 && std::strcmp(argv[1],"--factory-lifecycle")==0) {
        if(std::strcmp(argv[2],"normal")==0) {
            testFactoryMwaveVoiceBudget();
            std::cout<<"PASS: actual factory compact-host capacity with normal setup ordering\n";
            return 0;
        }
        MwaveHostLifecycle lifecycle=MwaveHostLifecycle::redundantHints;
        if(std::strcmp(argv[2],"changed-block")==0)lifecycle=MwaveHostLifecycle::changedBlock;
        else if(std::strcmp(argv[2],"late-restore")==0)lifecycle=MwaveHostLifecycle::lateProjectRestore;
        else if(std::strcmp(argv[2],"reentrant-iochanged")==0)lifecycle=MwaveHostLifecycle::reentrantIoChanged;
        else check(std::strcmp(argv[2],"redundant-hints")==0,
                   "factory lifecycle mode is redundant-hints, changed-block, late-restore or reentrant-iochanged");
        testFactoryMwaveHostLifecycle(lifecycle);
        std::cout<<"PASS: actual factory compact-host lifecycle and aggregate note capacity\n";
        return 0;
    }
    if (argc == 2 && std::strcmp(argv[1], "--unpaced-host") == 0) {
        testUnpacedHost();
        std::cout << "PASS: synchronous playback for the SDK's unpaced host test\n";
        return 0;
    }
    const bool requireNative = argc == 2 && std::strcmp(argv[1], "--actual-resources") == 0;
    check(argc == 1 || requireNative, "optional argument is --actual-resources");
    testAlignedPlayback(48000, requireNative);
    testAlignedPlayback(44100, requireNative);
    testAlignedPlayback(48000, requireNative, true);
    testAlignedPlayback(44100, requireNative, true);
    testMatrixArpAlignedPlayback(48000);
    testMatrixArpAlignedPlayback(44100);
    for (double rate : {48000., 44100.}) {
        for (bool feedsScheduler : {true, false}) testCoupledArpPcm(rate, feedsScheduler);
        testCoupledArpCapacity(rate);
        if (requireNative) testFactoryAquarionCoupledArp(rate);
    }
    testOneFrameCallbacks();
    testStalledWorker();
    testCallbackOverrunHealth();
    testCallbackOverrunHealth(4);
    testHealthNotificationPriority();
    testHealthNotificationPriority(true);
    testCumulativeCallbackCount();
    testExpiredBacklog();
    testAdaptiveDelayRecovery(false);
    testAdaptiveDelayRecovery(true);
    testAdaptiveBacklogKeepsNotes();
    testCallbackRescueDefersAllSoundOff();
    testSettingsVoiceHealth(false);
    testSettingsVoiceHealth(true);
    testParallelVoiceBanks(2);
    testParallelVoiceBanks(3);
    testParallelVoiceBanks(4);
    testWorkerVoiceBudget(1);
    testWorkerVoiceBudget(2);
    testWorkerVoiceBudget(3);
    testWorkerVoiceBudget(4);
    testWorkerVoiceBudget(4,false);
    testWorkerProjectMigration();
    testPolyphonicGlideBanks();
    testDisplayedCapacityWaitsForRender();
    if(requireNative) {
        testFactoryHyperGlideBanks(48000);
        testFactoryHyperGlideBanks(44100);
        testFactoryMwaveVoiceBudget();
        testFactoryMwaveSequentialPlayback(1);
        testFactoryMwaveSequentialPlayback(4);
        testFactoryMwaveLiveWorkerSelection();
        for(int workers:{2,4}) {
            testFactoryPacificSharedArp(48000,workers);
            testFactoryPacificSharedArp(44100,workers);
        }
        for(auto lifecycle:{MwaveHostLifecycle::redundantHints,MwaveHostLifecycle::changedBlock,
                           MwaveHostLifecycle::lateProjectRestore,MwaveHostLifecycle::reentrantIoChanged})
            testFactoryMwaveHostLifecycle(lifecycle);
        testFactoryHappyVoiceBudget(1);
        testFactoryHappyVoiceBudget(4);
        testFactoryPheonixVoiceBudgets();
        testDenseFactoryVoiceBanks(48000);
        testDenseFactoryVoiceBanks(44100);
        testDenseFactoryVoiceBanks(48000,false);
    }
    testAggregateVoiceStealPriority();
    testDefaultVoiceBudgetWithoutResume();
    testSparseTwoBankSpans();
    testShortFourBankSpans();
    testSharedDistortionPatchVolume();
    testSharedArpPhaserQ16();
    std::cout << "PASS: Virion single-instance worker capacity, note routing and project settings\n";
    std::cout << "PASS: Settings health detects delivery misses and voice steals, then clears on the visual worker\n";
    std::cout << "PASS: MPC Engine Thread latency, exact stereo PCM, lifecycle and bounded overflow recovery\n";
    return 0;
}
