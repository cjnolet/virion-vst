#include "virion/ti2_canonical_board_prelude.hpp"
#include "dsp56kEmu/dsp.h"

#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
namespace board=virion::ti2::canonical_board_prelude;
using namespace dsp56k;

constexpr unsigned ordinary=0x1e00,handlerBase=0x1d00,irqLog=0x1800;
constexpr unsigned timerControl=0xffff8f,dcr=0xffffec,dco=0xffffed,ddr=0xffffee,dsr=0xffffef;
constexpr unsigned dmaStart=0x70000;
constexpr unsigned xTxVector=0x3e;
using Seed=std::array<unsigned,3>;

int word(unsigned value){return int(dsp_lab::sign_extend(value&0xffffffu,24));}
unsigned bits(int value){return unsigned(value)&0xffffffu;}
void require(bool condition,const char* description){if(!condition)throw std::runtime_error(description);}

unsigned check(const std::vector<Seed>& seed,bool active,bool external) {
    DefaultMemoryValidator validator;
    Peripherals56367 y;
    Peripherals56362 x(&y);
    Memory memory(validator,0x100000,0x100000,0x20000);
    auto dsp=std::make_unique<DSP>(memory,&x,&y);
    auto native=std::make_unique<board::State<16>>();
    for(const auto& item:seed)memory.set(EMemArea(item[0]),item[1],item[2]);
    const auto loadX0=memory.get(MemArea_P,0x4f350);
    const auto storeX0=memory.get(MemArea_P,0x54e62);
    constexpr std::array<unsigned,5> vectors{{xTxVector,0x60,0x56,0x54,0x18}};
    for(unsigned i=0;i<vectors.size();++i){
        const auto handler=handlerBase+4*i;
        dsp->memWriteP(vectors[i],0x0bf080);
        dsp->memWriteP(vectors[i]+1,handler);
        dsp->memWriteP(handler,loadX0);
        dsp->memWriteP(handler+1,vectors[i]);
        dsp->memWriteP(handler+2,storeX0);
        dsp->memWriteP(handler+3,4); // RTI
    }
    dsp->memWriteP(ordinary,0);
    const auto now=[&](){return dsp->getInstructionCounter();};
    const auto idleUntil=[&](std::uint64_t target){
        x.resetDelayCycles(now(),IPeripherals::MaxDelayCycles);
        while(now()<target){dsp->setPC(ordinary);dsp->execInterpreter();}
        require(now()==target,"ordinary logical instruction counter");
    };
    require(dsp->writeReg(Reg_SR,TReg24(0x300)),"original interrupt mask");

    auto& clock=x.getEsaiClock();
    clock.setEnabled(false);
    clock.setExternalClockFrequency(12288000);
    clock.setPCTL(0xf02000);
    clock.setCyclesPerSample(200);
    clock.setClockSource(EsxiClock::ClockSource::Instructions);
    clock.setEsaiDivider(&x.getEsai(),0);
    clock.setEsaiDivider(&y.getEsai(),0);
    std::vector<TWord> transmitted;
    x.getEsai().setWriteTxCallback([&](std::uint64_t& index,const Esai::TxFrame& frames){
        require(frames.size()==1,"original output geometry");
        transmitted.push_back(frames[0][2]);
        ++index;
    });
    using Port=board::audio::port::Status;
    board::audio::Input input;
    input.serialInput.dma.prepared=true;
    input.serialInput.output[0]={true,true};
    for(unsigned i=0;i<2;++i)
        require(native->audio.ports[i].prepareActualReset(
            i?board::audio::port::Bank::y:board::audio::port::Bank::x,false,i==0,false)==Port::applied,
            "native port reset");
    if(active){
        x.getEsai().writeTransmitControlRegister(0x800004);
        x.getEsai().writeTX(2,0x135721);
        require(native->audio.ports[0].writeTCR(word(0x800004),false,input.serialInput.dma,{}).status==Port::applied&&
                native->audio.ports[0].writeTX(2,0x135721)==Port::applied,"native ESAI TX setup");
    }
    clock.setEnabled(active);
    board::audio::clock::Snapshot setup;
    setup.prepared=setup.phaseKnown=setup.ratioKnown=true;
    setup.enabled=active;setup.interfaces[0].transmit=active;setup.interfaceCount=2;
    setup.speedPercent=100;setup.externalHz=12288000;setup.speedHz=192000;
    setup.fixedPeriod=200;
    require(native->audio.serialClock.prepareActualRestart(setup,{0,0,true,false})==board::audio::clock::Status::ready&&
            native->audio.dax.prepareActualConstruction()==board::audio::digital::Status::applied,"native clock setup");

    board::hdi::Snapshot host;
    host.prepared=true;
    host.control=word(x.read(board::hdi::hcr,Nop));
    host.status=word(x.read(board::hdi::hsr,Nop));
    host.portControl=word(x.read(board::hdi::hpcr,Nop));
    require(native->host.prepareActual(host,nullptr,0,nullptr,0)==board::hdi::Status::applied,"native HDI reset");
    if(active){
        x.write(board::hdi::hpcr,64);
        x.write(board::hdi::hcr,1);
        const TWord packet=0x198401;
        x.getHDI08().writeRX(&packet,1);
        require(native->host.write(board::hdi::Space::x,board::hdi::hpcr,64,0).status==board::hdi::Status::applied&&
                native->host.write(board::hdi::Space::x,board::hdi::hcr,1,0).status==board::hdi::Status::applied&&
                native->host.enqueueRX(0,&packet,1).status==board::hdi::Status::applied,"native HDI input");
        x.getTimers().setTimerUpdateInterval(128);
        native->timer.emplace();
        require(native->timer->prepareCold(128)==board::timers::Status::applied,"native timer setup");
        for(const auto& [address,value]:std::array<std::pair<unsigned,unsigned>,3>{{
                {timerControl-1,0xfffffc},{timerControl-2,0xfffffe},{timerControl,0x1277}}}){
            x.write(address,value);
            require(native->timer->write(address,value,0)==board::timers::Status::applied,"native timer write");
        }
    }
    x.disableTimers(!active);
    idleUntil(198);
    require(native->dmaClock.reset(now())&&native->dma0.prepareActualDisabled(0,0,0,0,false),"native DMA0 reset");
    using Journal=dsp_lab::runtime::FixedWriteJournal<int,unsigned,8>;
    Journal writes;
    if(active){
        memory.set(MemArea_Y,0x4d,0x292725);
        for(const auto& [address,value]:std::array<std::pair<unsigned,unsigned>,4>{{
                {dsr,0x4d},{ddr,dmaStart},{dco,0},{dcr,0xd802c1}}}){
            require(writes.stage(*virion::ti2::canonical_bus::key(board::hdi::Space::x,address),word(value)),"DMA0 command journal");
            x.write(address,value);
        }
        const auto read=[](board::hdi::Space space,unsigned address)->std::optional<int>{
            return space==board::hdi::Space::y&&address==0x4d?std::optional<int>(0x292725):std::nullopt;
        };
        require(board::dma::arm(native->dma0,native->dmaClock,read,writes)==board::dma::TransferStatus::applied&&
                memory.get(MemArea_X,dmaStart)==0x292725,"original and native DMA0 immediate transfer");
        input.serialInput.dma.control[0]=native->dma0.control;
    }
    idleUntil(200);
    unsigned callbacks=0;
    if(external)x.setExecCallback([&]{++callbacks;return 3;});
    const board::irq::Context context{now(),{0,3,board::irq::Processing::ordinary,false},true,true};
    require(native->audio.interrupts.prepareActual(context,nullptr,0,true)==board::irq::Status::ready,"native IRQ start");
    const auto result=board::service(*native,{now(),dsp->getCycles(),true,false},context,input,writes,
                                     external?std::optional<unsigned>(3):std::nullopt);
    require(bool(result),"native joined board prelude");
    const auto originalDelay=x.exec();
    require(now()+originalDelay==result.nextVisitAt&&callbacks==unsigned(external)&&result.dmaCompleted==active,
            "original deadline, callback and DMA completion");
    const auto pending=native->audio.interrupts.pendingCount();
    require(pending==(active?vectors.size():0),"original co-arrival request count");
    if(active){
        const auto& tx=result.audio.serialResult.tx[0].frame;
        require(transmitted.size()==1&&tx.count==1&&bits(tx.slots[0][2])==transmitted[0]&&
                input.serialInput.dma.control[0]!=native->dma0.control&&
                bits(native->dma0.control)==x.getDMA().getDCR(0),"original serial frame or post-completion DMA register");
        for(unsigned at=timerControl-3;at<=timerControl;++at)
            require(native->timer->read(at)==x.read(at,Nop),"original timer register after joined prelude");
        for(unsigned i=0;i<vectors.size();++i){
            const auto next=native->audio.interrupts.pendingAt(i);
            require(next&&next->vector==vectors[i]&&next->eligibleAt==now()+1&&dsp->hasPendingInterrupt(vectors[i]),
                    "native ordered request and original pending vector");
        }
        require(dsp->writeReg(Reg_R3,TReg24(irqLog))&&dsp->writeReg(Reg_SR,TReg24(0)),"original IRQ FIFO observation");
        x.resetDelayCycles(now(),IPeripherals::MaxDelayCycles);
        for(unsigned i=0;i<100&&memory.get(MemArea_X,irqLog+vectors.size()-1)!=vectors.back();++i){
            if(dsp->getProcessingMode()==DSP::Default)dsp->setPC(ordinary);
            dsp->execInterpreter();
        }
        for(unsigned i=0;i<vectors.size();++i)
            require(memory.get(MemArea_X,irqLog+i)==vectors[i],"original delivered IRQ FIFO order");
    }
    x.getEsai().setWriteTxCallback({});
    x.setExecCallback({});
    return unsigned(pending);
}
} // namespace

int main(int argc,char** argv)try{
    require(!g_useJIT&&argc==2,"matching interpreter and loader seed required");
    std::vector<Seed> seed;
    std::ifstream input(argv[1]);
    unsigned area,address,value;
    while(input>>std::hex>>area>>address>>value)seed.push_back({area,address,value});
    require(input.eof()&&!seed.empty(),"loader seed required");
    const auto joined=check(seed,true,true);
    require(check(seed,false,true)==0,"inactive board callback control");
    std::cout<<"PASS original joint board prelude, active transmit + HDI + timer + DMA, IRQ FIFO="
             <<joined<<" original_boards=2 max_error=0\n";
    return 0;
}catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';
    return 1;
}
