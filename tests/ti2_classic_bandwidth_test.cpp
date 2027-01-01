#include "virion/extended_effects.hpp"
#include "allocation_probe.hpp"
#include <atomic>
#include <cstdlib>
#include <cstring>
#include <iostream>
#include <new>
#include <string>
#include <vector>
static void hash(std::uint64_t& h,double x){std::uint64_t b;std::memcpy(&b,&x,8);for(unsigned i=0;i<8;++i){h^=(b>>(8*i))&255;h*=1099511628211ULL;}}
int main(int argc,char**argv){
 using namespace virion;const bool baseline=argc>1&&std::string(argv[1])=="--baseline",quick=argc>1&&std::string(argv[1])=="--quick";
 ExtendedEffects fx;fx.prepare(48000);std::array<std::int32_t,33> curve{};for(unsigned i=0;i<33;++i)curve[i]=std::int32_t(std::int64_t(i)*8388607/32);
 const auto optional=[](Stereo x)->std::optional<Stereo>{return x;};const auto identity=[](Stereo x){return x;};
 std::uint64_t outsideHash=1469598103934665603ULL;unsigned cases=0,expectedOldFailures=0,observedOldFailures=0,positive=0,nulls=0;
 for(unsigned type=0;type<4;++type)for(unsigned mode=0;mode<=22;++mode)for(unsigned flags=0;flags<8;++flags){
  if(quick&&mode!=0&&mode!=1&&mode!=5&&mode!=6&&mode!=13&&mode!=22)continue;
  const bool imported=flags&1,importedSend=flags&2,expanded=flags&4;
  std::array<std::vector<Stereo>,3> output;for(auto&x:output)x.resize(8192);
  for(unsigned band=0;band<3;++band){
   fx.setTI2SendCurve(&curve,expanded);EffectsSettings s;s.eqEnabled=s.distortionEnabled=s.characterEnabled=s.filterBankEnabled=s.chorusEnabled=s.phaserEnabled=s.reverbEnabled=s.atomizerEnabled=false;
   s.delayEnabled=true;s.delayType=std::uint8_t(type);s.delayMode=std::uint8_t(mode);s.delayMix=90./127.;s.delaySeconds=.01;s.delayFeedback=.4;s.delayModDepthMs=0;s.delayColor=0;s.tapeLeftClock=s.tapeRightClock=0;s.delayBandwidthHz=band==0?20:band==1?2000:20000;fx.setSettings(s,120);fx.reset();
   allocation_probe::trackAllocations=true;for(unsigned n=0;n<8192;++n){const Stereo input=n==0?Stereo{.125,-.0625}:n==257?Stereo{-.0625,.125}:Stereo{};output[band][n]=fx.process(input,optional,identity,optional,imported,importedSend);}allocation_probe::trackAllocations=false;
  }
  if(allocation_probe::allocations){std::cerr<<"processing allocated "<<allocation_probe::allocations<<'\n';return 5;}
  const auto equal=[](const auto&a,const auto&b){for(unsigned n=0;n<a.size();++n)if(a[n].left!=b[n].left||a[n].right!=b[n].right)return false;return true;};
  const bool allEqual=equal(output[0],output[1])&&equal(output[0],output[2]);
  // Ownership contract: the whole positive Classic family lacks Tape273.
  // Authorednative/Tape preserve their own separate bandwidth processing.
  const bool shouldNull=type==0&&(mode==0||imported);
  const bool oldFailure=type==0&&mode>=6&&imported;
  if(oldFailure){++expectedOldFailures;if(!allEqual)++observedOldFailures;}
  if(shouldNull){++nulls;if(!allEqual&&(!baseline||!oldFailure)){std::cerr<<"ClassicBandwidthnotnull type="<<type<<" mode="<<mode<<" flags="<<flags<<'\n';return 1;}}
  else {++positive;if(allEqual){std::cerr<<"positivecontrolinactive type="<<type<<" mode="<<mode<<" flags="<<flags<<'\n';return 2;}}
  if(!oldFailure)for(const auto&band:output)for(const auto&sample:band){hash(outsideHash,sample.left);hash(outsideHash,sample.right);}
  ++cases;
 }
 if(baseline&&observedOldFailures!=expectedOldFailures)return 3;
 if(!baseline&&observedOldFailures)return 4;
 std::cout<<"PASS publictails cases="<<cases<<" nulls="<<nulls<<" positiveControls="<<positive<<" observedOldFailures="<<observedOldFailures<<" processingAllocations="<<allocation_probe::allocations<<" outsideChangeGroupFNV="<<outsideHash<<" originalCalls=0 fullPatchAudio=0\n";
}
