// Read-only two-DSP original source-cell snapshots; never linked to Virion.
#include "virusLib/device.h"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <atomic>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
int main(int argc,char** argv) {
 try {
  if(argc!=3)throw std::runtime_error("usage: distortion-common-context firmware rate");
  const unsigned rate=unsigned(std::stoul(argv[2]));if(rate!=44100&&rate!=48000)throw std::runtime_error("unsupported rate");
  synthLib::DeviceCreateParams params;params.romName=argv[1];params.customData=static_cast<uint32_t>(virusLib::DeviceModel::TI2);
  params.hostSamplerate=params.preferredSamplerate=float(rate);
  std::ifstream firmware(argv[1],std::ios::binary);params.romData.assign(std::istreambuf_iterator<char>(firmware),{});
  virusLib::Device device(params,false);if(!device.isValid())throw std::runtime_error("invalid original device");
  device.setNonRealtime(true);if(!device.setSamplerate(float(rate)))throw std::runtime_error("rate rejected");
  std::array<float,256> zero{},left{},right{};synthLib::TAudioInputs in{};in.fill(zero.data());synthLib::TAudioOutputs out{};out.fill(nullptr);out[0]=left.data();out[1]=right.data();
  std::vector<synthLib::SMidiEvent> events,response;double energy=0;
  const auto render=[&](unsigned frames){for(unsigned at=0;at<frames;){const auto n=std::min(256u,frames-at);response.clear();device.process(in,out,n,events,response);events.clear();at+=n;for(unsigned i=0;i<n;++i){if(!std::isfinite(left[i])||!std::isfinite(right[i]))throw std::runtime_error("nonfinite original audio");energy+=double(left[i])*left[i]+double(right[i])*right[i];}}};
  const auto midi=[&](unsigned a,unsigned b,unsigned c){events.emplace_back(synthLib::MidiEventSource::Host,uint8_t(a),uint8_t(b),uint8_t(c),0);};
  const auto parameter=[&](unsigned raw,unsigned value){constexpr uint8_t pages[]{0x70,0x71,0x6e,0x6f};synthLib::SMidiEvent e(synthLib::MidiEventSource::Host);e.sysex={0xf0,0,0x20,0x33,1,0x10,pages[raw/128],0x40,uint8_t(raw%128),uint8_t(value),0xf7};events.push_back(e);};
  render(rate);midi(0x90,61,100);render(rate/4);std::cout<<"{\"sample_rate\":"<<rate<<",\"snapshots\":[";
  for(unsigned epoch=0;epoch<28;++epoch) {
   const unsigned selector=epoch?std::array<unsigned,9>{{5,6,7,12,13,14,15,16,17}}[(epoch-1)/3]:0,drive=epoch?std::array<unsigned,3>{{0,64,127}}[(epoch-1)%3]:0;
   parameter(228,selector);parameter(229,drive);render(rate/8);
   if(epoch)std::cout<<',';std::cout<<"{\"epoch\":"<<epoch<<",\"cores\":[";
   for(unsigned core=0;core<2;++core) {
    auto* wrapper=device.virionDiagnosticDsp(core);if(!wrapper)throw std::runtime_error("two DSPs required");
    std::array<unsigned,863> values{};std::atomic<bool> done{false};
    wrapper->runOnDspThread([&]{auto& m=wrapper->getMemory();values[0]=m.get(dsp56k::MemArea_X,0);values[1]=m.get(dsp56k::MemArea_Y,0);for(unsigned i=0;i<7;++i)values[2+i]=m.get(dsp56k::MemArea_X,0x5669f+i);for(unsigned i=0;i<4;++i){values[9+i]=m.get(dsp56k::MemArea_X,values[0]+0x33+i);values[13+i]=m.get(dsp56k::MemArea_Y,values[1]+0x33+i);}values[17]=m.get(dsp56k::MemArea_Y,0x43);for(unsigned i=0;i<258;++i)values[20+i]=m.get(dsp56k::MemArea_X,0x40042+i);for(unsigned i=0;i<518;++i)values[278+i]=m.get(dsp56k::MemArea_X,0x5bf54+i);for(unsigned i=0;i<64;++i)values[796+i]=m.get(dsp56k::MemArea_X,0x46cc1+i);values[860]=m.get(dsp56k::MemArea_X,0x1fa8);values[861]=m.get(dsp56k::MemArea_Y,0x17);values[862]=m.get(dsp56k::MemArea_X,0x484b7);done.store(true,std::memory_order_release);});
    unsigned pump=0;while(!done.load(std::memory_order_acquire)&&pump++<1024)render(256);
    if(!done.load())throw std::runtime_error("snapshot timeout");if(core)std::cout<<',';
    std::cout<<"{\"core\":"<<core<<",\"selector\":"<<selector<<",\"drive\":"<<drive<<",\"words\":[";
    for(unsigned i=0;i<values.size();++i)std::cout<<(i?",":"")<<values[i];std::cout<<"]}";
   }
   std::cout<<"]}";
  }
  std::cout<<"],\"finite_audio_energy\":"<<energy<<"}\n";
  if(!(energy>0))throw std::runtime_error("original note/control cohort stayed silent");
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
