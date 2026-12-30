// Explicit Single readback followed by read-only two-DSP identity observations.
// Diagnostic only; never used as an initialization resource.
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
#include <vector>
int main(int argc,char** argv) {
 try {
  if(argc!=3)throw std::runtime_error("usage: rate-context firmware rate");
  const unsigned rate=unsigned(std::stoul(argv[2]));if(rate!=44100&&rate!=48000)throw std::runtime_error("unsupported rate");
  synthLib::DeviceCreateParams params;params.romName=argv[1];params.customData=static_cast<uint32_t>(virusLib::DeviceModel::TI2);
  params.hostSamplerate=params.preferredSamplerate=float(rate);
  std::ifstream firmware(argv[1],std::ios::binary);params.romData.assign(std::istreambuf_iterator<char>(firmware),{});
  virusLib::Device device(params,false);if(!device.isValid())throw std::runtime_error("invalid original device");
  device.setNonRealtime(true);if(!device.setSamplerate(float(rate)))throw std::runtime_error("rate rejected");
  std::array<float,256> zero{},left{},right{};synthLib::TAudioInputs in{};in.fill(zero.data());synthLib::TAudioOutputs out{};out.fill(nullptr);out[0]=left.data();out[1]=right.data();
  std::vector<synthLib::SMidiEvent> events,response;double energy=0;bool singleReadback=false;unsigned readbackCount=0;
  const auto render=[&](unsigned frames){for(unsigned at=0;at<frames;){const auto n=std::min(256u,frames-at);response.clear();device.process(in,out,n,events,response);events.clear();for(const auto& event:response){const auto& sysex=event.sysex;if(sysex.size()==11&&sysex[0]==0xf0&&sysex[1]==0&&sysex[2]==0x20&&sysex[3]==0x33&&sysex[4]==1&&sysex[6]==0x73&&sysex[7]==0&&sysex[8]==0x7a&&sysex[9]==0&&sysex[10]==0xf7){singleReadback=true;++readbackCount;}}at+=n;for(unsigned i=0;i<n;++i){if(!std::isfinite(left[i])||!std::isfinite(right[i]))throw std::runtime_error("nonfinite original audio");energy+=double(left[i])*left[i]+double(right[i])*right[i];}}};
  const auto midi=[&](unsigned a,unsigned b,unsigned c){events.emplace_back(synthLib::MidiEventSource::Host,uint8_t(a),uint8_t(b),uint8_t(c),0);};
  const auto sysex=[&](std::initializer_list<uint8_t> bytes){synthLib::SMidiEvent event(synthLib::MidiEventSource::Host);event.sysex.assign(bytes);events.push_back(std::move(event));};
  render(rate);sysex({0xf0,0,0x20,0x33,1,0x10,0x73,0,0x7a,0,0xf7});render(rate);
  for(unsigned attempt=0;attempt<8&&!singleReadback;++attempt){sysex({0xf0,0,0x20,0x33,1,0x10,0x35,0xf7});render(rate/4);}
  if(!singleReadback)throw std::runtime_error("Explicit Single PAGE_D/part0/7A=0 readback missing");
  std::cout<<"{\"sample_rate\":"<<rate<<",\"snapshots\":[";
  for(unsigned epoch=0;epoch<4;++epoch) {
   if(epoch==1){midi(0x90,61,100);midi(0x90,67,100);render(rate/2);}
   if(epoch==2){midi(0xb0,7,64);midi(0xb0,74,127);midi(0xb0,1,127);render(rate/4);}
   if(epoch==3){midi(0x80,61,0);midi(0x80,67,0);render(rate/2);}
   if(epoch)std::cout<<',';std::cout<<"{\"epoch\":"<<epoch<<",\"cores\":[";
   for(unsigned core=0;core<2;++core) {
    auto* wrapper=device.virionDiagnosticDsp(core);if(!wrapper)throw std::runtime_error("two DSPs required");
    struct Snapshot {std::array<unsigned,85> values{};std::atomic<bool> done{false};};
    auto snapshot=std::make_shared<Snapshot>();
    // The queued read retains its storage even if the caller times out.
    wrapper->runOnDspThread([snapshot,wrapper]{auto& values=snapshot->values;auto& m=wrapper->getMemory();
        constexpr std::array<unsigned,5> addresses{{0x484b5,0x484b7,0x48163,0x4c000,0x49236}};
        for(unsigned i=0;i<5;++i)values[i]=m.get(dsp56k::MemArea_X,addresses[i]);
        values[5]=m.get(dsp56k::MemArea_Y,0x55fd9);
        values[6]=m.get(dsp56k::MemArea_Y,0x43);
        for(unsigned i=0;i<16;++i){values[7+i]=m.get(dsp56k::MemArea_X,0x48390+i);values[23+i]=m.get(dsp56k::MemArea_X,0x48490+i);}
        values[39]=m.get(dsp56k::MemArea_X,0x54146);values[40]=m.get(dsp56k::MemArea_Y,0x4a);values[41]=m.get(dsp56k::MemArea_Y,0x4b);
        values[42]=m.get(dsp56k::MemArea_Y,0x45);values[43]=m.get(dsp56k::MemArea_Y,0x48);
        dsp56k::TReg24 actualR1;wrapper->getDSP().readReg(dsp56k::Reg_R1,actualR1);values[44]=unsigned(actualR1.var);
        constexpr std::array<unsigned,7> identityAddresses{{0x54136,0x48293,0x48467,0x54132,0x54133,0x53c5e,0x54131}};
        for(unsigned i=0;i<7;++i)values[45+i]=m.get(dsp56k::MemArea_X,identityAddresses[i]);
        values[52]=m.get(dsp56k::MemArea_Y,0x16);
        for(unsigned i=0;i<16;++i){const auto part=m.get(dsp56k::MemArea_X,0x48469+i);const auto descriptor=part<=0xbffff-0x126?m.get(dsp56k::MemArea_X,part+0x126):0xffffff;values[53+i]=descriptor;const auto selected=descriptor==values[49]?0x1f38:descriptor;values[69+i]=selected<=0xbffff-2?m.get(dsp56k::MemArea_X,selected+2):0xffffff;}
        snapshot->done.store(true,std::memory_order_release);});
    unsigned pump=0;while(!snapshot->done.load(std::memory_order_acquire)&&pump++<1024)render(256);
    if(!snapshot->done.load())throw std::runtime_error("snapshot timeout");if(core)std::cout<<',';
    const auto& values=snapshot->values;
    std::cout<<"{\"core\":"<<core<<",\"x484b5\":"<<values[0]<<",\"x484b7\":"<<values[1]<<",\"x48163\":"<<values[2]<<",\"x4c000\":"<<values[3]<<",\"x49236\":"<<values[4]<<",\"y55fd9\":"<<values[5]<<",\"y43\":"<<values[6]<<",\"negative_note_x48390\":[";
    for(unsigned i=0;i<16;++i)std::cout<<(i?",":"")<<values[7+i];
    std::cout<<"],\"note_x48490\":[";
    for(unsigned i=0;i<16;++i)std::cout<<(i?",":"")<<values[23+i];std::cout<<"],\"x54146\":"<<values[39]<<",\"y4a\":"<<values[40]<<",\"y4b\":"<<values[41]<<",\"y45\":"<<values[42]<<",\"y48\":"<<values[43]<<",\"actual_r1\":"<<values[44]<<",\"x54136\":"<<values[45]<<",\"y48293\":"<<values[46]<<",\"y48467\":"<<values[47]<<",\"x54132\":"<<values[48]<<",\"x54133\":"<<values[49]<<",\"x53c5e\":"<<values[50]<<",\"x54131\":"<<values[51]<<",\"y16\":"<<values[52]<<",\"part_descriptors\":[";
    for(unsigned i=0;i<16;++i)std::cout<<(i?",":"")<<values[53+i];std::cout<<"],\"part_identities\":[";for(unsigned i=0;i<16;++i)std::cout<<(i?",":"")<<values[69+i];std::cout<<"]}";
   }
   std::cout<<"]}";
  }
  std::cout<<"],\"single_readback_count\":"<<readbackCount<<",\"finite_audio_energy\":"<<energy<<"}\n";
  if(!(energy>0))throw std::runtime_error("original note/control cohort stayed silent");
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
