// Local original-only lane census. The existing callback remains the
// producer and is invoked once at each observed transmit boundary.
#include "virusLib/device.h"
#include "dsp56kEmu/dsp.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string_view>
#include <vector>

thread_local const dsp56k::DmaChannel* virionActiveEsaiDMA=nullptr;

namespace {
constexpr unsigned block=256;
using Row=std::array<unsigned,4>;
struct Counts {
    std::array<unsigned,33> frameSizes{};
    std::array<std::array<unsigned,6>,3> nonzero{};
    std::array<Row,6> firstDMA{}, lastDMA{};
    std::array<unsigned,6> transmitRequests{}, matchingLaneDestinations{};
    std::array<uint64_t,11> firstPort{}, lastPort{};
    std::array<unsigned,16> vectors{};
    uint64_t firstCycles=0,lastCycles=0,minFrameCycles=uint64_t(-1),maxFrameCycles=0;
    unsigned frames=0, malformed=0, markers=0;
};
struct Writer {
    unsigned writes=0,nonzero=0,firstAddress=0,lastAddress=0;
};
struct WriterWindow {
    // JIT reports a current block PC at a peripheral call, which can be
    // outside the actual writer. Keep that evidence in its own bucket.
    static constexpr unsigned cpuGroups=5;
    std::array<std::array<Writer,cpuGroups+6>,6> lanes{};

    void record(unsigned address,unsigned lane,unsigned dma,unsigned value){
        unsigned group=0;
        if(dma)group=cpuGroups+dma-1;
        else if(address>=0x0d1f&&address<0x0d3f)group=1;
        else if(address>=0x0d3f&&address<0x0d5e)group=2;
        else if(address>=0x0d5e&&address<0x0d70)group=3;
        else if(address>=0x52019&&address<0x52030)group=4;
        auto& site=lanes[lane][group];
        if(!site.writes)site.firstAddress=address;
        site.lastAddress=address;
        ++site.writes;
        site.nonzero+=value!=0;
    }
};
struct AudioAccess : dsp56k::Audio {
    static const WriteTxCallback* writeCallback(const dsp56k::Audio& audio){
        return (audio.*&AudioAccess::m_writeTxCallback).load(std::memory_order_acquire);
    }
};
struct Tap;
thread_local Tap* localTaps[2]{};

struct Tap {
    std::array<Counts,3> observations;
    std::array<WriterWindow,3> writes;
    std::atomic<bool> ready{false};
    const std::atomic<unsigned>* phase=nullptr;
    const dsp56k::Esai* port=nullptr;

