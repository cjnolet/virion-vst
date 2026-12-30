// Read-only original TI2 rate/coefficient context. Never linked to Virion.
// Requires the same temporary inline diagnostic accessor as existing probes.
#include "virusLib/device.h"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <atomic>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
int main(int argc,char** argv) {
 try {
  if(argc!=3)throw std::runtime_error("usage: character-coefficient-context firmware rate");
  const unsigned rate=unsigned(std::stoul(argv[2]));
  if(rate!=44100 && rate!=48000)throw std::runtime_error("only original44100/48000 contexts supported");
  synthLib::DeviceCreateParams params;params.romName=argv[1];
  params.customData=static_cast<uint32_t>(virusLib::DeviceModel::TI2);
  params.hostSamplerate=params.preferredSamplerate=float(rate);
  std::ifstream input(argv[1],std::ios::binary);if(!input)throw std::runtime_error("firmware missing");
  params.romData.assign(std::istreambuf_iterator<char>(input),{});
  virusLib::Device device(params,false);if(!device.isValid())throw std::runtime_error("invalid device");
  device.setNonRealtime(true);if(!device.setSamplerate(float(rate)))throw std::runtime_error("rate notification failed");
  std::array<float,256> zero{},left{},right{};synthLib::TAudioInputs in{};in.fill(zero.data());
  synthLib::TAudioOutputs out{};out.fill(nullptr);out[0]=left.data();out[1]=right.data();
  std::vector<synthLib::SMidiEvent> events,response;
  const auto render=[&](unsigned frames){for(unsigned at=0;at<frames;){const auto n=std::min(256u,frames-at);response.clear();device.process(in,out,n,events,response);events.clear();at+=n;}};
  render(rate);
  std::cout<<"{\"sample_rate\":"<<rate<<",\"cores\":[";
  for(unsigned core=0;core<2;++core) {
   auto* wrapper=device.virionDiagnosticDsp(core);if(!wrapper)throw std::runtime_error("two DSPs required");
   std::array<unsigned,3> values{};std::atomic<bool> done{false};
   wrapper->runOnDspThread([&]{auto& m=wrapper->getMemory();values[0]=m.get(dsp56k::MemArea_Y,0x43);values[1]=m.get(dsp56k::MemArea_X,0x1f04);values[2]=m.get(dsp56k::MemArea_X,0x1f10);done.store(true,std::memory_order_release);});
   unsigned pump=0;while(!done.load(std::memory_order_acquire)&&pump++<1024)render(256);
   if(!done.load())throw std::runtime_error("context callback timed out");
   if(core)std::cout<<',';
   std::cout<<"{\"core\":"<<core<<",\"rate_word\":"<<values[0]<<",\"unity\":"<<values[1]<<",\"shape\":"<<values[2]<<"}";
  }
  std::cout<<"]}\n";
 } catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
