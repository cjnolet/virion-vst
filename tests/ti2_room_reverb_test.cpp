#include "virion/ti2_room_reverb.hpp"
#include "virion/ti2_classic_reverb.hpp"
#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <vector>
namespace {
void check(bool value,const char* message){if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}

void feedbackPredelayContracts() {
    namespace room = virion::ti2::room;
    namespace original = virion::ti2::classic_reverb;
    std::mt19937 words(398352477u);
    const auto nextWord = [&] { return static_cast<int32_t>(words() & 0xffffffu) - 0x800000; };
    for (const unsigned raw : {0u, 55u, 96u, 127u}) {
        auto stream = std::make_unique<room::RoomStream>();
        auto ring = std::make_unique<original::Ring>();
        for (auto& word : ring->words) word = nextWord();
        stream->core.words = ring->words;
        stream->cursor = 12000;
        stream->inputHead = 13500;
        stream->time = stream->targetTime = 0x400000;
        stream->color = {0x300000, -0x100000, 0x500000};
        stream->feedbackWord = static_cast<int32_t>(raw << 16);
        stream->lastInput = nextWord();
        stream->lastOutput = nextWord();

        original::State expected;
        expected.cursorY64 = stream->cursor;
        expected.tapY75 = stream->inputHead;
        expected.common.currentY66 = stream->time;
        expected.common.stampY6F = 1;
        expected.common.modeX64 = -2;
        expected.common.feedbackY6A = stream->feedbackWord;
        expected.common.filter = {stream->color[0], stream->color[1], stream->color[2]};
        expected.common.history[0].input = stream->lastInput;
        expected.common.history[0].output = stream->lastOutput;

        std::array<int32_t, 32> input{};
        for (auto& word : input) word = nextWord();
        check(original::predelay(*ring, expected, 1024, input, 0x80000, nullptr),
              "original Feedback 1 predelay accepts the bounded fixture");
        for (const auto word : input) stream->ingress(word);
        check(stream->core.words == ring->words, "streaming Feedback 1 publishes the original ring words");
        check(stream->cursor == static_cast<int>(expected.cursorY64)
                  && stream->inputHead == static_cast<int>(expected.tapY75)
                  && stream->lastInput == expected.common.history[0].input
                  && stream->lastOutput == expected.common.history[0].output,
              "streaming Feedback 1 preserves original predelay cursor and filter history");
    }
}

void routedFeedbackRetainsHistory(const virion::ti2::EffectPresets& resources,
                                  const virion::ti2::FilterTables& filter,
                                  const virion::ti2::EnvelopeTables& envelopes) {
    auto routed = std::make_unique<virion::Effects>();
    auto fallback = std::make_unique<virion::Effects>();
    auto staticRoom = std::make_unique<virion::Effects>();
    virion::EffectsSettings settings;
    settings.eqEnabled = settings.distortionEnabled = settings.chorusEnabled = false;
    settings.characterEnabled = settings.filterBankEnabled = settings.phaserEnabled = settings.delayEnabled = false;
    settings.reverbEnabled = true;
    settings.reverbMode = 2;
    settings.reverbMix = 0.75;
    settings.reverbSize = 0.5;
    settings.reverbFeedback = 0.3;
    for (auto* effect : {routed.get(), fallback.get(), staticRoom.get()}) {
        effect->prepare(48000);
        effect->setTI2WaveShaperTables(filter);
        effect->setTI2SendCurve(&envelopes.sustain);
        effect->setSettings(settings, 120, true, true);
    }
    routed->setPresets(resources);
    staticRoom->setPresets(resources);
    staticRoom->setTILegacyModules(virion::Effects::tiLegacyModuleForMatrixDestination(111));
    const auto mask = virion::Effects::tiLegacyModuleForMatrixDestination(108);
    routed->setTILegacyModules(mask);
    fallback->setTILegacyModules(mask);

    std::array<double, 128> offsets{};
    bool heardStaticRoom = false;
    for (unsigned frame = 0; frame < 24000; ++frame) {
        if (frame == 8000 || frame == 16000) {
            offsets[108] = frame == 8000 ? 0.5 : 0.0;
            routed->setTIMatrixModulation(offsets);
            fallback->setTIMatrixModulation(offsets);
        }
        const double sample = frame < 12000 ? 0.12 * std::sin(0.037 * frame) : 0.0;
        const virion::Stereo input{sample, 0.7 * sample};
        const auto a = routed->process(input);
        const auto b = fallback->process(input);
        const auto room = staticRoom->process(input);
        check(a.left == b.left && a.right == b.right,
              "declared reverb modulation retains fallback history across zero crossings");
        if (frame < 8000) heardStaticRoom |= room.left != a.left || room.right != a.right;
    }
    check(heardStaticRoom, "Feedback 1 with only its free predelay route admits Room");
}

void verifyRoutedFreePredelay(const virion::ti2::EffectPresets& resources,
                              const virion::ti2::FilterTables& filter,
                              const virion::ti2::EnvelopeTables& envelopes) {
    auto routed = std::make_unique<virion::Effects>();
    auto explicitTime = std::make_unique<virion::Effects>();
    auto fixed = std::make_unique<virion::Effects>();
    virion::EffectsSettings settings;
    settings.expanded = false;
    settings.eqEnabled = settings.distortionEnabled = settings.chorusEnabled = false;
    settings.characterEnabled = settings.filterBankEnabled = settings.phaserEnabled = settings.delayEnabled = false;
    settings.reverbEnabled = true;
    settings.reverbMode = 2;
    settings.reverbType = 0;
    settings.reverbMix = 63. / 127.;
    settings.reverbSize = 16. / 127.;
    settings.reverbDamping = .95 / 127.;
    settings.reverbColor = (47. - 64.) / 64.;
    settings.reverbPredelayMs = 500. * 72. / 127.;
    settings.reverbSync = false;
    settings.reverbFeedback = .95 * (65. - 64.) / 64.;
    for (auto* effect : {routed.get(), explicitTime.get(), fixed.get()}) {
        effect->prepare(48000.);
        effect->setPresets(resources);
        effect->setTI2WaveShaperTables(filter);
        effect->setTI2SendCurve(&envelopes.sustain);
        effect->setSettings(settings, 120., true, true);
    }
    virion::ti2::room::Runtime targets;
    targets.setPresets(resources);
    targets.setFilterTables(filter);
    const auto lower = targets.target(0, 28, false, 1., 120.);
    const auto base = targets.target(0, 72, false, 1., 120.);
    const auto higher = targets.target(0, 90, false, 1., 120.);
    check(lower && base && higher && *lower < *base && *base < *higher,
          "Room 0 provides three distinct predelay coordinates");
    const auto predelayRoute = virion::Effects::tiLegacyModuleForMatrixDestination(111);
    routed->setTILegacyModules(predelayRoute);
    explicitTime->setTILegacyModules(predelayRoute);
    fixed->setTILegacyModules(predelayRoute);

    std::array<double, 128> offsets{};
    auto effective = settings;
    bool heardMove = false;
    allocation_probe::allocations = 0;
    allocation_probe::trackAllocations = true;
    for (unsigned frame = 0; frame < 48000; ++frame) {
        if (frame == 12000 || frame == 21000 || frame == 30000) {
            offsets[111] = (frame == 12000 ? -44. : frame == 21000 ? 18. : 0.) / 127.;
            routed->setTIMatrixModulation(offsets);
            effective.reverbPredelayMs = settings.reverbPredelayMs + 500. * offsets[111];
            explicitTime->setSettings(effective, 120., true, true);
        }
        const auto sample = frame < 30000 ? .12 * std::sin(.037 * frame) : 0.;
        const virion::Stereo input{sample, sample * .7};
        const auto output = routed->process(input);
        const auto expected = explicitTime->process(input);
        const auto fixedOutput = fixed->process(input);
        check(output.left == expected.left && output.right == expected.right,
              "routed predelay matches explicit time changes through the same Feedback 1 history");
        if (frame >= 12000) heardMove |= output.left != fixedOutput.left || output.right != fixedOutput.right;
    }
    allocation_probe::trackAllocations = false;
    check(heardMove, "the free predelay route changes the feedback return");
    check(allocation_probe::allocations == 0, "predelay modulation allocates nothing in the audio path");
}
}
int main(int argc,char**argv){
 using namespace virion::ti2;
 feedbackPredelayContracts();
 room::Runtime missing;
 check(!missing.available(),"missing resources remain unavailable");
 if(argc==1){std::cout<<"PASS missing room resource contract; actual-resource lifecycle requires effects/filter/envelope arguments\n";return 0;}
 check(argc==4,"supply private effects/filter/envelope resources");
 EffectPresets resources;FilterTables filter;EnvelopeTables envelopes;
 std::ifstream effectFile(argv[1]),filterFile(argv[2]),envelopeFile(argv[3]);
 check(loadEffectPresets(effectFile,resources)&&resources.hasRoomRuntime&&resources.hasRoomClock,"actual room runtime and clock resource");
 check(loadFilterTables(filterFile,filter)&&filter.hasFullVoiceSaturation,"actual V8 filter resource");
 check(loadEnvelopeTables(envelopeFile,envelopes),"actual envelope resource");
 routedFeedbackRetainsHistory(resources,filter,envelopes);
 verifyRoutedFreePredelay(resources,filter,envelopes);
 {
  std::ifstream file(argv[1]);std::string text((std::istreambuf_iterator<char>(file)),{});
  const auto start=text.find("geometry0");const auto line=text.find('\n',start)+1;const auto end=text.find('\n',line);
  std::istringstream words(text.substr(line,end-line));std::array<int32_t,43> geometry{};for(auto& w:geometry)words>>w;geometry[42]=-1;
  std::ostringstream invalid;for(const auto w:geometry)invalid<<w<<' ';
  text.replace(line,end-line,invalid.str());EffectPresets unchanged=resources;std::istringstream bad(text);std::string error;
  check(!loadEffectPresets(bad,unchanged,&error)&&!error.empty()&&unchanged.reverb[0].geometry==resources.reverb[0].geometry,"invalid room span rejected atomically");
 }
 auto runtime=std::make_unique<room::Runtime>();runtime->setPresets(resources);runtime->setFilterTables(filter);
 check(runtime->available(),"complete original resource admission");
 check(runtime->target(0,0,false,1,120)==0,"original Room 0 free-time word at raw 0");
 check(runtime->target(0,16,false,1,120)==1073742,"original Room 0 free-time word at raw 16");
 check(runtime->target(0,32,false,1,120)==2147484,"original Room 0 free-time word at raw 32");
 check(runtime->target(0,64,false,1,120)==4294968,"original Room 0 free-time word at raw 64");
 check(runtime->target(0,127,false,1,120)==6039552,"original Room 0 free-time word at raw 127");
 check(runtime->target(2,2,true,.125,120)==768000,"clock target matches original VerbPad part readback");
 check(runtime->target(2,68,false,1,80)==resources.reverb[2].geometry[42]*512,"free target matches original SkyObserve part readback");
 check(!runtime->target(2,2,true,.125,120.5),"unqualified fractional host-tempo path stays unavailable");
 constexpr unsigned frames=65537;
 std::vector<std::array<double,2>> baseline(frames);
 const auto weights=effectSendWeights(envelopes.sustain,1.,false);
 for(unsigned selected=0;selected<4;++selected){
  const auto time=runtime->target(selected,1,false,1,120);check(bool(time),"free original time available");
  runtime->configure(selected,119,23,45,*time);runtime->reset();
  for(unsigned i=0;i<frames;++i){const double signal=i<frames/2?.12*std::sin(.037*i):0.;baseline[i]=runtime->process({signal,.7*signal},weights);}
  runtime->reset();
  // Copy at an odd full-rate frame, including pending downsample input.
  const auto first=runtime->process({0.,0.},weights);check(first==baseline[0],"reset reproduces cold start");
  auto copied=std::make_unique<room::Runtime>(*runtime);
  auto independentlyEdited=std::make_unique<room::Runtime>(*runtime);
  independentlyEdited->configure((selected+1)%4,0,127,104,0);
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  for(unsigned i=1;i<frames;++i){const double signal=i<frames/2?.12*std::sin(.037*i):0.;const std::array<double,2> input{signal,.7*signal};const auto a=runtime->process(input,weights),b=copied->process(input,weights);(void)independentlyEdited->process(input,weights);
   check(a==baseline[i]&&b==baseline[i],"independent copy and reset retain exact pending input/ring histories");
   for(const auto v:a)check(std::isfinite(v)&&v>=-1.&&v<1.,"finite signed24 output through release tail");
  }
  allocation_probe::trackAllocations=false;check(allocation_probe::allocations==0,"no room audio-processing allocations");
 }
 for(const bool expanded:{false,true})for(unsigned selected=0;selected<4;++selected){
  virion::Effects effects;effects.prepare(48000);effects.setPresets(resources);effects.setTI2WaveShaperTables(filter);effects.setTI2SendCurve(&envelopes.sustain);
  virion::EffectsSettings settings;settings.expanded=expanded;settings.characterEnabled=settings.eqEnabled=settings.distortionEnabled=settings.filterBankEnabled=settings.chorusEnabled=settings.phaserEnabled=settings.delayEnabled=false;
  settings.reverbEnabled=true;settings.reverbMode=1;settings.reverbType=selected;settings.reverbMix=1.;settings.reverbSize=119./127.;settings.reverbDamping=.95*23./127.;settings.reverbColor=(45.-64.)/64.;settings.reverbPredelayMs=0;settings.reverbSync=false;
  effects.setSettings(settings,120,true,true);runtime->configure(selected,119,23,45,0);runtime->reset();
  double tail=0;
  for(unsigned i=0;i<48000;++i){
   if(i==8000){settings.reverbMix=0;effects.setSettings(settings,120,true,true);}
   const double signal=i<8000?.12*std::sin(.037*i):0.;const auto output=effects.process({signal,signal*.7});
   const auto expected=runtime->process({signal,signal*.7},effectSendWeights(envelopes.sustain,i<8000?1.:0.,false));
   check(output.left==expected[0]&&output.right==expected[1],"ordinary and expanded Room match the runtime; Mix zero retains the existing tail");
   if(i>8000)tail+=std::abs(output.left)+std::abs(output.right);
  }
  check(tail>0,"zero-Mix tail control is audible");
  settings.reverbEnabled=false;effects.setSettings(settings,120,true,true);
  check(effects.process({0.,0.}).left==0.,"explicit module bypass stops the room");
  settings.reverbEnabled=true;settings.reverbMix=1.;effects.setSettings(settings,120,true,true);
  check(effects.process({0.,0.}).left==0.,"explicit bypass does not resurrect a stale room tail");
 }
 std::cout<<"PASS actual-resource room clocks, reset, odd-frame deep copies, independent edits, tails and zero process allocations\n";
}