    void attach(virusLib::DspSingle& dsp,bool y,const std::atomic<unsigned>& window){
        dsp.runOnDspThread([this,&dsp,y,&window]{
            auto& esai=y?dsp.getPeriphY().getEsai():dsp.getPeriphX().getEsai();
            const auto* downstream=AudioAccess::writeCallback(esai);
            if(!downstream||!*downstream)return;
            phase=&window;
            port=&esai;
            localTaps[y]=this;
            esai.setWriteTxCallback([this,&dsp,&esai,downstream,&window,y](uint64_t& index,const dsp56k::Esai::TxFrame& frame){
                (*downstream)(index,frame);
                const auto slot=window.load(std::memory_order_relaxed);
                if(slot>=observations.size())return;
                auto& current=observations[slot];
                if(current.frames>=8192)return;
                if(frame.size()>=current.frameSizes.size()){
                    ++current.malformed;return;
                }
                ++current.frameSizes[frame.size()];
                const auto& clock=dsp.getEsxiClock();
                const auto cycles=dsp.getDSP().getCycles();
                const std::array<uint64_t,11> port{{esai.readTransmitControlRegister(),esai.readTransmitClockControlRegister(),
                    esai.readReceiveControlRegister(),esai.readReceiveClockControlRegister(),esai.readTSMA(),esai.readTSMB(),
                    clock.getPCTL(),clock.getCyclesPerSample(),clock.getExternalClockFrequency(),clock.getSpeedInHz(),
                    unsigned(clock.getClockSource())}};
                if(!current.frames){
                    current.firstPort=port;
                    current.firstCycles=cycles;
                    const auto& memory=dsp.getMemory();
                    for(unsigned i=0;i<current.vectors.size();++i)
                        current.vectors[i]=memory.get(dsp56k::MemArea_P,(y?0x70u:0x30u)+i);
                }else{
                    const auto delta=cycles-current.lastCycles;
                    current.minFrameCycles=std::min(current.minFrameCycles,delta);
                    current.maxFrameCycles=std::max(current.maxFrameCycles,delta);
                }
                current.lastPort=port;
                current.lastCycles=cycles;
                const auto& dma=dsp.getPeriphX().getDMA();
                for(unsigned ch=0;ch<6;++ch){
                    const Row row{{dma.getDSR(ch),dma.getDDR(ch),dma.getDCO(ch),dma.getDCR(ch)}};
                    if(!current.frames)current.firstDMA[ch]=row;
                    current.lastDMA[ch]=row;
                    const auto request=(row[3]>>11)&31u;
                    if((row[3]&0x800000u)&&((row[3]>>19)&7u)!=3u&&request==(y?22:12)){
                        ++current.transmitRequests[ch];
                        const unsigned firstTX=y?0xffff80u:0xffffa0u;
                        if(row[1]>=firstTX&&row[1]<firstTX+6)
                            ++current.matchingLaneDestinations[row[1]-firstTX];
                    }
                }
                for(unsigned slot=0;slot<std::min<std::size_t>(3,frame.size());++slot)
                    for(unsigned lane=0;lane<6;++lane){
                        current.nonzero[slot][lane]+=frame[slot][lane]!=0;
                        current.markers+=frame[slot][lane]==0xedc987;
                    }
                ++current.frames;
            });
            ready.store(true,std::memory_order_release);
        });
    }
};

template<class Values> void printValues(const Values& values){
    std::cout<<'[';bool first=true;
    for(const auto value:values){std::cout<<(first?"":",")<<value;first=false;}
    std::cout<<']';
}
template<class Rows> void printRows(const Rows& rows){
    std::cout<<'[';bool first=true;
    for(const auto& row:rows){if(!first)std::cout<<',';printValues(row);first=false;}
    std::cout<<']';
}
} // namespace

void virionObserveEsaiWrite(const dsp56k::Esai& port,unsigned index,unsigned pc,unsigned word){
    auto* tap=localTaps[port.isEsai1()];
    if(!tap||tap->port!=&port)return;
    const auto window=tap->phase->load(std::memory_order_relaxed);
    if(window>=tap->writes.size()||tap->observations[window].frames>=8192)return;
    const auto* dma=virionActiveEsaiDMA;
    tap->writes[window].record(dma?dma->getDSR():pc,index,dma?dma->getIndex()+1:0,word);
}

