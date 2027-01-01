#include "virion/ti2_canonical_esai_peer_link.hpp"
#include "../../tests/allocation_probe.hpp"
#include "virusLib/dspMultiTI.h"

#include <cstring>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>

namespace peer=virion::ti2::canonical_esai_peer_link;
using Original=virusLib::DspMultiTI;
using peer::Role;
using peer::Status;
using peer::esai::Bank;

namespace {
constexpr unsigned maxBlock=17;
int word(unsigned value){return int(dsp_lab::sign_extend(value&0xffffffu,24));}
unsigned bits(int value){return unsigned(value)&0xffffffu;}
unsigned bits(float value){
    unsigned result;
    static_assert(sizeof(result)==sizeof(value),"32-bit float required");
    std::memcpy(&result,&value,sizeof(value));return result;
}
template<class F> auto withoutAllocation(const F& call){
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto result=call();
    allocation_probe::trackAllocations=false;
    if(allocation_probe::allocations)throw std::runtime_error("peer path allocated");
    return result;
}
struct Check {
    std::unique_ptr<Original> original=std::make_unique<Original>();
    std::unique_ptr<peer::Transport<maxBlock>> native=std::make_unique<peer::Transport<maxBlock>>();
    std::array<std::array<peer::esai::Interface,2>,2> ports;
    peer::esai::DMA dma{{},true};
    Original::Esai1Out decoder;
    unsigned controls=0,pcm=0,frames=0,txWords=0,blocks=0,rollbacks=0,positive=0,sample=0;

    dsp56k::Esai& originalPort(Role role,Bank bank){
        auto& dsp=role==Role::master?static_cast<virusLib::DspSingle&>(*original):original->getDSP2();
        return bank==Bank::x?dsp.getPeriphX().getEsai():dsp.getPeriphY().getEsai();
    }
    peer::esai::Interface& nativePort(Role role,Bank bank){return ports[unsigned(role)][unsigned(bank)];}

    Check(){
        original->getPeriphX().getEsaiClock().setEnabled(false);
        original->getDSP2().getPeriphX().getEsaiClock().setEnabled(false);
        if(!native->resetCold()||native->pendingTo(Role::slave)!=512||native->pendingTo(Role::master))
            throw std::runtime_error("cold link prefill");
        peer::Receive empty;
        if(native->prepareYReceive(Role::master,{},empty)!=Status::inputUnavailable||empty.generation)
            throw std::runtime_error("cold missing slave data");
        ++rollbacks;
        for(auto role:{Role::master,Role::slave})for(auto bank:{Bank::x,Bank::y}){
            auto& reference=originalPort(role,bank);auto& port=nativePort(role,bank);
            const unsigned control=bank==Bank::x?0x200:0x400;
            if(port.prepareActualReset(bank,false,true,bank==Bank::y)!=peer::esai::Status::applied||
               port.writeTCCR(int(control))!=peer::esai::Status::applied||
               port.writeRCCR(int(control))!=peer::esai::Status::applied||
               port.writeTCR(0x3f,false,dma,{true,true}).status!=peer::esai::Status::applied||
               port.writeRCR(bank==Bank::y?15:0).status!=peer::esai::Status::applied)
                throw std::runtime_error("native ESAI slot setup");
            reference.writeTransmitClockControlRegister(control);
            reference.writeReceiveClockControlRegister(control);
            reference.writeTransmitControlRegister(0x3f);
            reference.writeReceiveControlRegister(bank==Bank::y?15:0);
        }
    }

