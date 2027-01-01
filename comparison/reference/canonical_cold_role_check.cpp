#include "virion/ti2_canonical_cold_role.hpp"
#include "virion/ti2_canonical_cold_x_serial.hpp"
#include "virion/ti2_canonical_cold_y_serial.hpp"
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/jit.h"
#include <dsp_lab/runtime_memory.hpp>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <stdexcept>

namespace role=virion::ti2::canonical_cold_role;
namespace bus=virion::ti2::canonical_bus;
namespace mem=virion::ti2::canonical_memory;
namespace coldX=virion::ti2::canonical_cold_x_serial;
namespace tail=virion::ti2::canonical_cold_x_tail;
namespace coldY=virion::ti2::canonical_cold_y_serial;
namespace dax=virion::ti2::canonical_dax;
namespace esai=virion::ti2::canonical_esai_interface;
using namespace dsp56k;

namespace {

void equal(std::uint64_t actual,std::uint64_t expected,const char* description){
    if(actual!=expected){
        std::cerr<<description<<" actual=0x"<<std::hex<<actual<<" expected=0x"<<expected<<'\n';
        throw std::runtime_error(description);
    }
}

unsigned readReg(DSP& dsp,EReg reg){
    TReg24 word;
    if(!dsp.readReg(reg,word))throw std::runtime_error("original register read");
    return word.var;
}

std::uint64_t readAccumulator(DSP& dsp,EReg high,EReg middle,EReg low){
    TReg8 extension;
    if(!dsp.readReg(high,extension))throw std::runtime_error("original accumulator extension read");
    return (std::uint64_t(unsigned(extension.var)&255u)<<48)|
           (std::uint64_t(readReg(dsp,middle))<<24)|readReg(dsp,low);
}

using OneStore=dsp_lab::runtime::FixedWriteJournal<bus::Word,unsigned,1>;
constexpr unsigned firstCode=0x51f48;
using Program=std::array<TWord,coldY::terminal-firstCode>;
struct ClockAccess : EsxiClock {
    static std::uint64_t last(const EsxiClock& clock){return (clock.*&ClockAccess::getLastClock)();}
};

void check(const Program& program,unsigned header,unsigned hpcr,unsigned firstStatus,bool clockEnabled){
    DefaultMemoryValidator validator;
    Peripherals56367 y;
    Peripherals56362 x(&y);
    Memory memory(validator,0x100000,0x100000,0x20000);
    DSP dsp(memory,&x,&y);
    auto config=dsp.getJit().getConfig();
    config.linkJitBlocks=false;
    config.maxInstructionsPerBlock=1;
    dsp.getJit().setConfig(config);
    for(unsigned i=0;i<program.size();++i)dsp.memWriteP(firstCode+i,program[i]);
    x.getHDI08().writeHDR(header);
    x.getHDI08().writePortControlRegister(hpcr);
    auto& clock=x.getEsaiClock();
    clock.setExternalClockFrequency(12288000);
    clock.setSamplerate(144000);
    clock.setEsaiDivider(&x.getEsai(),2);
    clock.setEsaiDivider(&y.getEsai(),0);
    clock.setClockSource(EsaiClock::ClockSource::Cycles);
    clock.setEnabled(clockEnabled);
    const TWord queued=0x32124;
    x.getHDI08().writeRX(&queued,1);
    if(!dsp.writeReg(Reg_SR,TReg24(firstStatus))||!dsp.writeReg(Reg_LA,TReg24(0x41300))||
       !dsp.writeReg(Reg_LC,TReg24(13)))
        throw std::runtime_error("original status/loop setup");
    const auto start=unsigned(role::Stage::setup);
    dsp.setPC(start);

    const auto counterStart=dsp.getInstructionCounter();
    const auto cycleStart=dsp.getCycles();
    role::Cursor native;
    native.counters={counterStart,cycleStart,true,true};
    native.status=firstStatus;
    std::array<role::PortWrite,8> ports{};
    const auto absent=[](bus::Space,unsigned)->std::optional<bus::Word>{return {};};
    const auto host=[&](bus::Space area,unsigned address)->std::optional<bus::Word>{
        if(area!=bus::Space::x)return {};
        if(address==role::hostPortControl)return hpcr;
        if(address==role::hostRoleLatch)return header;
        return {};
    };
    equal(unsigned(role::configure(native,absent,true,ports)),unsigned(role::Status::unavailable),"missing HPCR");
    equal(unsigned(role::configure(native,host,false,ports)),unsigned(role::Status::unavailable),"uncertified setup");
    auto overflow=native;
    overflow.counters.cycles=std::numeric_limits<std::uint64_t>::max();
    equal(unsigned(role::configure(overflow,host,true,ports)),unsigned(role::Status::clockOverflow),"setup clock overflow");
    equal(unsigned(native.stage),start,"setup rejection continuation");
    equal(unsigned(role::configure(native,host,true,ports)),unsigned(role::Status::applied),"native setup");

    const auto step=[&]{dsp.getJit().checkModeChange();dsp.execJit();};
    for(const auto& port:ports){
        while(dsp.getInstructionCounter()<counterStart+port.retiredInstructions)step();
        equal(dsp.getInstructionCounter()-counterStart,port.retiredInstructions,"store retirement");
        equal(dsp.getCycles()-cycleStart,port.modelCycles,"store cycle");
        equal(x.read(port.address,Nop),port.value,"port write");
    }
    equal(dsp.getPC().var,unsigned(native.stage),"setup continuation");
    equal(dsp.getInstructionCounter(),native.counters.instructions,"setup instructions");
    equal(dsp.getCycles(),native.counters.cycles,"setup cycles");
    equal(readReg(dsp,Reg_SR),native.status,"setup SR");

    OneStore journal;
    equal(unsigned(role::select(native,absent,true,journal)),unsigned(role::Status::unavailable),"missing HDR");
    equal(unsigned(role::select(native,host,false,journal)),unsigned(role::Status::unavailable),"unserviced prelude");
    const auto unknown=[](bus::Space,unsigned)->std::optional<bus::Word>{return 5;};
    equal(unsigned(role::select(native,unknown,true,journal)),unsigned(role::Status::unknownRole),"invalid HDR role");
    OneStore full;
    if(!full.stage(1,0))throw std::runtime_error("fill one-entry journal");
    equal(unsigned(role::select(native,host,true,full)),unsigned(role::Status::capacity),"role journal capacity");
    equal(unsigned(native.stage),unsigned(role::Stage::role),"role rejection continuation");
    equal(journal.size(),0,"role rejection journal");
    equal(unsigned(role::select(native,host,true,journal)),unsigned(role::Status::applied),"native role");

    for(unsigned i=0;i<role::roleInstructions;++i)step();
    equal(dsp.getPC().var,unsigned(native.stage),"role continuation");
    equal(dsp.getInstructionCounter(),native.counters.instructions,"role instructions");
    equal(dsp.getCycles(),native.counters.cycles,"role cycles");
    equal(readReg(dsp,Reg_SR),native.status,"role SR");
    equal(readAccumulator(dsp,Reg_A2,Reg_A1,Reg_A0),std::uint64_t(native.registers.a),"role accumulator");
    const auto* store=journal.at(0);
    if(!store)throw std::runtime_error("missing role store");
    equal(store->address,*mem::Owner::key(mem::Area::y,role::retainedRole),"role publication address");
    equal(memory.get(MemArea_Y,role::retainedRole),unsigned(store->value),"role publication value");
    equal(x.getHDI08().readHDR(),header,"retained role latch");
    equal(x.getHDI08().readRX(Nop),queued,"unrelated retained host receive word");

    esai::Interface xNative;
    const auto& xOriginal=x.getEsai();
    if(xNative.prepareActualReset(esai::Bank::x,false,true,true)!=esai::Status::applied)
        throw std::runtime_error("native X port clock setup");
    esai::DMA noDma{};
    noDma.prepared=true;
    const esai::OutputCapacity capacity{true,true};
    for(const auto& command:ports){
        auto result=esai::Status::applied;
        switch(command.address){
        case 0xffffb6: result=xNative.writeTCCR(command.value); break;
        case 0xffffb5: result=xNative.writeTCR(command.value,clockEnabled,noDma,capacity).status; break;
        case 0xffffb8: result=xNative.writeRCCR(command.value); break;
        case 0xffffb7: result=xNative.writeRCR(command.value).status; break;
        }
        if(result!=esai::Status::applied)throw std::runtime_error("native X port initial controls");
    }
    coldX::Cursor serial;
    serial.cpu=native;
    coldX::Effects effects;
    equal(unsigned(coldX::step(serial,xNative,noDma,capacity,clockEnabled,false,effects)),
          unsigned(coldX::Status::unavailable),"X unserviced prelude");
    const auto terminal=header?0x51f54u:0x51f4cu;
    const auto firstWrite=header?0x51f4du:0x51f48u;
    unsigned writesSeen=0,restarts=0;
    while(serial.pc!=terminal){
        if(serial.pc==firstWrite&&clockEnabled){
            auto active=noDma;
            active.control[0]=bus::Word(dsp_lab::sign_extend(0x806000u,24));
            equal(unsigned(coldX::step(serial,xNative,active,capacity,true,true,effects)),
                  unsigned(coldX::Status::portRejected),"active TX DMA rejection");
            equal(serial.pc,firstWrite,"active TX DMA continuation");
            equal(unsigned(xNative.snapshot().tcr),0x007d00,"active TX DMA rollback");
        }
        const auto beforeCycles=dsp.getCycles();
        const auto beforeInstructions=dsp.getInstructionCounter();
        if(coldX::step(serial,xNative,noDma,capacity,clockEnabled,true,effects)!=coldX::Status::applied)
            throw std::runtime_error("native X setup step");
        step();
        equal(dsp.getPC().var,serial.pc,"X setup continuation");
        equal(dsp.getInstructionCounter(),serial.cpu.counters.instructions,"X setup instructions");
        equal(dsp.getCycles(),serial.cpu.counters.cycles,"X setup cycles");
        equal(readReg(dsp,Reg_SR),serial.cpu.status,"X setup SR");
        equal(readReg(dsp,Reg_SP),serial.stack.size,"X setup SP");
        if(serial.callSavedStatus){
            equal(readReg(dsp,Reg_SSH),serial.stack.top[0],"X setup SSH");
            equal(readReg(dsp,Reg_SSL),*serial.callSavedStatus,"X setup SSL");
        }
        if(effects.portWrite){
            ++writesSeen;
            equal(x.read(effects.portWrite->address,Nop),effects.portWrite->value,"X setup port write");
            if(!effects.portAt)throw std::runtime_error("missing X port epoch");
            equal(effects.portAt->cycles,beforeCycles,"X port cycle epoch");
            equal(effects.portAt->instructions,beforeInstructions,"X port instruction epoch");
        }
        restarts+=effects.port.clockRestart;
        if(effects.port.clockRestart)
            equal(ClockAccess::last(clock),effects.portAt->cycles,"X clock restart model-cycle boundary");
        equal(xOriginal.readTransmitControlRegister(),unsigned(xNative.snapshot().tcr),"X current TCR");
        equal(xOriginal.readReceiveControlRegister(),unsigned(xNative.snapshot().rcr),"X current RCR");
        equal(xOriginal.readStatusRegister(),unsigned(xNative.snapshot().status),"X current port status");
    }
    equal(writesSeen,header?7:4,"X setup write count");
    equal(restarts,4,"X setup clock restarts");
    equal(xNative.snapshot().txSlot,clockEnabled?1:0,"X initial slot admission");
    mem::Owner ram;
    std::array<mem::Seed,tail::selectorCount> selector{};
    for(unsigned i=0;i<selector.size();++i){
        const unsigned address=tail::selectorSource+i;
        selector[i]={mem::Area::x,address,bus::Word(dsp_lab::sign_extend(program[address-firstCode],24))};
    }
    equal(unsigned(ram.prepare(selector.data(),selector.size())),unsigned(mem::Status::applied),
          "native selector owner setup");
    bus::Peripherals gpio;
    equal(unsigned(gpio.prepareActual(nullptr,0)),unsigned(bus::Status::applied),"native X GPIO setup");
    dax::Transmitter digital;
    equal(unsigned(digital.prepareActualConstruction()),unsigned(dax::Status::applied),"native DAX setup");

    tail::Loop loop{0x41300,13,{}};
    tail::Effects tailEffects;
    serial.cpu.registers.m[0]=readReg(dsp,Reg_M0);
    serial.cpu.registers.m[1]=readReg(dsp,Reg_M1);
    equal(unsigned(tail::step(serial,loop,gpio,digital,ram,false,tailEffects)),
          unsigned(tail::Status::unavailable),"X tail unserviced prelude");
    auto extensionWord=serial;
    extensionWord.pc=0x51fd0;
    equal(unsigned(tail::step(extensionWord,loop,gpio,digital,ram,true,tailEffects)),
          unsigned(tail::Status::invalidEntry),"X tail rejects extension word as instruction");
    equal(extensionWord.pc,0x51fd0,"X tail invalid instruction continuation");
    auto missing=mem::Owner{};
    unsigned tailPorts=0,tailStores=0;
    while(serial.pc!=tail::terminal){
        const auto at=serial.pc;
        const auto previousInstructions=dsp.getInstructionCounter();
        const auto previousCycles=dsp.getCycles();
        if(at==0x51f65&&loop.count==tail::selectorCount){
            equal(unsigned(tail::step(serial,loop,gpio,digital,missing,true,tailEffects)),
                  unsigned(tail::Status::unavailable),"X tail missing original selector word");
            equal(serial.pc,at,"X tail missing word continuation");
        }
        if(tail::step(serial,loop,gpio,digital,ram,true,tailEffects)!=tail::Status::applied){
            std::cerr<<"X tail native rejected PC 0x"<<std::hex<<at<<'\n';
            throw std::runtime_error("native X tail step");
        }
        step();
        try {
            equal(dsp.getPC().var,serial.pc,"X tail continuation");
            equal(dsp.getInstructionCounter(),serial.cpu.counters.instructions,"X tail instructions");
            equal(dsp.getCycles(),serial.cpu.counters.cycles,"X tail cycles");
            equal(readReg(dsp,Reg_SR),serial.cpu.status,"X tail SR");
            equal(readReg(dsp,Reg_SP),serial.stack.size,"X tail SP");
            equal(readReg(dsp,Reg_LA),loop.address,"X tail LA");
            equal(readReg(dsp,Reg_LC),loop.count,"X tail LC");
            if(serial.stack.size){
                equal(readReg(dsp,Reg_SSH),serial.stack.top[0],"X tail SSH");
                equal(readReg(dsp,Reg_SSL),loop.saved?loop.saved->status:*serial.callSavedStatus,"X tail SSL");
            }
            equal(readAccumulator(dsp,Reg_A2,Reg_A1,Reg_A0),std::uint64_t(serial.cpu.registers.a),"X tail A");
            if(header&&at>=tail::slaveEntry&&at<=0x51f67){
                equal(readReg(dsp,Reg_X0),unsigned(serial.cpu.registers.x0)&0xffffffu,"X tail X0");
                if(at>=0x51f5f)equal(readReg(dsp,Reg_R0),serial.cpu.registers.r[0],"X tail R0");
                if(at>=0x51f61)equal(readReg(dsp,Reg_R1),serial.cpu.registers.r[1],"X tail R1");
            }
            if(tailEffects.portWrite){
                ++tailPorts;
                const auto& write=*tailEffects.portWrite;
                if(!tailEffects.writeAt)throw std::runtime_error("missing X tail port epoch");
                equal(tailEffects.writeAt->cycles,previousCycles,"X tail port cycle epoch");
                equal(tailEffects.writeAt->instructions,previousInstructions,"X tail port instruction epoch");
                const auto actual=write.address>=0xffffd0?digital.read(write.address):gpio.read(bus::Space::x,write.address);
                if(!actual)throw std::runtime_error("missing X tail native port state");
                equal(x.read(write.address,Nop),unsigned(*actual)&0xffffffu,"X tail port state");
                equal(unsigned(*actual)&0xffffffu,write.value,"X tail port write");
            }
            if(tailEffects.memoryWrite){
                ++tailStores;
                const auto& write=*tailEffects.memoryWrite;
                if(!tailEffects.writeAt)throw std::runtime_error("missing X tail RAM epoch");
                equal(tailEffects.writeAt->cycles,previousCycles,"X tail RAM cycle epoch");
                equal(tailEffects.writeAt->instructions,previousInstructions,"X tail RAM instruction epoch");
                const auto area=std::array<EMemArea,3>{MemArea_X,MemArea_Y,MemArea_P}[unsigned(write.area)];
                equal(memory.get(area,write.address),unsigned(write.value)&0xffffffu,"X tail RAM publication");
                equal(unsigned(ram.read(write.area,write.address).value())&0xffffffu,
                      unsigned(write.value)&0xffffffu,"X tail native RAM publication");
            }
        }catch(const std::exception&){
            std::cerr<<"X tail original PC was 0x"<<std::hex<<at<<'\n';
            throw;
        }
    }
    equal(tailPorts,header?2:6,"X tail port count");
    equal(tailStores,header?20:0,"X tail memory count");
    equal(digital.snapshot().pinsEnabled,!header,"X tail DAX enabled only on master");
    coldY::Cursor serialY=serial;
    esai::Interface yNative;
    equal(unsigned(yNative.prepareActualReset(esai::Bank::y,false,true,true)),
          unsigned(esai::Status::applied),"native Y port clock setup");
    equal(unsigned(coldY::step(serialY,yNative,noDma,capacity,clockEnabled,false,effects)),
          unsigned(coldY::Status::unavailable),"Y unserviced prelude");
    equal(unsigned(coldY::step(serialY,xNative,noDma,capacity,clockEnabled,true,effects)),
          unsigned(coldY::Status::unavailable),"Y wrong peripheral rejected");
    equal(serialY.pc,coldY::entry,"Y rejection continuation");
    auto yOverflow=serialY;
    yOverflow.cpu.counters.cycles=std::numeric_limits<std::uint64_t>::max();
    equal(unsigned(coldY::step(yOverflow,yNative,noDma,capacity,clockEnabled,true,effects)),
          unsigned(coldY::Status::clockOverflow),"Y clock overflow");
    equal(yOverflow.pc,coldY::entry,"Y clock overflow continuation");
    const auto& yOriginal=y.getEsai();
    unsigned yWrites=0,yRestarts=0,yIRQs=0;
    while(serialY.pc!=coldY::terminal){
        const auto beforeCycles=dsp.getCycles();
        const auto beforeInstructions=dsp.getInstructionCounter();
        const auto at=serialY.pc;
        const auto previousClock=ClockAccess::last(clock);
        if(coldY::step(serialY,yNative,noDma,capacity,clockEnabled,true,effects)!=coldY::Status::applied){
            std::cerr<<"Y native rejected PC 0x"<<std::hex<<at<<'\n';
            throw std::runtime_error("native Y setup step");
        }
        step();
        equal(dsp.getPC().var,serialY.pc,"Y setup continuation");
        equal(dsp.getInstructionCounter(),serialY.cpu.counters.instructions,"Y setup instructions");
        equal(dsp.getCycles(),serialY.cpu.counters.cycles,"Y setup cycles");
        equal(readReg(dsp,Reg_SR),serialY.cpu.status,"Y setup SR");
        equal(readReg(dsp,Reg_SP),serialY.stack.size,"Y setup SP");
        equal(readAccumulator(dsp,Reg_A2,Reg_A1,Reg_A0),std::uint64_t(serialY.cpu.registers.a),"Y setup A");
        equal(readAccumulator(dsp,Reg_B2,Reg_B1,Reg_B0),std::uint64_t(serialY.cpu.registers.b),"Y setup B");
        if(effects.portWrite){
            ++yWrites;
            equal(y.read(effects.portWrite->address,Nop),effects.portWrite->value,"Y setup port write");
            if(!effects.portAt)throw std::runtime_error("missing Y port epoch");
            equal(effects.portAt->cycles,beforeCycles,"Y port cycle epoch");
            equal(effects.portAt->instructions,beforeInstructions,"Y port instruction epoch");
        }
        yRestarts+=effects.port.clockRestart;
        yIRQs+=effects.port.requestCount;
        equal(yOriginal.hasPendingInterrupts(),yIRQs!=0,"Y initial IRQ pending");
        for(unsigned request=0;request<effects.port.requestCount;++request)
            equal(dsp.hasPendingInterrupt(effects.port.requests[request]),true,"Y initial IRQ vector");
        if(effects.port.clockRestart)
            equal(ClockAccess::last(clock),beforeCycles,"Y clock restart model-cycle boundary");
        else if(clockEnabled)
            equal(ClockAccess::last(clock),previousClock,"Y scalar step clock unchanged");
        equal(yOriginal.readTransmitControlRegister(),unsigned(yNative.snapshot().tcr)&0xffffffu,"Y current TCR");
        equal(yOriginal.readReceiveControlRegister(),unsigned(yNative.snapshot().rcr)&0xffffffu,"Y current RCR");
        equal(yOriginal.readTransmitClockControlRegister(),unsigned(yNative.snapshot().tccr)&0xffffffu,"Y current TCCR");
        equal(yOriginal.readReceiveClockControlRegister(),unsigned(yNative.snapshot().rccr)&0xffffffu,"Y current RCCR");
        equal(yOriginal.readStatusRegister(),unsigned(yNative.snapshot().status)&0xffffffu,"Y current port status");
    }
    equal(yWrites,17,"Y setup write count");
    equal(yRestarts,4,"Y setup clock restarts");
    equal(yIRQs,clockEnabled?1:0,"Y setup initial TX interrupt count");
    equal(yNative.snapshot().txSlot,clockEnabled?1:0,"Y initial slot admission");
    equal(serialY.cpu.status&0x300u,0,"Y final interrupt mask");
}
}

