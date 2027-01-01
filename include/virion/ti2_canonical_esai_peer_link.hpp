#pragma once

#include "ti2_canonical_audio_peripherals.hpp"
#include "ti2_canonical_stereo_output.hpp"
#include <dsp_lab/runtime_fixed_fifo.hpp>
#include <algorithm>

namespace virion::ti2::canonical_esai_peer_link {
namespace esai=canonical_esai_interface;
namespace tick=canonical_esai_full_clock;
namespace stereo=canonical_stereo_output;
namespace audio=canonical_audio_peripherals;

enum class Role : unsigned {master,slave};
enum class Status {applied,unprepared,invalidFrame,inputUnavailable,outputUnavailable,staleInput};

struct Receive {
    esai::RxFrame frame;
    Role receiver=Role::master;
    std::uint64_t generation=0,ordinal=0;
};

struct BoardInput {
    const esai::RxFrame* xInput=nullptr;
    const esai::RxFrame* yAdcInput=nullptr;
    esai::OutputCapacity slaveXOutput{};
    audio::digital::Capacity digitalOutput{};
    esai::DMA dma{};
};

struct BoardResult {
    Status transport=Status::unprepared;
    audio::Result peripheral{};
    explicit operator bool() const noexcept {
        return transport==Status::applied&&bool(peripheral);
    }
};

// Retained TI2 dual-role wiring for an already admitted board tick. No CPU,
// peripheral deadline, callback wake-up, or missing RX data is inferred.
// One owner serializes requests. A board caller prepares actual input and
// output capacity, executes its tick provisionally, and commits the returned
// effects only once. Slave X and master Y host output channels other than the
// control link belong to the caller outside this main-pair adapter.
template<std::size_t SamplesPerBlock>
class Transport {
    static_assert(SamplesPerBlock>0&&SamplesPerBlock<=8192,"supported TI2 formatter block size");
    static constexpr unsigned masterDelay=512;
    static constexpr unsigned controlCapacity=8192;
    using Control=std::array<esai::Word,2>;
    using Slot=std::array<esai::Word,6>;
    template<std::size_t Slots> using Packet=std::array<Slot,Slots>;
    std::array<dsp_lab::runtime::FixedFifo<Control,controlCapacity>,2> outgoing_;
    dsp_lab::runtime::FixedFifo<Packet<2>,SamplesPerBlock> masterAudio_;
    dsp_lab::runtime::FixedFifo<Packet<3>,2*SamplesPerBlock> slaveAudio_;
    stereo::Decoder decoder_;
    std::array<std::uint64_t,2> consumed_{};
    std::uint64_t generation_=0;

    static bool valid(Role role) noexcept {return role==Role::master||role==Role::slave;}
    static unsigned index(Role role) noexcept {return unsigned(role);}
    static bool geometry(const esai::TxFrame& frame,unsigned slots) noexcept {
        return frame.count==slots&&frame.complete(slots)&&frame.valid();
    }
    template<std::size_t Slots> static Packet<Slots> pack(const esai::TxFrame& frame) noexcept {
        Packet<Slots> packet;
        for(unsigned i=0;i<Slots;++i)packet[i]=frame.slots[i];
        return packet;
    }
    template<std::size_t Slots> static void unpack(const Packet<Slots>& packet,esai::TxFrame& frame) noexcept {
        frame={};frame.count=Slots;frame.known=(1u<<Slots)-1u;
        for(unsigned i=0;i<Slots;++i)frame.slots[i]=packet[i];
    }

public:
    bool resetCold() noexcept {
        if(generation_==std::uint64_t(-1))return false;
        ++generation_;
        for(auto& link:outgoing_)link.clear();
        for(unsigned i=0;i<masterDelay;++i)outgoing_[index(Role::master)].push({});
        masterAudio_.clear();slaveAudio_.clear();decoder_.reset();consumed_.fill(0);
        return true;
    }

    std::size_t pendingTo(Role receiver) const noexcept {
        return generation_&&valid(receiver)?outgoing_[index(receiver)^1u].size():0;
    }
    std::size_t availableSamples() const noexcept {
        return std::min(masterAudio_.size(),slaveAudio_.size()/2);
    }
    std::optional<std::size_t> alignment() const noexcept {return decoder_.alignment();}

    // The real Y connector pads a short caller-supplied ADC frame and puts
    // the peer's slot 1 pair in receive slot 0. Peek only. The ADC caller and
    // the control link advance on the actual receiveFrameConsumed effect.
    Status prepareYReceive(Role receiver,const esai::RxFrame& adc,Receive& output) const noexcept {
        if(!generation_||!valid(receiver))return Status::unprepared;
        if(!adc.valid()||!adc.complete(adc.count)||adc.count>3)return Status::invalidFrame;
        Control words{};
        if(!outgoing_[index(receiver)^1u].peek(words))return Status::inputUnavailable;
        Receive next;
        next.frame.count=3;next.frame.known=7;
        for(unsigned i=0;i<adc.count;++i)next.frame.slots[i]=adc.slots[i];
        next.frame.slots[0][0]=words[0];next.frame.slots[0][1]=words[1];
        next.receiver=receiver;next.generation=generation_;next.ordinal=consumed_[index(receiver)];
        output=next;return Status::applied;
    }

    esai::OutputCapacity outputCapacity(Role sender,esai::Bank bank) const noexcept {
        if(!generation_||!valid(sender))return {};
        if(bank==esai::Bank::y)
            return {true,!outgoing_[index(sender)].full()&&(sender==Role::master||!slaveAudio_.full())};
        if(bank==esai::Bank::x&&sender==Role::master)return {true,!masterAudio_.full()};
        return {};
    }