int main(int argc,char** argv) try {
    if(argc!=5)throw std::runtime_error("usage: canonical-esai-live-lanes local-firmware rate boot|idle|single|multi-load|multi-held|multi-analog default|0|1|2");
    const auto rate=std::stoul(argv[2]);
    if(rate!=44100&&rate!=48000)throw std::runtime_error("unsupported rate");
    const std::string_view scenario=argv[3];
    const bool boot=scenario=="boot", idle=scenario=="idle";
    const bool single=scenario=="single", multiLoad=scenario=="multi-load", analog=scenario=="multi-analog";
    const bool multiHeld=scenario=="multi-held"||analog;
    if(!boot&&!idle&&!single&&!multiLoad&&!multiHeld)throw std::runtime_error("unknown scenario");
    const std::string_view usb=argv[4];
    if(usb!="default"&&usb!="0"&&usb!="1"&&usb!="2")throw std::runtime_error("unknown USB configuration");
    std::array<Tap,4> taps;
    std::atomic<unsigned> phase{3};
    std::array<double,3> energy{};
    unsigned outputEchoes=0,usbEchoes=0;
    {
        synthLib::DeviceCreateParams params;
        params.romName=argv[1];
        params.customData=static_cast<unsigned>(virusLib::DeviceModel::TI2);
        params.hostSamplerate=params.preferredSamplerate=rate;
        std::ifstream firmware(argv[1],std::ios::binary);
        params.romData.assign(std::istreambuf_iterator<char>(firmware),{});
        virusLib::Device device(params,false);
        auto* master=device.virionDiagnosticDsp(0);
        auto* slave=device.virionDiagnosticDsp(1);
        if(!device.isValid()||!master||!slave)throw std::runtime_error("original two-core TI2 required");
        device.setNonRealtime(true);
        if(!device.setSamplerate(rate))throw std::runtime_error("original rate notification failed");
        std::array<float,block> zero{},left{},right{};
        synthLib::TAudioInputs input{};input.fill(zero.data());
        synthLib::TAudioOutputs output{};output[0]=left.data();output[1]=right.data();
        std::vector<synthLib::SMidiEvent> events,replies;
        const auto render=[&](unsigned count){
            for(unsigned i=0;i<count;++i){
                replies.clear();device.process(input,output,block,events,replies);events.clear();
                for(const auto& reply:replies){
                    const auto& data=reply.sysex;
                    if(data.size()==11&&data[6]==virusLib::PAGE_C&&data[7]<16&&
                       data[8]==virusLib::PART_OUTPUT_SELECT&&data[9]==1)
                        outputEchoes|=1u<<data[7];
                    if(usb!="default"&&data.size()==11&&data[6]==virusLib::PAGE_D&&
                       data[8]==9&&data[9]==unsigned(usb[0]-'0'))++usbEchoes;
                }
                const auto window=phase.load();
                for(unsigned frame=0;frame<block;++frame){
                    if(!std::isfinite(left[frame])||!std::isfinite(right[frame]))
                        throw std::runtime_error("nonfinite original output");
                    if(window<energy.size())energy[window]+=double(left[frame])*left[frame]+double(right[frame])*right[frame];
                }
            }
        };
        std::cout<<"PHASE settled_boot\n"<<std::flush;
        render((rate+block-1)/block);
        if(usb!="default"){
            std::cout<<"PHASE usb_configuration\n"<<std::flush;
            synthLib::SMidiEvent setting(synthLib::MidiEventSource::Host);
            setting.sysex={0xf0,0x00,0x20,0x33,0x01,0x10,virusLib::PAGE_D,0x40,9,uint8_t(usb[0]-'0'),0xf7};
            events.push_back(std::move(setting));
            render((rate+block-1)/block);
        }
        if(!boot){
            taps[0].attach(*master,false,phase);taps[1].attach(*master,true,phase);
            taps[2].attach(*slave,false,phase);taps[3].attach(*slave,true,phase);
            const auto ready=[&]{return std::all_of(taps.begin(),taps.end(),[](const Tap& tap){return tap.ready.load();});};
            for(unsigned i=0;i<32&&!ready();++i)render(1);
            if(!ready())throw std::runtime_error("original ESAI taps not attached");
            std::cout<<"PHASE idle\n"<<std::flush;
            phase.store(0);render(16);phase.store(3);
        }
        if(multiLoad||multiHeld){
            std::cout<<"PHASE multi_load\n"<<std::flush;
            synthLib::SMidiEvent mode(synthLib::MidiEventSource::Host);
            mode.sysex={0xf0,0x00,0x20,0x33,0x01,0x10,virusLib::PAGE_D,0,
                        virusLib::PLAY_MODE,virusLib::PlayModeMulti,0xf7};
            events.push_back(std::move(mode));
            render((2*rate+block-1)/block);
        }
        if(analog){
            std::cout<<"PHASE multi_route_analog\n"<<std::flush;
            for(unsigned part=0;part<16;++part){
                synthLib::SMidiEvent route(synthLib::MidiEventSource::Host);
                route.sysex={0xf0,0x00,0x20,0x33,0x01,0x10,virusLib::PAGE_C,uint8_t(part),
                             virusLib::PART_OUTPUT_SELECT,1,0xf7};
                events.push_back(std::move(route));
                render(16);
            }
            render(16);
        }
        if(single||multiHeld){
            std::cout<<"PHASE held\n"<<std::flush;
            phase.store(1);
            const unsigned channels=multiHeld?16:1;
            for(unsigned channel=0;channel<channels;++channel)
                events.emplace_back(synthLib::MidiEventSource::Host,uint8_t(0x90u+channel),uint8_t(50+channel),uint8_t(90),0);
            render(48);
            std::cout<<"PHASE released\n"<<std::flush;
            phase.store(2);
            for(unsigned channel=0;channel<channels;++channel)
                events.emplace_back(synthLib::MidiEventSource::Host,uint8_t(0x80u+channel),uint8_t(50+channel),uint8_t(0),0);
            render(16);
        }
        phase.store(3);
    }
    if((single||multiHeld)&&!(energy[1]>0))throw std::runtime_error("original held-note control remained silent");
    std::cout<<"{\"sample_rate\":"<<rate<<",\"scenario\":\""<<scenario
             <<"\",\"usb_configuration\":\""<<usb<<"\",\"usb_echoes\":"<<usbEchoes
             <<",\"analog_echo_parts\":"<<outputEchoes<<",\"energy\":";
    printValues(energy);
    std::cout<<",\"banks\":[";
    for(unsigned bank=0;bank<taps.size();++bank){
        if(bank)std::cout<<',';
        std::cout<<'[';
        for(unsigned window=0;window<taps[bank].observations.size();++window){
            if(window)std::cout<<',';
            const auto& entry=taps[bank].observations[window];
            std::cout<<"{\"frames\":"<<entry.frames<<",\"malformed\":"<<entry.malformed
                     <<",\"markers\":"<<entry.markers<<",\"frame_sizes\":";
            printValues(entry.frameSizes);
            std::cout<<",\"nonzero\":";printRows(entry.nonzero);
            std::cout<<",\"first_dma\":";printRows(entry.firstDMA);
            std::cout<<",\"last_dma\":";printRows(entry.lastDMA);
            std::cout<<",\"tx_dma_frames\":";printValues(entry.transmitRequests);
            std::cout<<",\"tx_dma_destinations\":";printValues(entry.matchingLaneDestinations);
            std::cout<<",\"first_port\":";printValues(entry.firstPort);
            std::cout<<",\"last_port\":";printValues(entry.lastPort);
            std::cout<<",\"vectors\":";printValues(entry.vectors);
            const auto& writeWindow=taps[bank].writes[window];
            std::cout<<",\"write_origins\":[";
            bool first=true;
            for(unsigned lane=0;lane<writeWindow.lanes.size();++lane)
                for(unsigned group=0;group<writeWindow.lanes[lane].size();++group){
                    const auto& site=writeWindow.lanes[lane][group];
                    if(!site.writes)continue;
                    if(!first)std::cout<<',';
                    printValues(std::array<unsigned,6>{{lane,group,site.writes,site.nonzero,site.firstAddress,site.lastAddress}});
                    first=false;
                }
            std::cout<<']';
            std::cout<<",\"first_cycles\":"<<entry.firstCycles<<",\"last_cycles\":"<<entry.lastCycles
                     <<",\"min_frame_cycles\":"<<(entry.frames>1?entry.minFrameCycles:0)
                     <<",\"max_frame_cycles\":"<<entry.maxFrameCycles<<'}';
        }
        std::cout<<']';
    }
    std::cout<<"]}\n";
} catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';return 1;
}
