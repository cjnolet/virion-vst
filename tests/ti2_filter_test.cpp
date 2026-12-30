#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <vector>
namespace {
void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
virion::ti2::FilterTables fixture(){
 virion::ti2::FilterTables t;for(auto& gain:t.gain)gain.fill(0x7fffff);
 t.hasAnalog=true;
 for(unsigned i=0;i<65;++i)t.exponential[i]=int32_t(std::min(8388607.0,std::round(std::exp2(double(i)/64-1)*8388608.0)));
 return t;
}
}
int main(){
 using namespace virion;const auto tables=fixture();
 check(ti2::assignedLfo2Cutoff1Offset(-5280670./8388608.,53)==-2186568 &&
       ti2::assignedLfo2Cutoff1Offset(-5280670./8388608.,16)==-660096 &&
       ti2::assignedLfo2Cutoff1Offset(-5280670./8388608.,-16)==660096,
       "assignable LFO 2 uses the observed signed cutoff offset");
 check(ti2::assignedLfo2Cutoff1Offset(-1.,63)==-4194304 &&
       ti2::assignedLfo2Cutoff1Offset(1.,63)==4193791 &&
       ti2::assignedLfo2Cutoff1Offset(-.00001,16)==-128 &&
       ti2::assignedLfo2Cutoff1Offset(1.,0)==0,
       "assignable LFO 2 expands its highest setting and floors signed products");
 const auto c=ti2::filterSection(tables,0,0,0x7fffff,ti2::FilterShape::lowpass);
 check(c==std::array<int32_t,5>{1048575,2097151,1048575,0,0},"synthetic table generates expected moving average");
 Filter filter;filter.configureTI2(ti2::filterCoefficients(tables,0,0,ti2::FilterShape::lowpass,false));
 const double first=filter.process(1),second=filter.process(0),third=filter.process(0);
 check(std::abs(first-.25)<2e-6 && std::abs(second-.5)<2e-6 && std::abs(third-.25)<2e-6,"audible adapter impulse response");
 check(filter.process(0)==0 && filter.process(.25,FilterMode::bypass)==.25,"finite impulse and exact bypass");
 Filter scaledHistory;
 scaledHistory.configureTI2({0,4194304,0,0,0,4194304,0,0,0,0});
 (void)scaledHistory.processWord(-12345,FilterMode::lowpass12);
 scaledHistory.rescaleRecoveredHistory(2.0);
 check(scaledHistory.processWord(0,FilterMode::lowpass12)==-24690,
       "a word-domain change carries the prior signed sample into the next output");
 (void)scaledHistory.processWord(0x600000,FilterMode::lowpass12);
 scaledHistory.rescaleRecoveredHistory(2.0);
 check(scaledHistory.processWord(0,FilterMode::lowpass12)==0x7fffff,
       "rescaled filter history stays within the signed 24-bit domain");
 std::ostringstream text;text<<"VirionFilterTables 1\nfeedback\n";
 for(auto v:tables.feedback)text<<v<<' ';
 text<<"\nfrequency\n";for(auto v:tables.frequency)text<<v<<' ';
 for(unsigned i=0;i<4;++i){text<<"\ngain"<<i<<'\n';for(auto v:tables.gain[i])text<<v<<' ';}
 std::istringstream resource(text.str());ti2::FilterTables loaded;std::string error;
 check(ti2::loadFilterTables(resource,loaded,&error)&&error.empty(),"resource loads");const auto saved=loaded;
 for(const auto& bad:{std::string("VirionFilterTables 2\n"),text.str()+"junk",text.str().substr(0,40)}){
  std::istringstream input(bad);check(!ti2::loadFilterTables(input,loaded,&error)&&!error.empty(),"malformed resource rejected");
  check(loaded.feedback==saved.feedback && loaded.gain==saved.gain,"failed load atomic");
 }
 Patch patch;patch.oscillator1=patch.oscillator2=Waveform::sine;patch.filter2Mode=FilterMode::bypass;patch.ti2Serial6=true;
 std::ostringstream preset;check(savePreset(preset,patch),"filter metadata saves");
 Patch copy;std::istringstream presetInput(preset.str());check(loadPreset(presetInput,copy)&&copy.ti2Serial6,"Serial 6 metadata round trips");
 auto aOwner=std::make_unique<Engine>(),bOwner=std::make_unique<Engine>();
 auto& a=*aOwner;auto& b=*bOwner;auto mutableTables=tables;
 check(a.setTI2FilterTables(mutableTables),"filter resource installs");mutableTables.feedback.fill(1);
 check(b.setTI2FilterTables(tables),"independent original resource installs");
 check(a.setPatch(patch)&&b.setPatch(patch),"filter patches configure");a.noteOn(69,100);b.noteOn(69,100);
 check(!a.setTI2FilterTables(tables),"resource replacement refused during notes");
 std::vector<float> al(8192),ar(8192),bl(8192),br(8192);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 a.render(al.data(),ar.data(),al.size());
 for(unsigned p=0;p<bl.size();){const auto n=std::min<std::size_t>(37,bl.size()-p);b.render(bl.data()+p,br.data()+p,n);p+=unsigned(n);}
 allocation_probe::trackAllocations=false;
 check(allocation_probe::allocations==0,"filter rendering allocates nothing");
 check(al==bl && ar==br,"resource ownership and host block independence");
 double energy=0;for(float v:al){check(std::isfinite(v),"finite filter audio");energy+=v*v;}check(energy>1,"filter drives audible engine");
 a.panic();a.prepare(44100);bool failed=false;try{a.prepare(96000);}catch(const std::invalid_argument&){failed=true;}
 check(failed&&a.sampleRate()==44100,"unsupported rate fails atomically");
 auto bad=tables;bad.frequency[0]=8388608;check(!a.setTI2FilterTables(bad),"API rejects invalid words");
 // Original clean JIT controls: at44.1k raw126=>7883, raw127=>7935.
 // Preserve the raw127 carrier before downward modulation, not just at lookup.
 Patch endpoint;endpoint.ti2ClassicFilters=true;endpoint.cutoffHz=endpoint.cutoff2Hz=20480;
 check(sanitized(endpoint,44100).cutoffHz==20480 && sanitized(endpoint,44100).cutoff2Hz==20480,"recovered cutoff endpoint survives sanitation");
 auto generic=endpoint;generic.ti2ClassicFilters=false;
 check(sanitized(generic,44100).cutoffHz==19845,"approximate filter retains its Nyquist guard");
 auto earlyOwner=std::make_unique<Engine>(44100),lateOwner=std::make_unique<Engine>(44100);
 auto& early=*earlyOwner;auto& late=*lateOwner;auto varying=tables;
 for(unsigned i=0;i<varying.frequency.size();++i)varying.frequency[i]=int32_t(i*10000);
 endpoint.filter2Mode=FilterMode::bypass;endpoint.oscillatorMix=0;endpoint.filterEnvelope={0,0,1,.1};endpoint.filter1EnvelopeOctaves=1;endpoint.filter1EnvelopePositive=false;
 check(early.setTI2FilterTables(varying)&&early.setPatch(endpoint),"resource-first endpoint configures");
 check(late.setPatch(endpoint)&&late.patch().cutoffHz==20480&&late.setTI2FilterTables(varying),"patch-first install preserves and refreshes recovered cutoff");
 early.render(al.data(),ar.data(),al.size());late.render(bl.data(),br.data(),bl.size());
 early.noteOn(69,100);late.noteOn(69,100);early.render(al.data(),ar.data(),al.size());late.render(bl.data(),br.data(),bl.size());
 check(al==bl && ar==br,"endpoint and downward modulation do not depend on resource-install order");
 auto fallbackOwner=std::make_unique<Engine>(44100),legacyOwner=std::make_unique<Engine>(44100);
 auto& fallback=*fallbackOwner;auto& legacy=*legacyOwner;generic=endpoint;generic.ti2ClassicFilters=false;generic.cutoffHz=generic.cutoff2Hz=19845;
 check(fallback.setPatch(endpoint)&&legacy.setPatch(generic),"missing resource keeps generic fallback");
 fallback.noteOn(69,100);legacy.noteOn(69,100);fallback.render(al.data(),ar.data(),al.size());legacy.render(bl.data(),br.data(),bl.size());
 check(al==bl && ar==br,"resource-free fallback retains legacy clamp before modulation");
 // Every analog tap is a distinct native response, not a lowpass alias.
 const auto analog=ti2::analogCoefficients(tables,6000,0,64);
 std::array<double,4> attack{};
 for(unsigned pole=0;pole<4;++pole){
  Filter f;f.configureAnalog(analog);const auto mode=FilterMode(unsigned(FilterMode::analog1)+pole);
  attack[pole]=f.process(.125,mode);
  for(unsigned i=0;i<512;++i)check(std::isfinite(f.process(0,mode)),"analog tail remains finite");
 }
 check(attack[0]>attack[1] && attack[1]>attack[2] && attack[2]>attack[3],"one/two/three/four pole taps produce distinct impulse attacks");
 auto missingOwner=std::make_unique<Engine>();auto& missing=*missingOwner;Patch analogPatch;analogPatch.filter1Mode=FilterMode::analog1;
 check(!missing.setPatch(analogPatch),"analog mode rejects missing coefficient resource without a lowpass substitution");
 auto allOwner=std::make_unique<Engine>();auto& all=*allOwner;check(all.setTI2FilterTables(tables),"analog resource installs");
 for(unsigned mode=0;mode<8;++mode){
  Patch v;v.oscillator1=v.oscillator2=Waveform::sine;
  constexpr FilterMode modes[]{FilterMode::lowpass12,FilterMode::highpass12,FilterMode::bandpass,FilterMode::notch,
   FilterMode::analog1,FilterMode::analog2,FilterMode::analog3,FilterMode::analog4};
  v.filter1Mode=modes[mode];v.filter2Mode=FilterMode::bypass;
  std::ostringstream doc;check(savePreset(doc,v),"all filter modes serialize");std::istringstream input(doc.str());Patch restored;
  check(loadPreset(input,restored)&&restored.filter1Mode==modes[mode],"all eight modes survive preset round trip");
  all.panic();check(all.setPatch(restored),"all eight modes configure");all.noteOn(69,100);
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;all.render(al.data(),ar.data(),al.size());allocation_probe::trackAllocations=false;
  check(allocation_probe::allocations==0,"all filter modes render without allocations");
  for(float sample:al)check(std::isfinite(sample),"all eight filter modes render finite audio");
 }
 // Authored synthetic mixer data verifies routing/resource plumbing without firmware tables.
 auto mixTables=tables;mixTables.hasParallelMix=true;
 for(unsigned i=0;i<9;++i)mixTables.balanceCurve[i]=int32_t(-8388608+2097152*int(i));
 mixTables.balanceCurve.back()=8388607;
 mixTables.parallelProfile={1048576,2097152,0,2097152,-1048576,0};
 check(ti2::filterBalanceCoordinate(mixTables,64<<16)==0,"balance center survives endpoint expansion");
 check(ti2::filterSignedOffset(31<<16)==-0x220000 && ti2::filterSignedOffset(64<<16)==0,
       "signed cutoff-link offset preserves the nonlinear center and raw 31 word");
 check(ti2::filterVelocityWord(40)==2642080 &&
       ti2::filterDepthVelocity(mixTables,64<<16,ti2::filterVelocityWord(40))==0x7f0000 &&
       ti2::filterDepthVelocity(mixTables,0,ti2::filterVelocityWord(40))==0x7f0000-2642080,
       "velocity depth uses the original neutral anchor and negative amount law");
 const auto centerWeights=ti2::parallelMixWeights(mixTables,64<<16);
 check(centerWeights==std::array<double,2>{.5,.5},"parallel mixer retains neutral calibration");
 const auto splitCenter=ti2::splitMixWeights(mixTables,64<<16);
 const auto splitLeft=ti2::splitMixWeights(mixTables,0);
 const auto splitRight=ti2::splitMixWeights(mixTables,127<<16);
 check(splitCenter[0]==splitCenter[1] && std::abs(splitCenter[0]-.707)<1e-6 &&
       splitLeft[0]>.999 && splitLeft[1]==0 && splitRight[0]<1e-6 && splitRight[1]>.999,
       "Split balance retains the recovered center and endpoint gains");
 check(ti2::serialResonance(1710,0x400000,1710,0x400000)==3407872 &&
       ti2::serialResonance(1710,0x200000,1710,0x400000)==3801088 &&
       ti2::serialResonance(1710,0x600000,1710,0x400000)==3014656,
       "coincident serial low-pass cutoffs damp Filter 2 in the recovered feedback coordinate");
 check(ti2::serialResonance(1710,0x400000,1838,0x400000)==0x400000,
       "the serial feedback correction ends at the original cutoff separation");
 {
  const auto renderSplit=[](const Patch& p,bool shared,unsigned blocks) {
   auto engine=std::make_unique<Engine>();
   check(engine->setSharedUnisonFilter(shared) && engine->setPatch(p),"Split patch configures");
   engine->prepare(48000);
   engine->noteOn(69,100);
   std::array<float,2048> left{},right{};
   allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
   for(unsigned frame=0;frame<left.size();frame+=blocks) {
    const auto count=std::min<std::size_t>(blocks,left.size()-frame);
    engine->render(left.data()+frame,right.data()+frame,count);
   }
   allocation_probe::trackAllocations=false;
   check(allocation_probe::allocations==0,"Split rendering allocates nothing");
   return std::make_pair(left,right);
  };
  const auto energy=[](const auto& channel) {
   double out=0;
   for(float sample:channel)out+=sample*sample;
   return out;
  };
  Patch split;
  split.filterRouting=FilterRouting::split;
  split.filter2Mode=FilterMode::lowpass12;
  split.oscillator1=split.oscillator2=Waveform::sine;
  split.oscillatorMix=0;
  split.cutoffHz=split.cutoff2Hz=16000;
  const auto first=renderSplit(split,false,256);
  check(energy(first.first)>energy(first.second) && energy(first.second)>0,"OSC1 Split output favors left");
  split.cutoff2Hz=40;
  check(first==renderSplit(split,false,37),"Filter 2 cutoff is independent of OSC1 across callback partitions");
  split.cutoffHz=40;
  check(first!=renderSplit(split,false,37),"Filter 1 cutoff changes the OSC1 Split output");
  split.oscillatorMix=1;
  split.cutoffHz=split.cutoff2Hz=16000;
  const auto second=renderSplit(split,false,256);
  check(energy(second.second)>energy(second.first) && energy(second.first)>0,"OSC2 Split output favors right");
  split.cutoffHz=40;
  check(second==renderSplit(split,false,37),"Filter 1 cutoff is independent of OSC2");
  split.cutoff2Hz=40;
  check(second!=renderSplit(split,false,37),"Filter 2 cutoff changes the OSC2 Split output");
  split.unison=UnisonCount::two;
  check(renderSplit(split,false,256)==renderSplit(split,true,37),"shared filter preference preserves Split lane histories");

  split.ti2OscillatorMix=true;
  split.ti2PitchControls=true;
  split.tiModulation.enabled=true;
  split.ti2PanRaw=64;
  split.ti2UnisonSpreadRaw=0;
  split.unisonStereoSpread=0.;
  split.unison=UnisonCount::one;
  split.filterBalance=.5;
  split.cutoffHz=split.cutoff2Hz=16000.;
  split.gain=.0625;
  split.tiModulation.slots[0]={3,{{60,0,0}},{{63,0,0}}};
  for(double rate:{44100.,48000.})for(unsigned source:{0u,1u}){
   split.oscillatorMix=double(source);
   auto live=std::make_unique<Engine>();
   check(live->setPatch(split),"TI Split live Spread patch configures");
   live->prepare(rate);
   live->noteOn(69,100);
   std::array<float,256> left{},right{};
   const auto settled=[&](double wheel){
    live->modWheel(wheel);
    for(unsigned block=0;block<64;++block)live->render(left.data(),right.data(),left.size());
   };
   settled(0.);
   check(left==right && energy(left)>1e-12,"live TI Split Spread starts at center");
   const auto& audible=source==0?left:right;
   const auto& quiet=source==0?right:left;
   const auto checkQuarter=[&](int depth,double scale,const char* message){
    split.tiModulation.slots[0].amounts[0]=int8_t(depth);
    check(live->setPatch(split),"live Split depth transition configures");
    constexpr auto wheel=32./127.;
    settled(wheel);
    constexpr double center=0x50c49c;
    // MIDI value32's recovered source word is $200000 (32/128), even
    // though the normalized convenience API receives 32/127.
    constexpr double matrixWheel=double(0x200000)/8388608.;
    const double offset=2.*matrixWheel*scale;
    const double expected=(1.-offset)/(1.+offset*(8388608.-center)/center);
    check(std::abs(std::sqrt(energy(quiet)/energy(audible))-expected)<1e-5,message);
   };
   checkQuarter(62,62./64.,"TI Split ordinary wheel depth keeps the signed /64 scale");
   checkQuarter(63,1.,"TI Split maximum wheel depth reaches the full measured quarter-wheel response");
   settled(1.);
   check(energy(audible)>1e-12 && energy(quiet)<1e-14,
         "live TI Split Spread pushes the held source to its pan endpoint");
   settled(0.);
   check(left==right && energy(left)>1e-12,"live TI Split Spread returns to center");
  }
 }
 auto routedAOwner=std::make_unique<Engine>(),routedBOwner=std::make_unique<Engine>(),legacyMixOwner=std::make_unique<Engine>();
 auto& routedA=*routedAOwner;auto& routedB=*routedBOwner;auto& legacyMix=*legacyMixOwner;
 check(routedA.setTI2FilterTables(mixTables)&&routedB.setTI2FilterTables(mixTables)&&
       legacyMix.setTI2FilterTables(tables),"private V3 mix resources install independently");
 Patch parallel;parallel.oscillator1=parallel.oscillator2=Waveform::sine;
 parallel.filterRouting=FilterRouting::parallel;parallel.filterBalance=0;parallel.ti2ParallelMix=true;
 std::ostringstream mixedPreset;check(savePreset(mixedPreset,parallel),"parallel metadata saves");
 std::istringstream mixedInput(mixedPreset.str());Patch restoredMix;
 check(loadPreset(mixedInput,restoredMix)&&restoredMix.ti2ParallelMix,"parallel metadata round trip");
 check(routedA.setPatch(restoredMix)&&routedB.setPatch(restoredMix)&&legacyMix.setPatch(restoredMix),"scoped mixer patches configure");
 routedA.noteOn(69,100);routedB.noteOn(69,100);legacyMix.noteOn(69,100);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 routedA.render(al.data(),ar.data(),al.size());
 for(unsigned i=0;i<bl.size();){const auto n=std::min<std::size_t>(37,bl.size()-i);routedB.render(bl.data()+i,br.data()+i,n);i+=unsigned(n);}
 allocation_probe::trackAllocations=false;
 check(allocation_probe::allocations==0&&al==bl&&ar==br,"recovered mixer is allocation-free and block independent");
 legacyMix.render(bl.data(),br.data(),bl.size());check(al!=bl,"recovered parallel controls change audible output");
 mixTables.parallelProfile.fill(0);routedA.panic();
 check(!routedA.setTI2FilterTables(mixTables),"degenerate mixer normalization is rejected");
 // V3 parsing preserves older resource versions and rejects truncated new sections atomically.
 std::string v3=text.str();v3.replace(0,std::string("VirionFilterTables 1").size(),"VirionFilterTables 3");
 std::ostringstream suffix;
 suffix<<"\nanalogResonance\n";for(auto v:tables.analogResonance)suffix<<v<<' ';
 suffix<<"\nanalogWarp\n";for(auto v:tables.analogWarp)suffix<<v<<' ';
 suffix<<"\nexponential\n";for(auto v:tables.exponential)suffix<<v<<' ';
 suffix<<"\nbalanceCurve\n";for(auto v:mixTables.balanceCurve)suffix<<v<<' ';
 suffix<<"\nparallelProfile\n";for(int v:{1048576,2097152,0,2097152,-1048576,0})suffix<<v<<' ';
 v3+=suffix.str();std::istringstream v3Input(v3);
 check(ti2::loadFilterTables(v3Input,loaded)&&loaded.hasAnalog&&loaded.hasParallelMix,"V3 resource parses");

 // Serial6 Rectifier only opens the typed backend when the independently
 // measured 48 kHz coefficients are available, without altering stored
 // legacy provenance. Block partitioning must preserve its lane history.
 {
  Patch rectifier;
  rectifier.tiModulation.enabled=true;
  rectifier.ti2OscillatorMix=true;
  rectifier.ti2ClassicFilters=false;
  rectifier.ti2Serial6=true;
  rectifier.filterRouting=FilterRouting::serial6;
  rectifier.filterSaturation=7;
  rectifier.oscillator1=Waveform::saw;
  rectifier.oscillatorMix=0.;
  rectifier.oscillatorSectionGain=95./64.;
  rectifier.filter1Mode=FilterMode::lowpass24;
  rectifier.filter2Mode=FilterMode::lowpass12;
  rectifier.filterBalance=0.;
  rectifier.cutoffHz=6000.;
  rectifier.cutoff2Hz=3000.;
  const auto capture=[&](double rate,const ti2::FilterTables* bank,unsigned block,bool shouldRecover) {
   auto engine=std::make_unique<Engine>(rate);
   check(!bank || engine->setTI2FilterTables(*bank),"Serial6 resource accepted");
   check(engine->setPatch(rectifier),"Serial6 Rectifier patch accepted");
   check(!engine->patch().ti2ClassicFilters,"Serial6 runtime selection retains serialized filter marker");
   Filter probe;
   check(engine->configureStaticFilter(probe,engine->patch(),0,rate)==shouldRecover,
         "Serial6 Rectifier has explicit resource and sample-rate conditions");
   engine->prepare(rate);
   engine->noteOn(60,100);
   std::array<std::array<float,2048>,2> audio{};
   allocation_probe::allocations=0;
   allocation_probe::trackAllocations=true;
   for(unsigned i=0;i<audio[0].size();i+=block) {
    const auto count=std::min<std::size_t>(block,audio[0].size()-i);
    engine->render(audio[0].data()+i,audio[1].data()+i,count);
   }
   allocation_probe::trackAllocations=false;
   check(allocation_probe::allocations==0,"Serial6 Rectifier playback allocates nothing");
   return audio;
  };
  check(capture(48000,&loaded,256,true)==capture(48000,&loaded,37,true),
        "Serial6 Rectifier state is block invariant");
  check(capture(44100,&loaded,37,false)==capture(44100,nullptr,37,false),
        "Serial6 Rectifier uses the exact resource-free PCM at unqualified rates");
  check(capture(48000,&loaded,37,true)!=capture(48000,nullptr,37,false),
        "Serial6 Rectifier has a positive audible resource contrast");
 }
 const auto intact=loaded.parallelProfile;std::istringstream brokenV3(v3.substr(0,v3.size()-8));
 check(!ti2::loadFilterTables(brokenV3,loaded)&&loaded.parallelProfile==intact,"truncated V3 mixer data fails atomically");

 // Synthetic Hard resource verifies both the coefficient gain and saturating
 // voice path without distributing an extracted firmware table.
 std::string v4=v3;v4.replace(0,std::string("VirionFilterTables 3").size(),"VirionFilterTables 4");
 std::ostringstream hard;
 hard<<"\nhardInputGain\n";for(int i=0;i<9;++i)hard<<1048576+262144*i<<' ';
 hard<<"\nhardOutputGain\n";for(int i=0;i<9;++i)hard<<8388607-131072*i<<' ';
 hard<<"\nhardCurve\n";for(int i=-256;i<=257;++i)hard<<131072*std::clamp(i,-4,4)<<' ';
 v4+=hard.str();std::istringstream hardInput(v4);
 check(ti2::loadFilterTables(hardInput,loaded)&&loaded.hasHardVoiceSaturation,"Hard V4 resource parses");
 check(ti2::hardVoiceSaturationDrive(loaded,0).pre==1048576 &&
       ti2::hardVoiceSaturationDrive(loaded,64).pre==1048576 &&
       ti2::hardVoiceSaturationDrive(loaded,68).pre==1179648 &&
       ti2::hardVoiceSaturationDrive(loaded,127).pre==3112960,"Hard drive control holds below unity and interpolates above");
 check(ti2::hardVoiceSaturation(loaded,-8388608,4194304)==-262144 &&
       ti2::hardVoiceSaturation(loaded,0,4194304)==0 &&
       ti2::hardVoiceSaturation(loaded,16384,4194304)==32768 &&
       ti2::hardVoiceSaturation(loaded,8388607,4194304)==262144,"Hard lookup preserves signed endpoints and interpolation");
 auto hardPatch=Patch{};
 hardPatch.tiModulation.enabled=true;
 hardPatch.ti2ClassicFilters=false; // Legacy imported Hard metadata.
 hardPatch.filterSaturation=4;
 hardPatch.oscillator1=hardPatch.oscillator2=Waveform::sine;
 hardPatch.filter1Mode=hardPatch.filter2Mode=FilterMode::lowpass12;
 hardPatch.cutoffHz=3000;hardPatch.cutoff2Hz=6000;
 hardPatch.filterBalance=0;
 hardPatch.unison=UnisonCount::two;
 a.panic();b.panic();a.prepare(48000);b.prepare(48000);
 check(a.setTI2FilterTables(loaded)&&b.setTI2FilterTables(loaded),"Hard resource installs in both engines");
 check(b.setSharedUnisonFilter(true),"Hard test requests shared filtering on one engine");
 check(a.setPatch(hardPatch)&&b.setPatch(hardPatch),"imported Hard activates in the serial backend");
 a.noteOn(69,100);b.noteOn(69,100);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 a.render(al.data(),ar.data(),al.size());
 for(unsigned i=0;i<bl.size();){const auto n=std::min<std::size_t>(37,bl.size()-i);b.render(bl.data()+i,br.data()+i,n);i+=unsigned(n);}
 allocation_probe::trackAllocations=false;
 check(al==bl&&ar==br&&allocation_probe::allocations==0,"Hard stays per lane, block independent and allocation free");
 b.panic();check(b.setSharedUnisonFilter(false)&&b.setTI2FilterTables(tables)&&b.setPatch(hardPatch),"V1–V3 keep the former Hard fallback");
 b.noteOn(69,100);b.render(bl.data(),br.data(),bl.size());
 check(al!=bl,"Hard selector affects audio with V4 installed");
 std::string v5=v4;
 v5.replace(0,std::string("VirionFilterTables 4").size(),"VirionFilterTables 5");
 std::ostringstream shaper;
 shaper<<"\nshaperOutputGain\n";
 for(int i=0;i<9;++i)shaper<<8388607-262144*i<<' ';
 shaper<<"\nshaperCurve\n";
 for(int i=-64;i<=65;++i)shaper<<131072*std::clamp(i,-4,4)<<' ';
 v5+=shaper.str();
 const auto v4Tables=loaded;
 std::istringstream shaperInput(v5);
 check(ti2::loadFilterTables(shaperInput,loaded)&&loaded.hasParallelShaper,"Shaper V5 resource parses");
 const auto intactShaper=loaded.shaperCurve;
 std::istringstream brokenV5(v5.substr(0,v5.size()-8));
 check(!ti2::loadFilterTables(brokenV5,loaded)&&loaded.shaperCurve==intactShaper,
       "truncated V5 shaper resource fails atomically");
 check(ti2::shaperVoiceSaturation(loaded,-2048,4194304)==-65536 &&
       ti2::shaperVoiceSaturation(loaded,2048,4194304)==65536 &&
       ti2::shaperVoiceSaturation(loaded,2048+262144,4194304)==65536,
       "Shaper uses a signed, wrapping 24-bit interpolation coordinate");

 auto shaperPatch=hardPatch;
 shaperPatch.filterSaturation=6;
 shaperPatch.filterRouting=FilterRouting::parallel;
 shaperPatch.ti2OscillatorMix=true;
 shaperPatch.ti2ParallelMix=true;
 for(double rate:{44100.,48000.}) {
  a.panic();b.panic();a.prepare(rate);b.prepare(rate);
  check(a.setTI2FilterTables(loaded)&&b.setTI2FilterTables(v4Tables),"V5 and V4 coexist at both native rates");
  Filter firstShaper,firstLegacy,secondShaper,secondLegacy;
  check(a.configureStaticFilter(firstShaper,shaperPatch,0,rate)&&
        !b.configureStaticFilter(firstLegacy,shaperPatch,0,rate),"Shaper extends only the supported F1 backend");
  check(a.configureStaticFilter(secondShaper,shaperPatch,1,rate)&&
        b.configureStaticFilter(secondLegacy,shaperPatch,1,rate),"both resources retain independent F2");
  for(int frame=0;frame<32;++frame) {
   const auto signal=frame==0?.5:0.;
   check(secondShaper.process(signal)==secondLegacy.process(signal),"F2 impulse is independent of Shaper resource");
  }
  check(a.setPatch(shaperPatch)&&b.setPatch(shaperPatch),"both resources accept the same imported patch");
  a.noteOn(69,100);b.noteOn(69,100);
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  a.render(al.data(),ar.data(),al.size());b.render(bl.data(),br.data(),bl.size());
  allocation_probe::trackAllocations=false;
  check(allocation_probe::allocations==0&&al!=bl,"parallel Shaper processes F1 without allocations");
 }
 const auto v5Tables=loaded;
 check(!v5Tables.hasSerialDigital, "V5 keeps the Digital fallback");
 std::string v6=v5;
 v6.replace(0,std::string("VirionFilterTables 5").size(),"VirionFilterTables 6");
 // The nodes need to be positive without being monotonic.
 v6+="\ndigitalOutputGain\n2097152 2097152 1966080 2097152 1966080 1835008 1835008 1703936 1703936\n";
 std::istringstream digitalInput(v6);
 check(ti2::loadFilterTables(digitalInput,loaded)&&loaded.hasSerialDigital&&loaded.hasParallelShaper,
       "V6 installs Digital and retains Shaper");
 const auto digitalNodes=loaded.digitalOutputGain;
 std::istringstream truncatedV6(v6.substr(0,v6.size()-12));
 check(!ti2::loadFilterTables(truncatedV6,loaded)&&loaded.digitalOutputGain==digitalNodes,
       "incomplete Digital resource load is atomic");
 const ti2::HardVoiceSaturationDrive digitalDrive{131072,2097152};
 check(ti2::digitalVoiceSaturation(-131072,digitalDrive)==-2097152 &&
       ti2::digitalVoiceSaturation(131072,digitalDrive)==2097152 &&
       ti2::digitalVoiceSaturation(-524288,digitalDrive)==-8388608 &&
       ti2::digitalVoiceSaturation(524288,digitalDrive)==8388607,
       "Digital preserves signed expansion and clips at asymmetric hardware endpoints");
 auto digitalPatch=hardPatch;
 digitalPatch.filterSaturation=5;
 auto invalidDigital=loaded;
 invalidDigital.digitalOutputGain[4]=0;
 a.panic();
 check(!a.setTI2FilterTables(invalidDigital),"Digital rejects an invalid gain without replacing tables");
 for(double rate:{44100.,48000.}) {
  for(auto routing:{FilterRouting::serial,FilterRouting::serial6,FilterRouting::parallel}) {
   digitalPatch.filterRouting=routing;
   digitalPatch.filter1Mode=routing==FilterRouting::serial6?FilterMode::lowpass24:FilterMode::lowpass12;
   a.panic();b.panic();a.prepare(rate);b.prepare(rate);
   check(a.setTI2FilterTables(loaded)&&b.setTI2FilterTables(v5Tables),"Digital and V5 resources coexist");
   check(a.setPatch(digitalPatch)&&b.setPatch(digitalPatch),"both resources accept an imported Digital patch");
   a.noteOn(69,100);b.noteOn(69,100);
   allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
   a.render(al.data(),ar.data(),al.size());
   b.render(bl.data(),br.data(),bl.size());
   allocation_probe::trackAllocations=false;
   const bool equal=al==bl&&ar==br;
   check(allocation_probe::allocations==0 && equal==(routing==FilterRouting::parallel),
         "Digital is allocation-free and changes only the serial paths");
  }
 }
 auto v7=v6;
 v7.replace(0,std::string("VirionFilterTables 6").size(),"VirionFilterTables 7");
 std::ostringstream soft;
 soft<<"\nsoftOutputGain\n";
 for(int i=0;i<9;++i)soft<<4194304-262144*i<<' ';
 soft<<"\nsoftCurve\n";
 for(int i=-256;i<=257;++i)soft<<8192*i<<' ';
 v7+=soft.str();
 const auto v6Tables=loaded;
 std::istringstream softInput(v7);
 check(ti2::loadFilterTables(softInput,loaded)&&loaded.hasSerialSoft&&!v6Tables.hasSerialSoft,
       "V7 adds Soft and retains earlier resources");
 const auto softNodes=loaded.softerOutputGain[1];
 std::istringstream truncatedV7(v7.substr(0,v7.size()-10));
 check(!ti2::loadFilterTables(truncatedV7,loaded)&&loaded.softerOutputGain[1]==softNodes,
       "incomplete Soft resource load is atomic");
 a.panic();
 check(a.setTI2FilterTables(loaded),"valid Soft tables install");
 auto invalidSoft=loaded;
 invalidSoft.softerOutputGain[1][4]=0;
 check(!a.setTI2FilterTables(invalidSoft),"Soft rejects nonpositive output gain");
 invalidSoft=loaded;
 invalidSoft.softerCurve[1][256]=1;
 check(!a.setTI2FilterTables(invalidSoft),"Soft rejects a transfer that offsets silence");
 // A complete resource uses synthetic curves and coefficient maps. These
 // tests verify routing and state with no dependency on original resources.
 std::string v8=v6;
 v8.replace(0,std::string("VirionFilterTables 6").size(),"VirionFilterTables 8");
 std::ostringstream full;
 for(const auto* name:{"light","soft","middle"}) {
  full<<'\n'<<name<<"OutputGain\n";
  for(unsigned i=0;i<9;++i)full<<4194304-131072*i<<' ';
  full<<'\n'<<name<<"Curve\n";
  for(int i=-256;i<=257;++i)full<<131072*std::clamp(i,-5,5)<<' ';
 }
 full<<"\nvoiceSaturationBitGain\n";
 for(unsigned i=0;i<9;++i)full<<131072-1024*i<<' ';
 full<<"\nvoiceSaturationRate\n";
 for(unsigned i=0;i<23;++i)full<<65536+65536*i<<' ';
 full<<"\nvoiceSaturationFilter\n";
 for(unsigned i=0;i<32;++i)full<<4194304-32768*i<<' '<<131072+32768*i<<' ';
 full<<"\nvoiceSaturationRateCompensation\n4096000 -26908 4458231 69238\n";
 v8+=full.str();
 auto preview=v8;
 preview[preview.find('\n')-1]='7';
 std::istringstream previewInput(preview);
 check(ti2::loadFilterTables(previewInput,loaded)&&loaded.hasFullVoiceSaturation,
       "private full V7 preview remains readable");
 auto mislabelled=v7;
 mislabelled[mislabelled.find('\n')-1]='8';
 std::istringstream mislabelledInput(mislabelled);
 check(!ti2::loadFilterTables(mislabelledInput,loaded)&&loaded.hasFullVoiceSaturation,
       "V8 cannot omit the additional saturation sections");
 std::istringstream fullInput(v8);
 check(ti2::loadFilterTables(fullInput,loaded)&&loaded.hasFullVoiceSaturation&&loaded.hasSerialDigital,
       "V8 complete saturation resource parses");
 const auto bitNodes=loaded.voiceSaturationBitGain;
 std::istringstream truncatedV8(v8.substr(0,v8.find("voiceSaturationRateCompensation")+15));
 check(!ti2::loadFilterTables(truncatedV8,loaded)&&loaded.hasFullVoiceSaturation&&loaded.voiceSaturationBitGain==bitNodes,
       "truncated V8 rejects without modifying the previous resource");
 auto invalidV8=loaded;
 invalidV8.voiceSaturationBitGain.back()=0;
 a.panic();
 check(a.setTI2FilterTables(loaded)&&!a.setTI2FilterTables(invalidV8),"V8 rejects zero Bit Reducer table nodes");
 invalidV8=loaded;
 invalidV8.voiceSaturationRate.front()=-1;
 check(!a.setTI2FilterTables(invalidV8),"V8 rejects negative Rate Reducer table nodes");
 invalidV8=loaded;
 invalidV8.voiceSaturationRateCompensation[0]=0;
 check(!a.setTI2FilterTables(invalidV8),"V8 rejects a zero Rate Reducer multiplier");
 std::vector<float> offLeft(2048),offRight(2048),modeLeft(2048),modeRight(2048),
                    chunkLeft(2048),chunkRight(2048);
 const auto record=[](Engine& engine,auto& left,auto& right,size_t block) {
  for(size_t frame=0;frame<left.size();frame+=block) {
   const auto frames=std::min(block,left.size()-frame);
   engine.render(left.data()+frame,right.data()+frame,frames);
  }
 };
 const auto finite=[](const auto& samples) {
  return std::all_of(samples.begin(),samples.end(),[](float sample){return std::isfinite(sample);});
 };
 auto saturationPatch=hardPatch;
 saturationPatch.ti2ClassicFilters=true;
 saturationPatch.ti2OscillatorMix=true;
 saturationPatch.ti2ParallelMix=true;
 saturationPatch.oscillator2=Waveform::triangle;
 saturationPatch.oscillatorMix=.42;
 saturationPatch.oscillatorSectionGain=1.4;
 saturationPatch.subLevel=saturationPatch.noiseLevel=saturationPatch.ringModLevel=0;
 saturationPatch.oscillator3Level=0;
 for(double rate:{44100.,48000.}) {
  for(auto routing:{FilterRouting::serial,FilterRouting::serial6,FilterRouting::parallel,FilterRouting::split}) {
   saturationPatch.filterRouting=routing;
   saturationPatch.ti2Serial6=routing==FilterRouting::serial6;
   saturationPatch.filter1Mode=saturationPatch.ti2Serial6?FilterMode::lowpass24:FilterMode::lowpass12;
   saturationPatch.filterSaturation=0;
   saturationPatch.filterBalance=0;
   a.panic();b.panic();a.prepare(rate);b.prepare(rate);
   check(a.setTI2FilterTables(loaded)&&b.setTI2FilterTables(loaded)&&a.setPatch(saturationPatch),
         "V8 installs for every route and native rate");
   a.prepare(rate);
   a.noteOn(69,100);
   record(a,offLeft,offRight,offLeft.size());
   check(std::any_of(offLeft.begin(),offLeft.end(),[](float sample){return sample!=0;}),
         "V8 Off control is audible");
   for(unsigned mode=1;mode<=14;++mode) {
    saturationPatch.filterSaturation=uint8_t(mode);
    a.panic();b.panic();
    check(a.setPatch(saturationPatch)&&b.setPatch(saturationPatch),"V8 accepts every saturation selector");
    a.prepare(rate);b.prepare(rate);
    a.noteOn(69,100);b.noteOn(69,100);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    record(a,modeLeft,modeRight,modeLeft.size());
    record(b,chunkLeft,chunkRight,37);
    allocation_probe::trackAllocations=false;
    if(modeLeft==offLeft && modeRight==offRight)
     std::cerr<<"V8 unexpectedly matched Off at selector "<<mode<<", route "<<int(routing)<<", rate "<<rate<<'\n';
    check(modeLeft!=offLeft || modeRight!=offRight,"every selector is audible on Filter 1");
    check(modeLeft==chunkLeft&&modeRight==chunkRight&&finite(modeLeft)&&finite(modeRight)&&
          allocation_probe::allocations==0,"saturation renders finite, block independent and allocation free");
   }
   if(routing!=FilterRouting::parallel && routing!=FilterRouting::split)continue;
   // At the F2 endpoint the F1 effect can change while notes are held. The
   // independent F2 branch should keep its original audio and filter history.
   saturationPatch.unison=UnisonCount::one;
   saturationPatch.filterBalance=1;
   saturationPatch.filterSaturation=0;
   if(routing==FilterRouting::split)saturationPatch.oscillatorMix=1;
   a.panic();b.panic();
   check(a.setPatch(saturationPatch)&&b.setPatch(saturationPatch),"independent Filter 2 configures");
   a.prepare(rate);b.prepare(rate);
   a.noteOn(69,100);b.noteOn(69,100);
   record(a,modeLeft,modeRight,37);
   record(b,chunkLeft,chunkRight,37);
   check(modeLeft==chunkLeft && modeRight==chunkRight,"independent Filter 2 warms identically");
   for(unsigned mode=1;mode<=14;++mode) {
    saturationPatch.filterSaturation=uint8_t(mode);
    check(a.setPatch(saturationPatch),"active F1 saturation changes independently of F2");
    record(a,modeLeft,modeRight,37);
    record(b,chunkLeft,chunkRight,37);
    if(modeLeft!=chunkLeft || modeRight!=chunkRight)
     std::cerr<<"V8 changed F2 at selector "<<mode<<", route "<<int(routing)<<", rate "<<rate<<'\n';
    check(modeLeft==chunkLeft&&modeRight==chunkRight,"held independent F2 stays exact through F1 mode changes");
   }
   saturationPatch.unison=UnisonCount::two;
   saturationPatch.oscillatorMix=.42;
  }
 }
 auto nativeSaturation=saturationPatch;
 nativeSaturation.tiModulation.enabled=false;
 nativeSaturation.ti2OscillatorMix=false;
 nativeSaturation.ti2ParallelMix=false;
 nativeSaturation.filterRouting=FilterRouting::serial;
 nativeSaturation.filterBalance=0;
 nativeSaturation.filterSaturation=0;
 a.panic();b.panic();
 check(a.setPatch(nativeSaturation),"native-authored Off control configures");
 nativeSaturation.filterSaturation=8;
 check(b.setPatch(nativeSaturation)&&!b.patch().tiModulation.enabled,
       "native Bit Reducer configures without enabling TI modulation");
 a.prepare(48000);b.prepare(48000);
 a.noteOn(69,100);b.noteOn(69,100);
 record(a,offLeft,offRight,37);
 record(b,modeLeft,modeRight,37);
 check(modeLeft!=offLeft || modeRight!=offRight,"native-authored Bit Reducer is audible with V8");
 nativeSaturation.ti2ClassicFilters=false;
 nativeSaturation.cutoffHz=nativeSaturation.cutoff2Hz=20480;
 a.panic();a.prepare(44100);
 check(a.setPatch(nativeSaturation)&&a.patch().cutoffHz==20480&&a.patch().cutoff2Hz==20480,
       "V8 Serial preserves both recovered cutoff endpoints when the patch is applied at 44.1 kHz");
 a.prepare(44100);
 check(a.patch().cutoffHz==20480&&a.patch().cutoff2Hz==20480,
       "V8 Serial preserves both recovered cutoff endpoints when the engine is prepared again");
 b.panic();b.prepare(48000);
 check(b.setPatch(nativeSaturation),"V8 Serial endpoint patch configures before a rate change");
 b.prepare(44100);
 check(b.patch().cutoffHz==20480&&b.patch().cutoff2Hz==20480,
       "V8 Serial preserves both recovered cutoff endpoints across the 48 to 44.1 kHz rate change");

 nativeSaturation.filterRouting=FilterRouting::parallel;
 nativeSaturation.filterBalance=1;
 nativeSaturation.unison=UnisonCount::one;
 check(a.setPatch(nativeSaturation)&&a.patch().cutoffHz==20480&&a.patch().cutoff2Hz==19845,
       "V8 Parallel preserves the recovered F1 endpoint and the generic F2 cutoff limit");
 nativeSaturation.cutoffHz=3000;
 nativeSaturation.cutoff2Hz=6000;
 nativeSaturation.filterSaturation=0;
 for(double rate:{44100.,48000.}) {
  a.panic();b.panic();a.prepare(rate);b.prepare(rate);
  check(a.setPatch(nativeSaturation)&&b.setPatch(nativeSaturation),"unmarked Parallel control patches configure");
  a.prepare(rate);b.prepare(rate);
  a.noteOn(69,100);b.noteOn(69,100);
  record(a,offLeft,offRight,37);
  record(b,chunkLeft,chunkRight,37);
  check(offLeft==chunkLeft&&offRight==chunkRight&&
        std::any_of(offLeft.begin(),offLeft.end(),[](float sample){return sample!=0;}),
        "unmarked Parallel F2 endpoint is audible and warms identically");
  for(unsigned mode:{8u,14u,0u}) {
   auto edited=nativeSaturation;
   edited.filterSaturation=uint8_t(mode);
   check(a.setPatch(edited),"native Parallel saturation toggles on a held note");
   record(a,modeLeft,modeRight,37);
   record(b,chunkLeft,chunkRight,37);
   check(modeLeft==chunkLeft&&modeRight==chunkRight,
         "held generic Parallel F2 stays exact when F1 saturation changes backend");
  }
 }

 auto linkTables=loaded;
 linkTables.frequency=varying.frequency;
 // Mute the Serial 6 band-pass F1 so no residual near the F2 endpoint
 // can account for a positive result when the Link switch is active.
 linkTables.gain[3].fill(0);
 auto serialCutoff=nativeSaturation;
 serialCutoff.tiModulation.enabled=true;
 serialCutoff.ti2Serial6=true;
 serialCutoff.filterRouting=FilterRouting::serial6;
 serialCutoff.filterSaturation=8;
 serialCutoff.filter1Mode=FilterMode::bandpass;
 serialCutoff.filter2Mode=FilterMode::lowpass12;
 serialCutoff.filter2OffsetSemitones=0;
 serialCutoff.cutoffHz=serialCutoff.cutoff2Hz=1500;
 a.panic();b.panic();a.prepare(48000);b.prepare(48000);
 check(a.setTI2FilterTables(linkTables)&&b.setTI2FilterTables(linkTables),
       "Serial 6 cutoff-link fixture resources install");
 for(bool linked:{false,true}) {
  serialCutoff.filterCutoffLink=linked;
  auto modulated=serialCutoff;
  modulated.tiModulation.slots[0]={24,{{24,0,0}},{{-24,0,0}}};
  a.panic();b.panic();
  check(a.setPatch(serialCutoff)&&b.setPatch(modulated),"Serial 6 cutoff-link matrix controls configure");
  a.prepare(48000);b.prepare(48000);
  a.noteOn(69,100);b.noteOn(69,100);
  record(a,offLeft,offRight,37);
  record(b,modeLeft,modeRight,37);
  check(std::any_of(offLeft.begin(),offLeft.end(),[](float sample){return sample!=0;})&&
        std::any_of(modeLeft.begin(),modeLeft.end(),[](float sample){return sample!=0;}),
        "Serial 6 cutoff-link comparison has audible Filter 2 output");
  check((offLeft==modeLeft&&offRight==modeRight)==!linked,
        "Serial 6 Filter 2 follows the Filter 1 cutoff matrix route only with Cutoff Link enabled");
 }
 // Compare live-edited TI metadata to a fresh patch in each routing.
 const auto sameAudio=[&](const Patch& first,const Patch& second,double rate,int note) {
  a.panic();b.panic();a.prepare(rate);b.prepare(rate);
  check(a.setPatch(first)&&b.setPatch(second),"filter control comparison patches configure");
  a.prepare(rate);b.prepare(rate);
  a.noteOn(note,100);b.noteOn(note,100);
  record(a,offLeft,offRight,37);record(b,modeLeft,modeRight,256);
  check(finite(offLeft)&&finite(modeLeft),"filter control comparisons remain finite");
  return offLeft==modeLeft&&offRight==modeRight;
 };
 a.panic();b.panic();
 auto routingTables=loaded;
 for(unsigned i=0;i<routingTables.frequency.size();++i)routingTables.frequency[i]=-3000000+160000*int(i);
 check(a.setTI2FilterTables(routingTables)&&b.setTI2FilterTables(routingTables),"complete resource for live TI2 routing");
 auto edited=saturationPatch;
 edited.filterBalance=.48;
 edited.ti2Serial6=true;
 edited.ti2ClassicFilters=false;
 edited.ti2ParallelMix=false;
 edited.filter1Mode=FilterMode::lowpass24;
 edited.cutoffHz=1234;
 edited.cutoff2Hz=1357;
 const auto carrier=[](unsigned raw){return 20.*std::exp2(raw*10./127.);};
 for(double rate:{44100.,48000.}) {
  for(auto routing:{FilterRouting::serial,FilterRouting::serial6,FilterRouting::parallel,FilterRouting::split}) {
   edited.filterRouting=routing;
   auto canonical=edited;
   canonical.ti2Serial6=routing==FilterRouting::serial6;
   canonical.ti2ClassicFilters=routing==FilterRouting::serial||routing==FilterRouting::serial6;
   canonical.ti2ParallelMix=routing==FilterRouting::parallel;
   canonical.filter1Mode=canonical.ti2Serial6?FilterMode::lowpass24:FilterMode::lowpass12;
   for(uint8_t selector:{0,4,7,14}) {
    edited.filterSaturation=canonical.filterSaturation=selector;
    check(sameAudio(edited,canonical,rate,69),"live routing and saturation edits match the current TI2 route");
   }

   // The direct cutoff destinations update A40 and A41 before Cutoff Link.
   // Arp Input is raw zero at rest, or -1 in the bipolar matrix.
   auto linked=canonical;
   linked.filterSaturation=0;
   linked.filterBalance=1.;
   linked.filterCutoffLink=true;
   linked.filter2OffsetSemitones=0.;
   linked.cutoffHz=carrier(80);
   linked.cutoff2Hz=carrier(64);
   auto firstDestination=linked;
   firstDestination.tiModulation.slots[0]={28,{{24,0,0}},{{24,0,0}}};
   auto secondDestination=linked;
   secondDestination.tiModulation.slots[0]={28,{{25,0,0}},{{24,0,0}}};
   auto staticFirst=linked;
   staticFirst.cutoffHz=carrier(56);
   auto staticSecond=linked;
   staticSecond.filter2OffsetSemitones=-24;
   check(sameAudio(firstDestination,staticFirst,rate,69),"linked A40 modulation matches the equivalent static cutoff");
   check(sameAudio(secondDestination,staticSecond,rate,69),"linked A41 modulation precedes the nonlinear offset");
   check(!sameAudio(secondDestination,staticFirst,rate,69),"A41 offset uses its own nonlinear control law");
   for(const int depth:{-8,16}) {
    auto oneShot=linked;
    oneShot.lfos[1].waveform=LfoWave::saw;
    oneShot.tiModulation.lfos[1].mono=true;
    oneShot.tiModulation.lfos[1].envelope=true;
    oneShot.tiModulation.lfos[1].destination=24;
    oneShot.tiModulation.lfos[1].amount=int8_t(depth);
    auto equivalent=linked;
    equivalent.cutoffHz=carrier(80+2*depth);
    a.panic();b.panic();a.prepare(rate);b.prepare(rate);
    check(a.setPatch(oneShot)&&b.setPatch(equivalent),"assignable saw LFO2 cutoff controls configure");
    a.prepare(rate);b.prepare(rate);
    a.noteOn(69,100);b.noteOn(69,100);
    a.render(offLeft.data(),offRight.data(),16);
    b.render(modeLeft.data(),modeRight.data(),16);
    check(std::equal(offLeft.begin(),offLeft.begin()+16,modeLeft.begin()) &&
          std::equal(offRight.begin(),offRight.begin()+16,modeRight.begin()) &&
          std::any_of(offLeft.begin(),offLeft.begin()+16,[](float sample){return sample!=0;}),
          "the first linked cutoff tick uses twice the signed assignable saw-envelope depth");
   }
  }

  auto tracked=edited;
  tracked.filterRouting=FilterRouting::parallel;
  tracked.filterSaturation=0;
  tracked.filterBalance=0.;
  tracked.filterCutoffLink=false;
  tracked.cutoffHz=carrier(64);
  tracked.filterKeytrackBase=60;
  tracked.filter1KeyTracking=2.;
  auto staticTracked=tracked;
  staticTracked.filter1KeyTracking=0;
  staticTracked.cutoffHz=tracked.cutoffHz*std::exp2(12.*70272.*10./(65536.*127.));
  check(sameAudio(tracked,staticTracked,rate,72),"TI2 maximum key tracking matches the measured raw steps");

  auto ladder=edited;
  ladder.filterRouting=FilterRouting::serial;
  ladder.filter1Mode=FilterMode::analog2;
  ladder.filterSaturation=0;
  ladder.filterBalance=0.;
  ladder.oscillatorSectionGain=95./64.;
  auto redundantDrive=ladder;
  redundantDrive.analogDriveRaw=10;
  check(sameAudio(ladder,redundantDrive,rate,69),"TI oscillator volume owns the analog drive");
  auto otherCutoff=ladder;
  otherCutoff.cutoff2Hz=5200.;
  check(sameAudio(ladder,otherCutoff,rate,69),"analog serial F1-only excludes F2 at both rates");
  ladder.filterBalance=otherCutoff.filterBalance=.65;
  check(!sameAudio(ladder,otherCutoff,rate,69),"analog serial includes the audible F2 path off the endpoint");
  ladder.filterRouting=otherCutoff.filterRouting=FilterRouting::split;
  ladder.oscillatorMix=otherCutoff.oscillatorMix=0.;
  check(sameAudio(ladder,otherCutoff,rate,69),"analog Split OSC1 stays on F1");
  ladder.oscillatorMix=otherCutoff.oscillatorMix=1.;
  check(!sameAudio(ladder,otherCutoff,rate,69),"analog Split OSC2 stays on F2");
 }
 check(ti2::serialResonance(1710,0x400000,1710,0x400000,true)==3211264 &&
       ti2::serialResonance(1710,0x400000,1966,0x400000,true)==0x400000,
       "Serial 6 uses the measured wide resonance window and four-pole Q scaling");
 check(ti2::analogSerialResonance(1710,1710,0x400000)==0 &&
       ti2::analogSerialResonance(1710,1966,0x700000)==0x640000,
       "analog serial resonance uses its independent damping and upper cap");
 std::cout<<"PASS: recovered filter impulse, engine audio, resources, metadata, blocks, allocation and rates\n";
}
