#include "virion/ti2_canonical_stereo_output.hpp"
#include "../../tests/allocation_probe.hpp"
#include "virusLib/dspMultiTI.h"

#include <cstring>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>

namespace stereo=virion::ti2::canonical_stereo_output;
using Original=virusLib::DspMultiTI;
using Frame=stereo::Frame;
const int marker=int(dsp_lab::sign_extend(0xedc987u,24));

static unsigned bits(float sample) {
    unsigned word;
    static_assert(sizeof(word)==sizeof(sample),"32-bit float required");
    std::memcpy(&word,&sample,sizeof(word));
    return word;
}

static void push(dsp56k::Esai& esai,const Frame& native) {
    dsp56k::Esai::TxFrame original;
    original.resize(native.count);
    for(unsigned slot=0;slot<native.count;++slot)
        for(unsigned lane=0;lane<6;++lane)
            original[slot][lane]=unsigned(native.slots[slot][lane])&0xffffffu;
    esai.getAudioOutputs().push_back(original);
}

int main() {
    try {
        std::mt19937 random(0x56362);
        auto masterPort=std::make_unique<dsp56k::Peripherals56362>(nullptr);
        auto slavePort=std::make_unique<dsp56k::Peripherals56367>();
        auto& master=masterPort->getEsai();
        auto& slave=slavePort->getEsai();
        std::uint64_t checks=0,combined=0,aboveOne=0;
        unsigned blocks=0,rollbacks=0,restarts=0;
        const auto generated=[&](){
            const int value=int(dsp_lab::sign_extend(random()&0xffffffu,24));
            return value==marker?value+1:value;
        };
        const auto makeFrame=[&](unsigned slots) {
            Frame frame;
            frame.count=slots;frame.known=(1u<<slots)-1u;
            for(unsigned slot=0;slot<slots;++slot)
                for(auto& value:frame.slots[slot])value=generated();
            return frame;
        };
        for(unsigned lanePhase=0;lanePhase<36;++lanePhase) {
            stereo::Decoder native;
            Original::Esai1Out original;
            const auto render=[&](unsigned samples,int position,int distractor,std::optional<unsigned> alignment,bool harder) {
                std::vector<Frame> fromMaster(samples),fromSlave(samples*2);
                for(auto& frame:fromMaster)frame=makeFrame(2);
                for(auto& frame:fromSlave)frame=makeFrame(3);
                const auto mark=[&](unsigned flat){
                    fromSlave.at(flat/18).slots.at((flat%18)/6).at(flat%6)=marker;
                };
                if(position>=0)mark(unsigned(position));
                if(distractor>=0)mark(unsigned(distractor));
                std::vector<stereo::Sample> candidate(samples,{{42.0f,-42.0f}});
                std::vector<float> left(samples),right(samples),dummy(samples);
                const stereo::Block input{fromMaster.data(),samples,fromSlave.data(),samples*2u};
                if(harder){
                    // Reject a truncated slave block, insufficient output,
                    // and a late invalid input after established alignment.
                    const auto before=candidate;
                    const auto saved=native.alignment();
                    auto shortInput=input;
                    --shortInput.slaveCount;
                    if(native.process(shortInput,candidate.data(),samples)!=stereo::Status::invalidGeometry||
                       native.process(input,candidate.data(),samples-1)!=stereo::Status::outputCapacity)
                        throw std::runtime_error("Invalid geometry/capacity accepted");
                    const auto last=fromSlave.back();
                    fromSlave.back().known&=~4u;
                    if(native.process(input,candidate.data(),samples)!=stereo::Status::unknownWords)
                        throw std::runtime_error("Unknown slave slot accepted");
                    fromSlave.back()=last;
                    const auto masterLast=fromMaster.back();
                    fromMaster.back().slots[1][2]=0x800000;
                    if(native.process(input,candidate.data(),samples)!=stereo::Status::unknownWords)
                        throw std::runtime_error("Invalid signed24 word accepted");
                    fromMaster.back()=masterLast;
                    if(native.process({},nullptr,0)!=stereo::Status::applied||
                       native.alignment()!=saved||candidate!=before)
                        throw std::runtime_error("Failed block consumed state or published samples");
                    rollbacks+=4;
                }
                for(const auto& frame:fromMaster)push(master,frame);
                for(const auto& frame:fromSlave)push(slave,frame);
                allocation_probe::allocations=0;
                allocation_probe::trackAllocations=true;
                const auto returned=native.process(input,candidate.data(),candidate.size());
                allocation_probe::trackAllocations=false;
                if(returned!=stereo::Status::applied||allocation_probe::allocations||native.alignment()!=alignment)
                    throw std::runtime_error("Native stereo link or alignment");

                std::array<float*,12> lanes;
                lanes.fill(dummy.data());
                lanes[4]=left.data();lanes[5]=right.data();
                master.processAudioOutputInterleaved(lanes.data(),samples);
                synthLib::TAudioOutputs outputs{};
                outputs.fill(dummy.data());
                outputs[0]=left.data();outputs[1]=right.data();
                // Call the original, independently compiled master-DAC
                // supplement with the main-pair indices from processAudioTI.
                original.processAudioOutput<float>(slave,samples,outputs,0,{{4,22,5,23,34,16}});
                if(!master.getAudioOutputs().empty()||!slave.getAudioOutputs().empty())
                    throw std::runtime_error("Original ESAI outputs not consumed");
                for(unsigned i=0;i<samples;++i) {
                    for(unsigned channel=0;channel<2;++channel) {
                        const auto actual=channel?right[i]:left[i];
                        const auto expected=candidate[i][channel];
                        ++checks;
                        if(bits(expected)!=bits(actual)) {
                            std::cerr<<"Wire phase "<<lanePhase<<" block "<<blocks<<" sample "<<i
                                     <<" channel "<<channel<<" native "<<std::hex<<bits(expected)
                                     <<" original "<<bits(actual)<<'\n';
                            throw std::runtime_error("Stereo PCM mismatch");
                        }
                        const auto dry=dsp56k::dsp2sample<float>(unsigned(fromMaster[i].slots[channel][2])&0xffffffu);
                        combined+=bits(actual)!=bits(dry);
                        aboveOne+=actual>1.0f||actual< -1.0f;
                    }
                }
                ++blocks;
            };
            const auto wirePosition=[](unsigned phase){return int((phase+11)%36);};
            const unsigned moved=(lanePhase+18)%36;
            render(1,-1,-1,{},false);
            render(9,8*36+wirePosition(lanePhase),-1,lanePhase,false);
            render(1,-1,wirePosition((lanePhase+1)%36),lanePhase,true);
            render(31,30*36+wirePosition(moved),wirePosition((lanePhase+2)%36),moved,false);
            render(128,-1,-1,moved,true);
            render(257,256*36+wirePosition(lanePhase),-1,lanePhase,false);
            native.reset();
            original=Original::Esai1Out{};
            ++restarts;
            render(1,-1,-1,{},false);
            render(1,wirePosition(moved),-1,moved,false);
        }
        if(!combined||!aboveOne||rollbacks!=288||restarts!=36)
            throw std::runtime_error("Incomplete stereo qualification");
        std::cout<<"PASS original TI2 standalone stereo transport"
                 <<" phases=36 blocks="<<blocks<<" resets="<<restarts<<" rollbacks="<<rollbacks
                 <<" channel_words="<<checks<<" slave_contributions="<<combined
                 <<" unclipped_overrange_words="<<aboveOne<<" native_allocations=0 max_error=0\n";
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
