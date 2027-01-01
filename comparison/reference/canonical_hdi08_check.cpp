#include <virion/ti2_canonical_hdi08.hpp>
#include <virion/ti2_canonical_irq_arbitration.hpp>
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/interrupts.h"

#include <algorithm>
#include <array>
#include <iostream>
#include <limits>
#include <memory>
#include <stdexcept>

namespace hdi=virion::ti2::canonical_hdi08;
namespace irq=virion::ti2::canonical_irq_arbitration;
using namespace dsp56k;

namespace {
constexpr unsigned ordinary=0x1000;
static_assert(!g_useJIT,"Matching interpreter reference required");
static_assert(hdi::rxVector==Vba_HostReceiveDataFull&&hdi::txVector==Vba_HostTransmitDataEmpty);
static_assert(hdi::idleDelay==IPeripherals::MaxDelayCycles);

void require(bool condition,const char* description){
    if(!condition)throw std::runtime_error(description);
}

struct Probe {
    DefaultMemoryValidator validator;
    Peripherals56367 y;
    Peripherals56362 x{&y};
    Memory memory{validator,0x100000,0x100000,0x20000};
    std::unique_ptr<DSP> dsp=std::make_unique<DSP>(memory,&x,&y);
    HDI08& original=x.getHDI08();
    hdi::Port native;
    hdi::DMA noDMA{{},true};
    std::uint64_t comparisons=0;
    unsigned hostChanges=0,receivePops=0,transmitWrites=0,pinWrites=0;
    unsigned txRequests=0,wakeChanges=0,irqsObserved=0;
    TWord lastPins=0;

    Probe(){
        memory.set(MemArea_P,hdi::rxVector,0x246000); // MOVE #$60,X0
        memory.set(MemArea_P,hdi::rxVector+1,0);     // NOP witness
        memory.set(MemArea_P,hdi::txVector,0x246200); // MOVE #$62,X0
        memory.set(MemArea_P,hdi::txVector+1,0);
        for(unsigned i=0;i<2048;++i)memory.set(MemArea_P,ordinary+i,0);
        dsp->setPC(ordinary);
        require(dsp->writeReg(Reg_SR,TReg24(0x300)),"mask original DSP IRQ");
        original.setHostStateChangedCallback([&]{++hostChanges;});
        original.setReadRxCallback([&]{++receivePops;});
        original.setWriteTxCallback([&]{++transmitWrites;});
        original.setWriteHDRCallback([&](TWord pins){++pinWrites;lastPins=pins;});
        hdi::Snapshot actual;
        actual.prepared=true;
        actual.status=hdi::Word(x.read(hdi::hsr,Nop));
        actual.data=hdi::Word(x.read(hdi::hdr,Nop));
        actual.direction=hdi::Word(x.read(hdi::hddr,Nop));
        actual.control=hdi::Word(x.read(hdi::hcr,Nop));
        actual.portControl=hdi::Word(x.read(hdi::hpcr,Nop));
        equal(native.prepareActual(actual,nullptr,0,nullptr,0),hdi::Status::applied,"HDI reset evidence");
        equal(actual.status,2,"documented reset HTDE");
    }