    void transmit(Role role,Bank bank,unsigned serialIndex,unsigned slots){
        auto& reference=originalPort(role,bank);auto& port=nativePort(role,bank);
        const unsigned config=(slots-1)*0x200;
        if(reference.readTransmitClockControlRegister()!=config){
            reference.writeTransmitClockControlRegister(config);
            if(port.writeTCCR(int(config))!=peer::esai::Status::applied)
                throw std::runtime_error("TX slots");
        }
        for(unsigned slot=0;slot<slots;++slot){
            for(unsigned lane=0;lane<6;++lane){
                const auto value=role==Role::slave&&bank==Bank::y&&serialIndex==6&&slot==1&&lane==5?
                    word(0xedc987):word(0x1289a0+unsigned(role)*0x7d843+unsigned(bank)*0x66449+
                                           serialIndex*19937+slot*95311+lane*3343);
                if(port.writeTX(lane,value)!=peer::esai::Status::applied)
                    throw std::runtime_error("TX value");
                reference.writeTX(lane,bits(value));
            }
            const auto effect=port.transmitTick(dma,native->outputCapacity(role,bank));
            if(effect.status!=peer::esai::Status::applied||effect.effects.transmitFramePublished!=(slot+1==slots))
                throw std::runtime_error("TX port did not publish a real frame at its boundary");
            auto& queue=reference.getAudioOutputs();
            const auto oldCount=queue.size();
            reference.execTX();
            if(queue.size()!=oldCount+unsigned(effect.effects.transmitFramePublished))
                throw std::runtime_error("physical original TX boundary differs");
            if(effect.effects.transmitFramePublished){
                const auto& expected=queue[oldCount];
                const auto& captured=effect.effects.frame;
                if(expected.size()!=captured.count)throw std::runtime_error("physical TX slot count differs");
                for(unsigned i=0;i<captured.count;++i)for(unsigned lane=0;lane<6;++lane){
                    if(word(expected[i][lane])!=captured.slots[i][lane])
                        throw std::runtime_error("physical original TX word differs");
                    ++txWords;
                }
                ++frames;
            }
            peer::tick::Result tick;tick.status=peer::tick::Status::applied;
            tick.tx[unsigned(bank)]=effect.effects;
            if(withoutAllocation([&]{return native->publish(role,tick);})!=Status::applied)
                throw std::runtime_error("TX publication");
        }
    }

    void receive(Role role,unsigned serialIndex){
        auto& reference=originalPort(role,Bank::y);auto& port=nativePort(role,Bank::y);
        peer::esai::RxFrame adc;
        adc.count=serialIndex%4;adc.known=(1u<<adc.count)-1u;
        dsp56k::Esai::RxFrame input;
        input.resize(adc.count);
        for(unsigned slot=0;slot<adc.count;++slot)for(unsigned lane=0;lane<4;++lane){
            const auto value=word(0xfa2098+serialIndex*8491+slot*2003+lane*18713);
            adc.slots[slot][lane]=value;input[slot][lane]=bits(value);
        }
        const auto before=native->pendingTo(role);
        peer::Receive prepared;
        if(withoutAllocation([&]{return native->prepareYReceive(role,adc,prepared);})!=Status::applied||
           native->pendingTo(role)!=before)
            throw std::runtime_error("Y peer did not prepare a nonconsuming receive");
        reference.getAudioInputs().push_back(input);
        for(unsigned slot=0;slot<3;++slot){
            const auto effect=port.receiveTick(dma,slot?nullptr:&prepared.frame);
            if(effect.status!=peer::esai::Status::applied||effect.effects.receiveFrameConsumed!=(slot==0))
                throw std::runtime_error("RX port did not consume at slot zero");
            reference.execRX();
            for(unsigned lane=0;lane<4;++lane){
                const auto got=port.readRX(lane);
                const auto expect=word(reference.readRX(lane));
                if(!got||*got!=expect)throw std::runtime_error("physical original peer/ADC receive differs");
                ++controls;
            }
            peer::tick::Result tick;tick.status=peer::tick::Status::applied;tick.rx[1]=effect.effects;
            if(withoutAllocation([&]{return native->publish(role,tick,&prepared);})!=Status::applied||
               native->pendingTo(role)!=before-1)
                throw std::runtime_error("Y peer consumption order");
            if(!serialIndex&&!slot&&role==Role::slave){
                if(native->publish(role,tick,&prepared)!=Status::staleInput||native->pendingTo(role)!=before-1)
                    throw std::runtime_error("stale RX receipt consumed twice");
                ++rollbacks;
            }
        }
    }