    // The returned input borrows the caller's receive token until the board
    // step has either published or rolled back its effects.
    Status prepareAudio(Role role,const BoardInput& input,Receive& receive,
                        audio::Input& peripheral) const noexcept {
        if(!generation_||!valid(role))return Status::unprepared;
        const bool ready=input.yAdcInput&&prepareYReceive(role,*input.yAdcInput,receive)==Status::applied;
        peripheral.serialInput.receive={input.xInput,ready?&receive.frame:nullptr};
        peripheral.serialInput.output={
            role==Role::master?outputCapacity(role,esai::Bank::x):input.slaveXOutput,
            outputCapacity(role,esai::Bank::y)};
        peripheral.serialInput.dma=input.dma;
        peripheral.digitalOutput=input.digitalOutput;
        return Status::applied;
    }

    // Only accepted complete native tick effects enter the wire and output
    // FIFOs. Capacity and the pending receive token are checked before any
    // FIFO changes, including when master X and Y publish in the same tick.
    Status publish(Role role,const tick::Result& effect,const Receive* prepared=nullptr) noexcept {
        if(!generation_||!valid(role))return Status::unprepared;
        if(effect.status!=tick::Status::applied)return Status::invalidFrame;
        const unsigned at=index(role);
        auto& outgoing=outgoing_[at];
        auto& incoming=outgoing_[at^1u];
        const bool primaryMaster=role==Role::master&&effect.tx[0].transmitFramePublished;
        const bool publishY=effect.tx[1].transmitFramePublished;
        const bool primarySlave=role==Role::slave&&publishY;
        const bool receiveY=effect.rx[1].receiveFrameConsumed;
        const auto& y=effect.tx[1].frame;
        if((primaryMaster&&!geometry(effect.tx[0].frame,2))||
           (primarySlave&&!geometry(y,3))||
           (publishY&&(!y.valid()||!y.complete(y.count)||y.count>3)))return Status::invalidFrame;
        if((primaryMaster&&masterAudio_.full())||(primarySlave&&slaveAudio_.full())||
           (publishY&&outgoing.full()))return Status::outputUnavailable;
        Control head{};
        if(receiveY){
            if(!incoming.peek(head))return Status::inputUnavailable;
            if(!prepared||prepared->receiver!=role||prepared->generation!=generation_||
               prepared->ordinal!=consumed_[at]||consumed_[at]==std::uint64_t(-1)||
               prepared->frame.slots[0][0]!=head[0]||prepared->frame.slots[0][1]!=head[1])
                return Status::staleInput;
        }
        if(primaryMaster)masterAudio_.push(pack<2>(effect.tx[0].frame));
        if(publishY)outgoing.push(y.count>1?Control{{y.slots[1][0],y.slots[1][1]}}:Control{});
        if(primarySlave)slaveAudio_.push(pack<3>(y));
        if(receiveY){incoming.pop(head);++consumed_[at];}
        return Status::applied;
    }

    // Service one selected board at its actual CPU boundary. Master X and
    // slave Y feed the primary formatter. Y RX consumes its peer token only
    // when the real interface reaches slot zero. X RX, slave X TX and DAX
    // belong to the caller; its capacities apply to the same transaction.
    template<std::size_t Capacity>
    BoardResult serviceAudio(Role role,audio::State<Capacity>& board,
                             const audio::clock::Counters& counters,const audio::irq::Context& context,
                             const BoardInput& input) noexcept {
        BoardResult result;
        Receive yReceive;
        audio::Input peripheral;
        result.transport=prepareAudio(role,input,yReceive,peripheral);
        if(result.transport!=Status::applied)return result;

        auto next=board;
        result.peripheral=audio::service(next,counters,context,peripheral);
        if(!result.peripheral)return result;
        result.transport=publish(role,result.peripheral.serialResult,&yReceive);
        if(result.transport==Status::applied)board=next;
        return result;
    }

    // Drain the same block geometry as the original formatter. Its marker
    // search must see the complete block before publishing any samples.
    // Scratch and output are disjoint caller-owned buffers. Publication only
    // enqueues valid 2/3-slot packets, so the validated block cannot fail the
    // decoder after dequeue. No sample is made from an unmatched peer frame.
    Status render(std::size_t samples,esai::TxFrame* masterScratch,std::size_t masterCapacity,
                  esai::TxFrame* slaveScratch,std::size_t slaveCapacity,
                  stereo::Sample* output,std::size_t outputCapacity) noexcept {
        if(!generation_)return Status::unprepared;
        if(!samples)return Status::applied;
        if(samples>SamplesPerBlock||!masterScratch||!slaveScratch||!output||samples>masterCapacity||
           2*samples>slaveCapacity||samples>outputCapacity)return Status::outputUnavailable;
        if(samples>availableSamples())return Status::inputUnavailable;
        for(std::size_t i=0;i<samples;++i){
            Packet<2> master;Packet<3> slave;
            masterAudio_.pop(master);unpack(master,masterScratch[i]);
            slaveAudio_.pop(slave);unpack(slave,slaveScratch[2*i]);
            slaveAudio_.pop(slave);unpack(slave,slaveScratch[2*i+1]);
        }
        const stereo::Block block{masterScratch,samples,slaveScratch,2*samples};
        return decoder_.process(block,output,outputCapacity)==stereo::Status::applied?
            Status::applied:Status::invalidFrame;
    }
};
}