int main(int argc,char** argv) try {
    if(argc!=2)throw std::runtime_error("usage: canonical-cold-role authenticated-loader-words");
    std::ifstream seed(argv[1]);
    Program program{};
    std::array<bool,Program{}.size()> available{};
    for(unsigned area,address,value;seed>>std::hex>>area>>address>>value;){
        if(address<firstCode||address-firstCode>=program.size())continue;
        // TI2 external X/Y/P all address the same backing page.
        program[address-firstCode]=value;
        available[address-firstCode]=true;
    }
    if(!seed.eof()||!std::all_of(available.begin(),available.end(),[](bool value){return value;}))
        throw std::runtime_error("missing original role code");
    for(unsigned header:{0u,0x8000u})
        for(unsigned hpcr:{0u,1u,0x20u,0x21u})
            for(unsigned flags:{0x8800ffu,0x880041u})
                for(bool clockEnabled:{false,true})check(program,header,hpcr,flags,clockEnabled);
    std::cout<<"PASS 32 original role bootstraps and X setup continuations, 256 early port writes, "
             <<"32 retained HORX controls, 176 X port writes and 128 X clock restarts; "
             <<"32 continuous X/Y setup tails, 128 X tail port writes, 320 slave stores, 544 Y port writes and 128 Y clock restarts\n";
    return 0;
} catch(const std::exception& error){
    std::cerr<<error.what()<<'\n';
    return 1;
}