    void render(unsigned count){
        std::array<peer::esai::TxFrame,maxBlock> master;
        std::array<peer::esai::TxFrame,maxBlock*2> slave;
        std::array<peer::stereo::Sample,maxBlock> pcmNative{};
        const auto savedAlignment=native->alignment();
        const auto demand=native->availableSamples();
        if(demand!=count||native->render(count,master.data(),master.size(),slave.data(),slave.size(),pcmNative.data(),count-1)!=Status::outputUnavailable||
           native->availableSamples()!=demand||native->alignment()!=savedAlignment)
            throw std::runtime_error("short host capacity drained packet data");
        ++rollbacks;
        if(count==maxBlock){
            peer::tick::Result redundant;redundant.status=peer::tick::Status::applied;
            redundant.tx[0].transmitFramePublished=true;
            redundant.tx[0].frame.count=2;redundant.tx[0].frame.known=3;
            redundant.tx[1].transmitFramePublished=true;
            redundant.tx[1].frame.count=3;redundant.tx[1].frame.known=7;
            const auto queued=native->pendingTo(Role::slave);
            if(native->outputCapacity(Role::master,Bank::x).available||
               native->publish(Role::master,redundant)!=Status::outputUnavailable||
               native->pendingTo(Role::slave)!=queued||native->availableSamples()!=demand)
                throw std::runtime_error("full host queue committed peer data");
            ++rollbacks;
        }
        if(withoutAllocation([&]{return native->render(count,master.data(),master.size(),slave.data(),slave.size(),pcmNative.data(),pcmNative.size());})!=Status::applied||
           native->availableSamples())
            throw std::runtime_error("exact block did not drain the physical packet queues");

        std::array<float,maxBlock> left{},right{},dummy{};
        std::array<float*,12> lanes;
        lanes.fill(dummy.data());lanes[4]=left.data();lanes[5]=right.data();
        originalPort(Role::master,Bank::x).processAudioOutputInterleaved(lanes.data(),count);
        const auto dryLeft=left;
        synthLib::TAudioOutputs outputs{};
        outputs.fill(dummy.data());outputs[0]=left.data();outputs[1]=right.data();
        decoder.processAudioOutput<float>(originalPort(Role::slave,Bank::y),count,outputs,0,{{4,22,5,23,34,16}});
        for(unsigned i=0;i<count;++i){
            if(bits(left[i])!=bits(pcmNative[i][0])||bits(right[i])!=bits(pcmNative[i][1]))
                throw std::runtime_error("dual-DSP primary PCM differs");
            positive+=bits(left[i])!=bits(dryLeft[i]);
            pcm+=2;
        }
        const auto before=pcmNative;
        if(native->render(1,master.data(),master.size(),slave.data(),slave.size(),pcmNative.data(),pcmNative.size())!=Status::inputUnavailable||
           pcmNative!=before)
            throw std::runtime_error("empty host queue published replacement audio");
        ++rollbacks;
        ++blocks;
    }
    void run(unsigned count){
        for(unsigned i=0;i<count;++i,++sample){
            transmit(Role::master,Bank::x,sample,2);
            for(unsigned offset=0;offset<2;++offset){
                const unsigned serial=sample*2+offset;
                transmit(Role::master,Bank::y,serial,serial==3?1:3);
                transmit(Role::slave,Bank::y,serial,3);
                receive(Role::master,serial);
                receive(Role::slave,serial);
            }
        }
        render(count);
    }

    using Board=peer::audio::State<8>;
    Board makeClockedBoard(Role role) {
        Board board;
        board.ports=ports[unsigned(role)];
        if(role==Role::slave){
            originalPort(role,Bank::x).writeTransmitControlRegister(0);
            if(board.ports[0].writeTCR(0,false,dma,{}).status!=peer::esai::Status::applied)
                throw std::runtime_error("unused slave X fixture port");
        }
        peer::audio::clock::Snapshot configuration;
        configuration.prepared=configuration.phaseKnown=configuration.ratioKnown=configuration.enabled=true;
        configuration.speedPercent=100;
        configuration.externalHz=12288000;
        configuration.speedHz=133120000;
        configuration.fixedPeriod=2;
        configuration.interfaceCount=2;
        configuration.interfaces[0].transmit=role==Role::master;
        configuration.interfaces[0].tx.divider=2;
        configuration.interfaces[1].transmit=configuration.interfaces[1].receive=true;
        if(board.serialClock.prepareActualRestart(configuration,{0,0,true,false})!=peer::audio::clock::Status::ready||
           board.dax.prepareActualConstruction()!=peer::audio::digital::Status::applied||
           board.interrupts.prepareActual({0,{0,3,peer::audio::irq::Processing::ordinary,false},true,true},
                                          nullptr,0,true)!=peer::audio::irq::Status::ready)
            throw std::runtime_error("native two-port clock setup");
        return board;
    }