    template<class A,class B> void equal(A actual,B expected,const char* description){
        ++comparisons;
        if(std::uint64_t(actual)!=std::uint64_t(expected)){
            std::cerr<<description<<" actual=0x"<<std::hex<<std::uint64_t(actual)
                     <<" expected=0x"<<std::uint64_t(expected)<<std::dec<<'\n';
            throw std::runtime_error(description);
        }
    }
    std::uint64_t now() const noexcept {return dsp->getInstructionCounter();}
    static unsigned bits(hdi::Word value) noexcept {return unsigned(value)&0xffffffu;}
    void queueCounts(){
        equal(native.rxCount(),original.rxData().size(),"receive occupancy");
        equal(native.txCount(),original.txData().size(),"transmit occupancy");
    }
    void events(const hdi::Access& result,std::uint64_t before,
                unsigned hosts,unsigned pops,unsigned pushes,unsigned pins){
        equal(result.status,hdi::Status::applied,"accepted HDI access");
        if(result.wakeAt)equal(*result.wakeAt,now(),"exact wake epoch");
        const auto expected=result.wakeAt?std::min(before,*result.wakeAt):before;
        equal(x.getTargetClock(),expected,"board minimum wake target");
        wakeChanges+=expected<before;
        equal(result.hostStateChanged,hostChanges-hosts,"host change notification");
        equal(result.receivePopped,receivePops-pops,"receive pop notification");
        equal(result.transmitWritten,transmitWrites-pushes,"transmit write notification");
        equal(result.pinsWritten.has_value(),pinWrites-pins,"HDR notification");
        if(result.pinsWritten)equal(bits(*result.pinsWritten),lastPins,"HDR pin word");
        queueCounts();
    }
    template<class Apply> hdi::Access observe(const Apply& operation){
        const auto before=x.getTargetClock();
        const unsigned hosts=hostChanges, pops=receivePops, pushes=transmitWrites, pins=pinWrites;
        const auto result=operation();
        events(result,before,hosts,pops,pushes,pins);
        return result;
    }
    void write(unsigned address,TWord word){
        observe([&]{
            x.write(address,word);
            return native.write(hdi::Space::x,address,hdi::Word(dsp_lab::sign_extend(word,24)),now());
        });
    }
    TWord read(unsigned address,Instruction instruction=Nop,hdi::RxRead mode=hdi::RxRead::pop){
        const auto result=observe([&]{
            const auto expected=x.read(address,instruction);
            auto out=native.read(hdi::Space::x,address,now(),mode);
            require(out.value.has_value(),"HDI read data");
            equal(bits(*out.value),expected,"original HDI read");
            return out;
        });
        return bits(*result.value);
    }
    void enqueue(const TWord* words,std::size_t count){
        observe([&]{original.writeRX(words,count);return native.enqueueRX(now(),words,count);});
    }
    void clear(){
        observe([&]{original.clearRX();return native.clearRX(now());});
    }
    void takeTX(){
        observe([&]{
            require(original.hasTX(),"original TX word required");
            const auto expected=original.readTX();
            const auto result=native.dequeueTX();
            require(result.value.has_value(),"native TX word required");
            equal(bits(*result.value),expected,"host TX FIFO order");
            return result;
        });
    }
    void advanceTo(std::uint64_t target){
        require(target>=now(),"retired instruction target");
        x.resetDelayCycles(now(),IPeripherals::MaxDelayCycles);
        while(now()<target)dsp->execInterpreter();
        equal(now(),target,"ordinary retired instructions");
    }
    hdi::Tick visit(std::optional<unsigned> expected){
        const auto originalTarget=x.getTargetClock();
        const auto delay=original.exec();
        const auto result=native.exec(now(),noDMA);
        equal(result.status,hdi::Status::applied,"HDI exec admission");
        equal(result.nextVisitAt,now()+delay,"HDI next service target");
        equal(x.getTargetClock(),originalTarget,"service returns hint without overwriting board clock");
        equal(result.vector.value_or(0),expected.value_or(0),"HDI vector");
        if(result.vector){
            require(dsp->hasPendingInterrupt(*result.vector),"original DSP vector pending");
            if(*result.vector==hdi::txVector)++txRequests;
        }
        queueCounts();
        return result;
    }
    void drain(const unsigned* expected,std::size_t count){
        require(dsp->writeReg(Reg_SR,TReg24(0)),"unmask original DSP IRQ");
        x.resetDelayCycles(now(),IPeripherals::MaxDelayCycles);
        unsigned found=0;
        for(unsigned attempt=0;dsp->hasPendingInterrupts()&&attempt<12;++attempt){
            require(dsp->writeReg(Reg_X0,TReg24(0)),"clear vector witness");
            dsp->execInterpreter();
            TReg24 value;
            require(dsp->readReg(Reg_X0,value),"read vector witness");
            if(value.var){
                require(found<count,"unexpected duplicate queue entry");
                equal(value.var>>16,expected[found++],"original IRQ dispatch order");
                ++irqsObserved;
            }
        }
        equal(found,count,"original delivered IRQ count");
        require(!dsp->hasPendingInterrupts(),"original pending queue drained");
        require(dsp->writeReg(Reg_SR,TReg24(0x300)),"remask original DSP IRQ");
    }
};

void check(Probe& p){
    static_assert(hdi::queueCapacity==8192);
    using hdi::Space;
    const TWord receive[]{0xaa123456,0xffffff,0x1};
    p.x.resetDelayCycles(p.now(),1024);
    p.write(hdi::hddr,0xabcd);
    p.write(hdi::hdr,0x8000);
    p.write(hdi::hsr,0xffff);
    p.equal(p.read(hdi::hsr),2u,"HSR is read-only");
    p.equal(p.read(hdi::hdr),0x8000u,"retained HDR role latch");
    p.equal(p.read(hdi::hddr),0xabcdu,"HDDR is independent of HDR");
    p.write(hdi::hcr,3);
    p.write(hdi::hotx,0x12ff00);
    p.write(hdi::hotx,0xee0102);
    p.enqueue(receive,std::size(receive));
    p.equal(p.visit({}).nextVisitAt,hdi::idleDelay,"disabled HEN delay");
    p.write(hdi::hpcr,0x40);
    p.equal(p.read(hdi::hpcr),0x40u,"HPCR enable readback");
    p.advanceTo(199);
    p.equal(p.visit({}).nextVisitAt,200u,"RX pacing takes precedence over TX");
    require(!p.dsp->hasPendingInterrupts(),"no early interrupt");
    require(!p.x.getDMA().hasTrigger(DmaChannel::RequestSource::HostReceiveData)&&
            !p.x.getDMA().hasTrigger(DmaChannel::RequestSource::HostTransmitData),"actual HDI DMA closure");
    p.advanceTo(200);

    irq::Arbiter<8,irq::PeripheralSources> arbiter;
    const irq::Context masked{p.now(),{0,3,irq::Processing::ordinary,false},true,true};
    p.equal(arbiter.prepareActual(masked,nullptr,0,true),irq::Status::ready,"HDI IRQ arbitration setup");
    require(arbiter.before(masked).executePeripherals,"actual peripheral prelude admitted");
    const auto publish=[&](unsigned vector,irq::Status expected){
        const auto tick=p.visit(vector);
        p.equal(arbiter.publish(*tick.vector,irq::Publication::peripheralAfterPrelude,masked),
                expected,"native IRQ arbitration");
        return tick;
    };
    p.equal(publish(hdi::rxVector,irq::Status::queued).nextVisitAt,200u,"RX requests immediate recheck");
    p.equal(publish(hdi::txVector,irq::Status::queued).nextVisitAt,200u+hdi::idleDelay,"TX uses idle deadline");
    publish(hdi::txVector,irq::Status::coalesced);
    publish(hdi::txVector,irq::Status::coalesced);
    p.visit({});
    p.equal(arbiter.pendingCount(),2u,"masked queue coalesces TX");
    std::array<unsigned,2> expected{};
    for(unsigned i=0;i<expected.size();++i){
        const auto request=arbiter.pendingAt(i);
        require(request.has_value(),"native queued request");
        p.equal(request->eligibleAt,201u,"peripheral publication enters next prelude");
        expected[i]=request->vector;
    }
    p.equal(p.read(hdi::hsr),3u,"RX full with TX service status independent of host drain");
    for(const auto op:{Btst_pp,Btst_D,Btst_qq,Btst_ea,Btst_aa}){
        p.equal(p.read(hdi::horx,op,hdi::RxRead::bitTest),0x123456u,"BIT TEST leaves RX word");
        require(p.native.snapshot().waitingForReceive,"BIT TEST leaves waiting RX IRQ");
    }
    p.drain(expected.data(),expected.size());
    p.takeTX();
    p.takeTX();
    p.equal(p.native.dequeueTX().status,hdi::Status::blocked,"empty host TX stays unavailable");
    p.equal(p.read(hdi::horx),0x123456u,"first destructive RX read");
    p.equal(p.visit({}).nextVisitAt,400u,"RX pace from the last request");

    p.advanceTo(400);
    p.visit(hdi::rxVector);
    p.clear();
    p.enqueue(receive,1);
    p.visit({});
    require(p.native.snapshot().waitingForReceive,"clear and refill retain outstanding RX");
    p.clear();
    p.equal(p.read(hdi::horx,Btst_D,hdi::RxRead::bitTest),0u,"empty RX read clears outstanding service");
    p.enqueue(receive,1);
    p.equal(p.visit({}).nextVisitAt,600u,"empty receive clears latch, preserves pace");
    p.drain(expected.data(),1);

    require(p.original.needsToWaitForHostFlags(1,0),"original active RX defers flag transition");
    p.equal(p.native.setHostFlagsWhenReady(true,false),hdi::Status::blocked,"blocked flag transition");
    p.read(hdi::horx);
    p.original.setHostFlagsWithWait(1,0);
    p.equal(p.native.setHostFlagsWhenReady(true,false),hdi::Status::applied,"apply direct host flags");
    p.write(hdi::hsr,0);
    p.equal(p.read(hdi::hsr),10u,"DSP write cannot clear host HF0");
    p.original.setPendingHostFlags01(0x10);
    p.equal(p.native.latchHostFlags(false,true),hdi::Status::applied,"queue host flag pulse");
    p.equal(p.native.latchHostFlags(false,false),hdi::Status::blocked,"preserve unread pulse");
    p.equal(p.read(hdi::hsr),18u,"consume host flag latch");
    p.original.setPendingHostFlags01(0);
    p.equal(p.native.latchHostFlags(false,false),hdi::Status::applied,"queue following host flag edge");
    p.equal(p.read(hdi::hsr),2u,"separate pulse edge");

    p.enqueue(receive,std::size(receive));
    p.write(hdi::hotx,0xa00001);
    p.original.setPendingHostFlags01(8);
    p.equal(p.native.latchHostFlags(true,false),hdi::Status::applied,"latch before reset");
    p.original.reset();
    p.equal(p.native.resetRegisters(),hdi::Status::applied,"HDI software reset");
    p.equal(p.read(hdi::hcr),0u,"HCR reset");
    p.equal(p.read(hdi::hpcr),0u,"HPCR reset");
    p.equal(p.read(hdi::hdr),0x8000u,"HDR survives reset");
    p.equal(p.read(hdi::hddr),0u,"HDDR reset");
    p.equal(p.read(hdi::hsr),11u,"pending flag and RX survive reset");
    p.takeTX();
    p.clear();

    p.x.resetDelayCycles(p.now(),0);
    p.write(hdi::hpcr,0x40);
    p.write(hdi::hcr,3);
    p.enqueue(receive,std::size(receive));
    p.advanceTo(600);
    const auto prior=p.native.snapshot();
    auto rxDma=p.noDMA;
    rxDma.control[0]=hdi::Word(dsp_lab::sign_extend(0x800000u|(hdi::rxDmaRequest<<11),24));
    p.equal(p.native.exec(p.now(),{}).status,hdi::Status::unknownDMA,"missing DMA closure");
    p.equal(p.native.exec(p.now(),rxDma).status,hdi::Status::unknownDMA,"unsupported active HDI RX DMA");
    p.equal(p.native.snapshot().lastReceiveAt,prior.lastReceiveAt,"unowned DMA preserves RX clock");
    p.equal(p.native.snapshot().pendingTransmit,prior.pendingTransmit,"unowned DMA preserves TX");
    p.visit(hdi::rxVector);
    auto txDma=p.noDMA;
    txDma.control[0]=hdi::Word(dsp_lab::sign_extend(0x800000u|(hdi::txDmaRequest<<11),24));
    p.equal(p.native.exec(p.now(),txDma).status,hdi::Status::unknownDMA,"unsupported active HDI TX DMA");
    p.equal(p.native.snapshot().pendingTransmit,prior.pendingTransmit,"unowned TX preserves count");
    p.visit(hdi::txVector);
    p.visit(hdi::txVector);
    p.drain(expected.data(),2);
    p.clear();

    p.write(hdi::hotx,0x807ffe);
    p.write(hdi::hotx,0xff7ffe);
    require(p.dsp->writeReg(Reg_SR,TReg24(0)),"unmask the repeated TX publisher");
    irq::Arbiter<4,irq::PeripheralSources> openArbiter;
    const irq::Context unmasked{p.now(),{0,0,irq::Processing::ordinary,false},true,true};
    p.equal(openArbiter.prepareActual(unmasked,nullptr,0,true),irq::Status::ready,"unmasked arbitration setup");
    require(openArbiter.before(unmasked).executePeripherals,"unmasked peripheral prelude admitted");
    const std::array<unsigned,2> repeat{{hdi::txVector,hdi::txVector}};
    for(auto vector:repeat){
        const auto tick=p.visit(vector);
        p.equal(openArbiter.publish(*tick.vector,irq::Publication::peripheralAfterPrelude,unmasked),
                irq::Status::queued,"unmasked repeated TX remains FIFO");
    }
    p.equal(openArbiter.pendingCount(),repeat.size(),"two unmasked native requests");
    p.drain(repeat.data(),repeat.size());
    p.takeTX();
    p.takeTX();

    std::array<TWord,hdi::queueCapacity> ring{};
    for(std::size_t i=0;i<ring.size();++i)ring[i]=0xad008000u+unsigned(i);
    p.enqueue(ring.data(),ring.size());
    p.equal(p.native.enqueueRX(p.now(),receive,1).status,hdi::Status::capacity,"RX full rejects batch");
    p.queueCounts();
    for(std::size_t i=0;i<ring.size();++i)p.read(hdi::horx);
    for(std::size_t i=0;i<ring.size();++i)p.write(hdi::hotx,0x12ff00u+unsigned(i));
    const auto full=p.native.snapshot();
    p.equal(p.native.write(Space::x,hdi::hotx,1,p.now()).status,hdi::Status::capacity,"TX full rejects newest");
    p.equal(p.native.snapshot().pendingTransmit,full.pendingTransmit,"TX overflow preserves event count");
    for(std::size_t i=0;i<ring.size();++i)p.takeTX();
    p.equal(p.native.read(Space::y,hdi::hsr,p.now()).status,hdi::Status::invalidAddress,"HDI X-bank ownership");
    p.equal(p.native.read(Space::x,0xffffc5,p.now()).status,hdi::Status::invalidAddress,"unowned HBAR");
    p.equal(p.native.exec(0,p.noDMA).status,hdi::Status::invalidInput,"retrograde instructions");
    p.equal(p.native.exec(std::numeric_limits<std::uint64_t>::max(),p.noDMA).status,hdi::Status::clockOverflow,
            "unrepresentable idle deadline");
    p.equal(p.native.snapshot().pendingTransmit,full.pendingTransmit,"deadline failure preserves requests");
}
} // namespace

int main()try {
    Probe probe;
    check(probe);
    std::cout<<"PASS original TI2 stock HDI08 registers FIFO callbacks and paced IRQ admission"
             <<" comparisons="<<probe.comparisons<<" wakeChanges="<<probe.wakeChanges
             <<" receivePops="<<probe.receivePops<<" transmitWrites="<<probe.transmitWrites
             <<" txRequests="<<probe.txRequests<<" deliveredIRQs="<<probe.irqsObserved<<'\n';
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
