// Read-only actual two-DSP shared FX context; never linked into Virion.
#include "virusLib/device.h"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <atomic>
#include <cmath>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <stdexcept>
#include <sstream>
#include <vector>
int main(int argc,char** argv) {try {
 if(argc!=3)throw std::runtime_error("usage: fx-global-context firmware rate");
 const unsigned rate=unsigned(std::stoul(argv[2]));if(rate!=44100&&rate!=48000)throw std::runtime_error("unsupported rate");
 synthLib::DeviceCreateParams params;params.romName=argv[1];params.customData=static_cast<uint32_t>(virusLib::DeviceModel::TI2);
 params.hostSamplerate=params.preferredSamplerate=float(rate);std::ifstream firmware(argv[1],std::ios::binary);params.romData.assign(std::istreambuf_iterator<char>(firmware),{});
 virusLib::Device device(params,false);if(!device.isValid())throw std::runtime_error("invalid original device");
 device.setNonRealtime(true);if(!device.setSamplerate(float(rate)))throw std::runtime_error("rate rejected");
 std::array<float,256> zero{},left{},right{};synthLib::TAudioInputs in{};in.fill(zero.data());synthLib::TAudioOutputs out{};out.fill(nullptr);out[0]=left.data();out[1]=right.data();
 std::vector<synthLib::SMidiEvent> events,response;double energy=0;std::ostringstream json;
 const auto render=[&](unsigned frames){for(unsigned at=0;at<frames;){const auto n=std::min(256u,frames-at);response.clear();device.process(in,out,n,events,response);events.clear();at+=n;for(unsigned i=0;i<n;++i){if(!std::isfinite(left[i])||!std::isfinite(right[i]))throw std::runtime_error("nonfinite audio");energy+=double(left[i])*left[i]+double(right[i])*right[i];}}};
 const auto midi=[&](unsigned a,unsigned b=0,unsigned c=0){events.emplace_back(synthLib::MidiEventSource::Host,uint8_t(a),uint8_t(b),uint8_t(c),0);};
 const auto parameter=[&](unsigned ordinal,unsigned value){constexpr uint8_t pages[]{0x70,0x71,0x6e,0x6f};synthLib::SMidiEvent e;e.source=synthLib::MidiEventSource::Host;e.sysex={0xf0,0,0x20,0x33,1,0x10,pages[ordinal/128],0x40,uint8_t(ordinal%128),uint8_t(value),0xf7};events.push_back(e);};
 render(rate);json<<"{\"sample_rate\":"<<rate<<",\"snapshots\":[";
 constexpr std::array<const char*,18> names{{"boot","idle","held","filter0","filter0_equal","filter1","filter1_equal","character0","character0_equal","character1","character1_equal","program0","program0_equal","controller_reset121","notes_release","transport_start_ticks","transport_stop","released_idle"}};
 for(unsigned epoch=0;epoch<names.size();++epoch){
  switch(epoch){case 2:midi(0x90,61,100);midi(0x90,67,100);break;
   case 3:case 4:parameter(275,0);break;case 5:case 6:parameter(275,1);break;
   case 7:case 8:parameter(282,0);break;case 9:case 10:parameter(282,1);break;
   case 11:case 12:midi(0xc0,0);break;case 13:midi(0xb0,121,0);break;
   case 14:midi(0x80,61);midi(0x80,67);break;case 15:midi(0xfa);for(unsigned i=0;i<8;++i)midi(0xf8);break;case 16:midi(0xfc);break;default:break;}
  if(epoch)render(epoch==17?rate:8192);
  if(epoch)json<<',';json<<"{\"epoch\":"<<epoch<<",\"event\":\""<<names[epoch]<<"\",\"cores\":[";
  for(unsigned core=0;core<2;++core){auto* wrapper=device.virionDiagnosticDsp(core);if(!wrapper)throw std::runtime_error("two DSPs required");
   struct Snapshot{std::array<unsigned,6> values{};std::atomic<bool> done{false};};auto s=std::make_shared<Snapshot>();
   wrapper->runOnDspThread([s,wrapper]{auto& m=wrapper->getMemory();s->values={{m.get(dsp56k::MemArea_X,0x54146),m.get(dsp56k::MemArea_Y,0x4a),m.get(dsp56k::MemArea_Y,0x4b),m.get(dsp56k::MemArea_X,0x54132),m.get(dsp56k::MemArea_X,0x54133),m.get(dsp56k::MemArea_X,0x54147)}};s->done.store(true,std::memory_order_release);});
   unsigned pump=0;while(!s->done.load(std::memory_order_acquire)&&pump++<1024)render(256);if(!s->done.load())throw std::runtime_error("snapshot timeout");
   if(core)json<<',';constexpr std::array<const char*,6> keys{{"x54146","y4a","y4b","head_x54132","descriptor_x54133","construction_x54147"}};json<<"{\"core\":"<<core;
   for(unsigned i=0;i<keys.size();++i)json<<",\""<<keys[i]<<"\":"<<s->values[i];json<<'}';
  }json<<"]}";
 }json<<"],\"finite_audio_energy\":"<<energy<<"}\n";std::cout<<json.str();if(!(energy>0))throw std::runtime_error("silent original note/control cohort");
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