    void clockedSlot(Board& board,Role role,unsigned tickIndex){
        const bool xActive=role==Role::master&&(tickIndex+1)%3==0;
        const unsigned xSlot=tickIndex/3%2;
        const unsigned ySlot=tickIndex%3;
        const unsigned serial=tickIndex/3;
        const unsigned tickTime=2*(tickIndex+1);
        const peer::audio::irq::Context context{tickTime,{0,3,peer::audio::irq::Processing::ordinary,false},true,true};
        peer::esai::RxFrame adc;
        peer::BoardInput input;
        input.yAdcInput=&adc;input.dma=dma;
        const auto pending=native->pendingTo(role);
        if(!ySlot){
            adc.count=serial%4;adc.known=(1u<<adc.count)-1u;
            for(unsigned slot=0;slot<adc.count;++slot)for(unsigned lane=0;lane<4;++lane)
                adc.slots[slot][lane]=word(0x7143a+serial*2003+slot*127+lane*33);
        }
        const auto stage=[&](Bank bank,unsigned slot){
            for(unsigned lane=0;lane<6;++lane){
                const auto value=role==Role::slave&&serial==6&&slot==1&&lane==5?
                    word(0xedc987):word(0x493a1+unsigned(role)*0x712c1+unsigned(bank)*0x53e32+
                                        tickIndex*15313+slot*2919+lane*24529);
                if(board.ports[unsigned(bank)].writeTX(lane,value)!=peer::esai::Status::applied)
                    throw std::runtime_error("clocked native TX write");
                originalPort(role,bank).writeTX(lane,bits(value));
            }
        };
        if(xActive)stage(Bank::x,xSlot);
        stage(Bank::y,ySlot);
        if(!pending&&!ySlot){
            const auto lastClock=board.serialClock.snapshot().lastClock;
            const auto txSlot=board.ports[1].snapshot().txSlot;
            const auto outgoing=native->pendingTo(role==Role::master?Role::slave:Role::master);
            const auto failed=native->serviceAudio(role,board,{tickTime,tickTime,true,false},context,input);
            if(failed||failed.peripheral.serialResult.interfaceStatus!=peer::esai::Status::blockedInput||
               board.serialClock.snapshot().lastClock!=lastClock||board.ports[1].snapshot().txSlot!=txSlot||
               native->pendingTo(role==Role::master?Role::slave:Role::master)!=outgoing)
                throw std::runtime_error("clocked peer underflow committed partial state");
            ++rollbacks;
            return;
        }
        std::array<std::size_t,2> originalFrames{};
        for(auto bank:{Bank::x,Bank::y})if(bank==Bank::y||xActive){
            auto& port=originalPort(role,bank);
            originalFrames[unsigned(bank)]=port.getAudioOutputs().size();
            port.execTX();
        }
        auto& y=originalPort(role,Bank::y);
        if(!ySlot){
            dsp56k::Esai::RxFrame frame;
            frame.resize(adc.count);
            for(unsigned slot=0;slot<adc.count;++slot)for(unsigned lane=0;lane<4;++lane)
                frame[slot][lane]=bits(adc.slots[slot][lane]);
            y.getAudioInputs().push_back(frame);
        }
        y.execRX();
        const auto result=withoutAllocation([&]{return native->serviceAudio(role,board,{tickTime,tickTime,true,false},context,input);});
        if(!result||result.peripheral.serialResult.clockResult.transmit!=(xActive?3u:2u)||
           result.peripheral.serialResult.clockResult.receive!=2||
           result.peripheral.serialResult.rx[1].receiveFrameConsumed!=!ySlot||
           result.peripheral.serialResult.tx[0].transmitFramePublished!=(xActive&&xSlot==1)||
           result.peripheral.serialResult.tx[1].transmitFramePublished!=(ySlot==2)||
           native->pendingTo(role)!=pending-unsigned(!ySlot))
            throw std::runtime_error("clocked native TX/RX publication order");
        for(auto bank:{Bank::x,Bank::y})if(bank==Bank::y||xActive){
            const auto at=unsigned(bank);
            const auto& captured=result.peripheral.serialResult.tx[at];
            const auto& output=originalPort(role,bank).getAudioOutputs();
            if(output.size()!=originalFrames[at]+unsigned(captured.transmitFramePublished))
                throw std::runtime_error("clocked original TX frame count differs");
            if(captured.transmitFramePublished){
                const auto& expected=output[originalFrames[at]];
                if(expected.size()!=captured.frame.count)throw std::runtime_error("clocked original slot count differs");
                for(unsigned slot=0;slot<captured.frame.count;++slot)for(unsigned lane=0;lane<6;++lane){
                    if(word(expected[slot][lane])!=captured.frame.slots[slot][lane])
                        throw std::runtime_error("clocked original TX word differs");
                    ++txWords;
                }
                ++frames;
            }
        }
        for(unsigned lane=0;lane<4;++lane){
            const auto value=board.ports[1].readRX(lane);
            if(!value||*value!=word(y.readRX(lane)))throw std::runtime_error("clocked original peer/ADC receive differs");
            ++controls;
        }
    }

    void runClocked(){
        auto master=makeClockedBoard(Role::master);
        auto slave=makeClockedBoard(Role::slave);
        clockedSlot(master,Role::master,0);
        for(unsigned tick=0;tick<3;++tick)clockedSlot(slave,Role::slave,tick);
        for(const auto count:{1u,7u,16u,2u,5u}){
            for(unsigned i=0;i<count*6;++i){
                clockedSlot(master,Role::master,sample);
                clockedSlot(slave,Role::slave,sample+3);
                ++sample;
            }
            render(count);
        }
        if(!positive||!native->alignment())throw std::runtime_error("clocked peer never contributed to the primary output");
    }

    void verifyReset(){
        peer::Receive stale;
        if(native->prepareYReceive(Role::slave,{},stale)!=Status::applied||!native->resetCold()||native->alignment()||
           native->pendingTo(Role::master)||native->pendingTo(Role::slave)!=512)
            throw std::runtime_error("peer cold reset history");
        peer::tick::Result effect;effect.status=peer::tick::Status::applied;effect.rx[1].receiveFrameConsumed=true;
        if(native->publish(Role::slave,effect,&stale)!=Status::staleInput||native->pendingTo(Role::slave)!=512)
            throw std::runtime_error("old receive receipt survived cold reset");
        ++rollbacks;
    }
};
} // namespace

int main(int argc,char** argv) try {
    auto test=std::make_unique<Check>();
    const bool clocked=argc==2&&std::string_view(argv[1])=="clocked";
    if(clocked)test->runClocked();
    else {
        test->run(1);test->run(7);
        for(unsigned i=0;i<20;++i)test->run(maxBlock);
        test->run(3);
        if(test->sample<=256||!test->positive||!test->native->alignment())
            throw std::runtime_error("missing delayed control or additive PCM coverage");
    }
    test->verifyReset();
    std::cout<<"PASS TI2 dual-DSP callback peer and primary queue"<<(clocked?" (clocked)":"")
             <<" RX_words="<<test->controls<<" stereo_words="<<test->pcm
             <<" physical_TX_frames="<<test->frames<<" physical_TX_words="<<test->txWords<<" host_blocks="<<test->blocks
             <<" additive_samples="<<test->positive<<" rollback_controls="<<test->rollbacks
             <<" native_allocations=0 max_error=0\n";
} catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';return 1;
}
