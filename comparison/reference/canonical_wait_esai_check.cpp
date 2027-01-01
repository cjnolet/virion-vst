#include "virion/ti2_canonical_wait_esai.hpp"
#include "../../tests/allocation_probe.hpp"
#include "dsp56kEmu/dsp.h"

#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

using namespace dsp56k;
namespace ti=virion::ti2;
namespace wait_session=ti::canonical_wait_esai;
using Space=ti::wave_cache::Space;
using Status=wait_session::Status;
using Port=wait_session::audio::port::Status;

static int word(unsigned value) {
    return int(dsp_lab::sign_extend(value&0xffffffu,24));
}

int main(int argc,char** argv) {
    try {
        if(g_useJIT||argc!=2)throw std::runtime_error("Matching interpreter and seed required");
        std::vector<std::array<unsigned,3>> seed;
        {
            std::ifstream source(argv[1]);
            unsigned area,address,value;
            while(source>>std::hex>>area>>address>>value)seed.push_back({area,address,value});
            if(!source.eof()||seed.empty())throw std::runtime_error("Firmware seed");
        }
        unsigned ordinary=0,longReturns=0,fastReturns=0,preludes=0,frames=0,ringFrames=0,rollbacks=0,shapedWords=0;
        unsigned linkedSamples=0,linkedRollbacks=0,hostReturns=0,hostRollbacks=0;
        std::uint64_t checks=0;
        for(unsigned scene=0;scene<6;++scene) {
            const bool linked=scene>=4,hostScene=scene==5;
            DefaultMemoryValidator validator;
            Peripherals56367 py;
            Peripherals56362 px(&py);
            Memory memory(validator,0x100000,0x100000,0x20000);
            DSP dsp(memory,&px,&py);
            for(const auto& entry:seed)memory.set(EMemArea(entry[0]),entry[1],entry[2]);
            const auto equal=[&](const char* name,std::int64_t native,std::int64_t original) {
                ++checks;
                if(native!=original) {
                    std::cerr<<name<<" scene="<<scene<<" pc="<<std::hex<<dsp.getPC().var<<std::dec
                             <<" at="<<dsp.getInstructionCounter()<<" native="<<native<<" original="<<original<<'\n';
                    throw std::runtime_error("Native wait mismatch");
                }
            };
            const auto pc=[&](){return unsigned(dsp.getPC().var);};
            const auto reg=[&](EReg r){TReg24 v;if(!dsp.readReg(r,v))throw std::runtime_error("Original register read");return unsigned(v.var);};
            const auto wr=[&](EReg r,unsigned v){if(!dsp.writeReg(r,TReg24(v&0xffffffu)))throw std::runtime_error("Original register write");};
            const auto counters=[&](){return wait_session::clock::Counters{dsp.getInstructionCounter(),dsp.getCycles(),true,false};};
            const auto put=[&](EMemArea area,unsigned at,int val){memory.set(area,at,unsigned(val)&0xffffffu);};
            const auto get=[&](EMemArea area,unsigned at){return word(memory.get(area,at));};
            const auto regs=[&](){
                ti::canonical_registers::State r;
                TReg56 a,b;
                dsp.readReg(Reg_A,a);dsp.readReg(Reg_B,b);
                r.a=dsp_lab::sign_extend(a.var,56);r.b=dsp_lab::sign_extend(b.var,56);
                r.x0=word(reg(Reg_X0));r.x1=word(reg(Reg_X1));r.y0=word(reg(Reg_Y0));r.y1=word(reg(Reg_Y1));
                for(unsigned i=0;i<8;++i){r.r[i]=reg(EReg(Reg_R0+i));r.n[i]=reg(EReg(Reg_N0+i));r.m[i]=reg(EReg(Reg_M0+i));}
                return r;
            };
            const auto compareRegisters=[&](const ti::canonical_registers::State& native){
                const auto original=regs();
                for(unsigned i=0;i<8;++i){equal("R",native.r[i],original.r[i]);equal("N",native.n[i],original.n[i]);equal("M",native.m[i],original.m[i]);}
                equal("X0",native.x0,original.x0);equal("X1",native.x1,original.x1);
                equal("Y0",native.y0,original.y0);equal("Y1",native.y1,original.y1);
                equal("A",native.a,original.a);equal("B",native.b,original.b);
            };
            constexpr unsigned ringBase=0x4a000;
            constexpr unsigned ringSize=0x2000;
            std::array<int,ringSize> ring{};
            std::array<int,5> xScratch{};
            px.disableTimers(true);
            for(unsigned i=0;i<6;++i)equal("Inactive DMA",px.getDMA().getDCR(i),0);
            unsigned services=0,ticks=0;
            px.setExecCallback([&](){++services;return IPeripherals::MaxDelayCycles;});
            auto& originalClock=px.getEsaiClock();
            originalClock.setTickCallback([&](){++ticks;});
            originalClock.setEnabled(false);
            originalClock.setExternalClockFrequency(12288000);
            originalClock.setPCTL(0xf02000);
            const unsigned period=64+8*scene;
            originalClock.setCyclesPerSample(period);
            originalClock.setClockSource(EsxiClock::ClockSource::Instructions);
            originalClock.setEsaiDivider(&px.getEsai(),0);
            originalClock.setEsaiDivider(&py.getEsai(),0);
            if(hostScene){
                constexpr unsigned idle=0x1100;
                dsp.memWriteP(idle,0);
                px.resetDelayCycles(counters().instructions,16384);
                for(unsigned i=0;i<200;++i){dsp.setPC(idle);dsp.execInterpreter();}
            }

            wait_session::audio::State<> board;
            wait_session::audio::Input input;
            input.serialInput.dma.prepared=true;
            input.serialInput.output={{{true,true},{true,true}}};
            input.digitalOutput={true,true};
            std::vector<std::pair<unsigned,wait_session::audio::port::TxFrame>> transmitted;
            for(unsigned bank=0;bank<2;++bank) {
                auto& esai=bank?py.getEsai():px.getEsai();
                auto& port=board.ports[bank];
                if(port.prepareActualReset(bank?wait_session::audio::port::Bank::y:wait_session::audio::port::Bank::x,false,true,false)!=Port::applied)
                    throw std::runtime_error("Native ESAI reset");
                esai.setWriteTxCallback([&,bank](std::uint64_t& index,const Esai::TxFrame& originals){
                    wait_session::audio::port::TxFrame frame;
                    frame.count=unsigned(originals.size());
                    for(unsigned slot=0;slot<frame.count;++slot)
                        for(unsigned lane=0;lane<6;++lane)frame.slots[slot][lane]=word(originals[slot][lane]);
                    transmitted.emplace_back(bank,frame);
                    ++index;
                });
                const unsigned divider=bank?0:linked?1:3;
                esai.writeTransmitClockControlRegister(divider<<9);
                if(port.writeTCCR(int(divider<<9))!=Port::applied)throw std::runtime_error("Native ESAI geometry");
            }
            const auto configure=[&](unsigned bank,unsigned tcr,bool clockEnabled) {
                auto& esai=bank?py.getEsai():px.getEsai();
                esai.writeTransmitControlRegister(tcr);
                const auto set=board.ports[bank].writeTCR(word(tcr),clockEnabled,input.serialInput.dma,input.serialInput.output[bank]);
                if(set.status!=Port::applied)throw std::runtime_error("Native ESAI control");
            };
            const auto setTx=[&](unsigned bank,unsigned lane,int value) {
                auto& esai=bank?py.getEsai():px.getEsai();
                esai.writeTX(lane,unsigned(value)&0xffffffu);
                if(board.ports[bank].writeTX(lane,value)!=Port::applied)throw std::runtime_error("Native ESAI word");
            };

            // Scene zero begins low. The other scenes use the original
            // transmitter's immediate first slot to begin high, then arm
            // the desired interrupt without changing the transmitter mask.
            const unsigned xBase=0x7d1c;
            if(scene==0)configure(0,xBase,false);
            originalClock.setEnabled(true);
            if(scene!=0)configure(0,xBase,true);
            for(unsigned lane=2;lane<5;++lane)setTx(0,lane,word(0x31970u*lane));
            if(scene==1)configure(0,xBase|0x800000,true);
            if(scene==2)configure(0,xBase|0xc00000,true);
            if(scene==3) {
                configure(1,0x7d03,true);
                configure(1,0x407d03,true);
                setTx(1,0,0x12345);setTx(1,1,-0x12345);
            }
            transmitted.clear();
            equal("Initial TFS",bool(unsigned(board.ports[0].snapshot().status)&0x2000u),scene!=0);
            if(board.dax.prepareActualConstruction()!=wait_session::audio::digital::Status::applied||dsp.hasPendingInterrupts())
                throw std::runtime_error("Fresh audio request history");
            wait_session::clock::Snapshot config;
            config.source=wait_session::clock::Source::instructions;
            config.externalHz=12288000;config.pctl=0xf02000;config.fixedPeriod=period;config.speedPercent=100;
            config.interfaceCount=2;config.interfaces[0].transmit=true;config.interfaces[1].transmit=scene==3;
            config.enabled=config.prepared=config.phaseKnown=config.ratioKnown=true;
            config.instructionsPerCycle=32768;
            equal("Original slot period",period,originalClock.getCyclesPerSample());
            wr(Reg_SR,scene<2?0x300:0);
            wr(Reg_SP,0);
            if(!dsp.writeReg(Reg_SC,TReg5(0)))throw std::runtime_error("Original stack reset");
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),0x600+i*3);wr(EReg(Reg_N0+i),16);wr(EReg(Reg_M0+i),0xffffff);}
            const unsigned reader=ringBase+(scene==2?0x810:0x10);
            wr(Reg_M7,0x1fff);wr(Reg_R7,reader);
            wr(Reg_X0,0x1172c);wr(Reg_X1,0x18a10);wr(Reg_Y0,0x2000);wr(Reg_Y1,0xe34010);
            xScratch[0]=int(reader);
            for(unsigned i=0;i<xScratch.size();++i)put(MemArea_X,0x17+i,xScratch[i]);
            for(unsigned i=0;i<ring.size();++i){
                ring[i]=word(0x4b72+((i+scene)*0x3147&0x1fffffu));
                put(MemArea_Y,ringBase+i,ring[i]);
            }
            const std::array<ti::canonical_bus::Seed,10> outputInputs{{
                {Space::y,0x55251,0x1800},{Space::y,0x55252,1},{Space::y,0x1800,0x55440},
                {Space::x,0x1801,int(reader+12-ringBase)},{Space::y,0x1803,1},
                {Space::y,0x55247,int(ringBase)},{Space::y,0x16,1},{Space::y,0x27,0},
                {Space::x,0x5524a,0},{Space::x,0x55249,0},
            }};
            const auto read=[&](Space area,unsigned at)->std::optional<int>{
                if(area==Space::x&&at>=0x17&&at<0x17+xScratch.size())return xScratch[at-0x17];
                if(area==Space::y&&at>=ringBase&&at<ringBase+ring.size())return ring[at-ringBase];
                if(hostScene&&area==Space::x&&at==0x25)return 0x4ca80;
                for(const auto& item:outputInputs)
                    if(item.address==at&&item.space==area)return item.value;
                return {};
            };
            const auto code=[&](unsigned at)->std::optional<int>{return get(MemArea_P,at);};
            using Writes=dsp_lab::runtime::FixedWriteJournal<int,unsigned,128>;
            wait_session::Poll<Writes> native;
            using Link=wait_session::peer::Transport<8>;
            std::unique_ptr<Link> transport;
            namespace hdi=ti::canonical_hdi08;
            std::unique_ptr<hdi::Port> host;
            wait_session::peer::BoardInput linkedInput;
            std::vector<wait_session::audio::port::TxFrame> expectedPrimary;
            if(linked){
                transport=std::make_unique<Link>();
                linkedInput.dma=input.serialInput.dma;
                linkedInput.digitalOutput=input.digitalOutput;
                if(!transport->resetCold())throw std::runtime_error("Linked wait reset");
                // Explicit synthetic inactive peer owns the other two packets
                // per sample for this isolated master P5200A observation.
                wait_session::peer::tick::Result quiet;
                quiet.status=wait_session::peer::tick::Status::applied;
                quiet.tx[1].transmitFramePublished=true;
                quiet.tx[1].frame.count=3;quiet.tx[1].frame.known=7;
                for(unsigned i=0;i<16;++i)
                    if(transport->publish(wait_session::peer::Role::slave,quiet)!=wait_session::peer::Status::applied)
                        throw std::runtime_error("Linked wait peer fixture");
            }
            Writes writes;
            auto cursor=wait_session::wait::Cursor{regs(),wait_session::wait::Phase::pollBegin5200A};
            if(scene==2){
                // Retain the actual output descriptor journal into the wait.
                // Keep serial clocks stopped through this explicit prefix:
                // the qualifier starts the independently verified wait clock
                // at P5525D and supplies no artificial TFS or peak-meter word.
                for(const auto& item:outputInputs)
                    put(item.space==Space::x?MemArea_X:MemArea_Y,item.address,item.value);
                originalClock.setEnabled(false);
                px.resetDelayCycles(dsp.getInstructionCounter(),16384);
                dsp.setPC(0x55257);
                cursor.phase=wait_session::wait::Phase::output55257;
                const auto visit=[&](wait_session::wait::Phase phase,unsigned stop){
                    wait_session::wait::Cursor next;
                    allocation_probe::allocations=0;
                    allocation_probe::trackAllocations=true;
                    const auto status=wait_session::wait::step(cursor,read,writes,next);
                    allocation_probe::trackAllocations=false;
                    if(!status||next.phase!=phase) {
                        std::cerr<<"Output prefix status="<<unsigned(status.status)<<" endpoint="<<std::hex<<status.endpoint
                                 <<" phase="<<unsigned(next.phase)<<std::dec<<'\n';
                        throw std::runtime_error("Native output prefix");
                    }
                    equal("Output allocations",allocation_probe::allocations,0);
                    for(unsigned i=0;pc()!=stop;++i){
                        if(i>2000)throw std::runtime_error("Original output prefix did not reach wait");
                        dsp.execInterpreter();
                    }
                    compareRegisters(next.registers);
                    cursor=next;
                };
                visit(wait_session::wait::Phase::budget55259,0x55259);
                visit(wait_session::wait::Phase::pollBegin5200A,0x5525d);
                for(unsigned offset=0;offset<ring.size();++offset){
                    const auto at=ringBase+offset;
                    const auto value=writes.latest(*ti::canonical_bus::key(Space::y,at)).value_or(ring[offset]);
                    equal("Output-shaped physical ring word",value,get(MemArea_Y,at));
                    shapedWords+=value!=ring[offset];
                }
                originalClock.setEnabled(true);
            }else dsp.setPC(0x5525d);
            if(board.serialClock.prepareActualRestart(config,counters())!=wait_session::clock::Status::ready)
                throw std::runtime_error("Native ESAI clock");
            px.resetDelayCycles(dsp.getInstructionCounter(),period);
            dsp.execInterpreter();
            equal("Actual JSR",pc(),0x5200a);
            equal("Actual caller SSH",reg(Reg_SSH),0x5525f);
            ti::canonical_registers::ReturnStack stack;
            stack.size=reg(Reg_SP);stack.top[0]=reg(Reg_SSH);
            const wait_session::serial::Mode mode{0,unsigned(scene<2?3:0),wait_session::serial::Processing::ordinary,false};
            if(board.interrupts.prepareActual({counters().instructions,mode,true,true},nullptr,0,true)!=wait_session::irq::Status::ready)
                throw std::runtime_error("Native request history");
            if(hostScene){
                host=std::make_unique<hdi::Port>();
                hdi::Snapshot snapshot;
                snapshot.prepared=true;
                snapshot.status=word(px.read(hdi::hsr,Nop));
                snapshot.control=word(px.read(hdi::hcr,Nop));
                snapshot.portControl=word(px.read(hdi::hpcr,Nop));
                const TWord packet=0x000081;
                const auto at=counters().instructions;
                px.write(hdi::hpcr,64);
                px.write(hdi::hcr,1);
                px.getHDI08().writeRX(&packet,1);
                put(MemArea_X,0x25,0x4ca80);
                if(host->prepareActual(snapshot,nullptr,0,nullptr,0)!=hdi::Status::applied||
                   host->write(Space::x,hdi::hpcr,64,at).status!=hdi::Status::applied||
                   host->write(Space::x,hdi::hcr,1,at).status!=hdi::Status::applied||
                   host->enqueueRX(at,&packet,1).status!=hdi::Status::applied)
                    throw std::runtime_error("Live HDI wait input setup");
                const auto visit=host->exec(at,input.serialInput.dma);
                const auto originalDelay=px.getHDI08().exec();
                if(visit.vector!=hdi::rxVector||visit.nextVisitAt!=at+originalDelay||
                   !dsp.hasPendingInterrupt(hdi::rxVector)||
                   board.interrupts.publish(*visit.vector,wait_session::irq::Publication::beforePrelude,
                                            {at,mode,true,true})!=wait_session::irq::Status::queued)
                    throw std::runtime_error("HDI delivery before interrupted wait");
            }
            compareRegisters(cursor.registers);
            if(native.begin(cursor,writes,stack,counters(),mode)!=Status::ready)
                throw std::runtime_error("Native wait admission");
            bool returned=false,blocked=false,invalidFrame=false;
            for(unsigned block=0;block<800&&!returned;++block){
                const unsigned priorPC=pc();
                const auto count=counters();
                const auto serviceCount=services,tickCount=ticks;
                const bool due=px.getTargetClock()<=count.instructions;
                const wait_session::Boundary boundary{due,true,true,true,hostScene};
                transmitted.clear();

                // Block the first pending X TX callback at its exact native
                // boundary, then retry once with all native state unchanged.
                if(scene==2&&!blocked&&due&&board.ports[0].snapshot().txSlot==3) {
                    auto full=input;
                    full.serialInput.output[0]={true,false};
                    const auto prior=board.ports[0].snapshot();
                    const auto queue=board.interrupts.pendingCount();
                    const auto written=native.session().provisionalWrites().size();
                    const auto retry=native.step(board,read,code,boundary,full,64);
                    if(retry.status==Status::peripherals) {
                        equal("Backpressure reason",unsigned(retry.prelude.serialResult.interfaceStatus),unsigned(Port::blockedOutput));
                        equal("Backpressure instruction rollback",native.counters()->instructions,count.instructions);
                        equal("Backpressure cycle rollback",native.counters()->cycles,count.cycles);
                        equal("Backpressure frame rollback",board.ports[0].snapshot().txFrames,prior.txFrames);
                        equal("Backpressure slot rollback",board.ports[0].snapshot().txSlot,prior.txSlot);
                        equal("Backpressure IRQ rollback",board.interrupts.pendingCount(),queue);
                        equal("Backpressure journal rollback",native.session().provisionalWrites().size(),written);
                        blocked=true;++rollbacks;
                    } else if(retry)throw std::runtime_error("Unexpected committed rollback attempt");
                }
                if(scene==4&&!invalidFrame&&due&&board.ports[0].snapshot().txSlot==1){
                    const auto actualPort=board.ports[0];
                    const auto at=board.serialClock.snapshot().lastClock;
                    const auto queued=transport->availableSamples();
                    if(board.ports[0].writeTCCR(0)!=Port::applied)throw std::runtime_error("Malformed frame control");
                    const auto rejected=native.stepLinked(board,read,code,boundary,*transport,
                        wait_session::peer::Role::master,linkedInput,64);
                    equal("Peer rejection",unsigned(rejected.status),unsigned(Status::transport));
                    equal("Peer frame rejection",unsigned(rejected.transportStatus),unsigned(wait_session::peer::Status::invalidFrame));
                    equal("Peer instructions rollback",native.counters()->instructions,count.instructions);
                    equal("Peer port rollback",board.ports[0].snapshot().txFrames,actualPort.snapshot().txFrames);
                    equal("Peer clock rollback",board.serialClock.snapshot().lastClock,at);
                    equal("Peer audio rollback",transport->availableSamples(),queued);
                    board.ports[0]=actualPort;
                    invalidFrame=true;
                    ++linkedRollbacks;
                }
                if(hostScene&&block==0){
                    auto unstable=boundary;
                    unstable.hostStableThroughReturn=false;
                    const auto refused=native.stepLinked(board,read,code,unstable,*transport,
                        wait_session::peer::Role::master,linkedInput,64,host.get());
                    equal("Incomplete host history",unsigned(refused.status),unsigned(Status::interrupt));
                    equal("HDI instruction rollback",native.counters()->instructions,count.instructions);
                    equal("HDI queued word rollback",host->rxCount(),1);
                    equal("HDI pending request rollback",board.interrupts.pendingCount(),1);
                    ++hostRollbacks;
                }
                allocation_probe::allocations=0;
                allocation_probe::trackAllocations=true;
                const auto result=linked?native.stepLinked(board,read,code,boundary,*transport,
                        wait_session::peer::Role::master,linkedInput,64,host.get()):native.step(board,read,code,boundary,input,64);
                allocation_probe::trackAllocations=false;
                if(!result) {
                    std::cerr<<"step scene="<<scene<<" pc="<<std::hex<<pc()<<std::dec<<" at="<<count.instructions
                             <<" status="<<unsigned(result.status)<<" prelude="<<unsigned(result.prelude.status)
                             <<" interrupt="<<unsigned(result.interrupt.handler.status)<<'\n';
                    throw std::runtime_error("Native poll step");
                }
                equal("Poll allocations",allocation_probe::allocations,0);
                dsp.execInterpreter();
                if(result.interrupt.handler.returnedRTI||result.hostInterrupt.handler.returnedRTI){
                    if(dsp.getProcessingMode()!=DSP::LongInterrupt)throw std::runtime_error("Original long vector not admitted");
                    for(unsigned i=0;pc()!=priorPC;++i){
                        if(i>64)throw std::runtime_error("Original long IRQ return");
                        dsp.execInterpreter();
                    }
                    if(result.hostInterrupt.handler.returnedRTI){
                        equal("Stock HORX packet",native.session().provisionalWrites().latest(0x4ca80).value_or(-1),get(MemArea_X,0x4ca80));
                        equal("Stock HORX pointer",native.session().provisionalWrites().latest(0x25).value_or(-1),get(MemArea_X,0x25));
                        equal("Stock HORX queue",host->rxCount(),px.getHDI08().rxData().size());
                        equal("Stock HDI receive accepted",unsigned(result.hostInterrupt.handler.kind),
                              unsigned(wait_session::host_irq::Kind::receiveShort));
                        ++hostReturns;
                    }else ++longReturns;
                } else if(result.interrupt.handler.fast)++fastReturns;
                else ++ordinary;
                equal("Interrupt postlude",native.session().mode().prevented,dsp.getProcessingMode()==DSP::DefaultPreventInterrupt);
                equal("Instructions",native.counters()->instructions,counters().instructions);
                equal("Cycles",native.counters()->cycles,counters().cycles);
                equal("Actual board prelude",result.servicedAudio,services!=serviceCount);
                const auto& serial=result.prelude.serialResult;
                equal("Physical ESAI tick",serial.clockResult.tick,ticks!=tickCount);
                if(result.servicedAudio){
                    equal("Board's next instruction deadline",count.instructions+result.prelude.audioDelayInstructions,px.getTargetClock());
                    ++preludes;
                }
                equal("TX callback count",serial.publicationCount,transmitted.size());
                for(unsigned i=0;i<serial.publicationCount;++i) {
                    const auto bank=serial.publications[i].bank;
                    const auto& expected=serial.tx[bank].frame;
                    const auto& actual=transmitted[i];
                    equal("TX callback bank",bank,actual.first);
                    equal("TX frame size",expected.count,actual.second.count);
                    for(unsigned slot=0;slot<expected.count;++slot)
                        for(unsigned lane=0;lane<6;++lane)
                            equal("TX word",expected.slots[slot][lane],actual.second.slots[slot][lane]);
                    if(scene==2&&bank==0&&expected.count==4){
                        const auto shaped=native.session().provisionalWrites().latest(*ti::canonical_bus::key(Space::y,reader+12));
                        if(shaped&&*shaped!=ring[reader+12-ringBase]&&expected.slots[2][2]==*shaped)
                            ++ringFrames;
                    }
                    if(linked&&bank==0)expectedPrimary.push_back(actual.second);
                    ++frames;
                }
                for(unsigned bank=0;bank<2;++bank) {
                    auto& esai=bank?py.getEsai():px.getEsai();
                    equal("ESAI status",board.ports[bank].snapshot().status,word(esai.readStatusRegister()));
                    equal("ESAI TCR",board.ports[bank].snapshot().tcr,word(esai.readTransmitControlRegister()));
                    equal("ESAI frame cursor",board.ports[bank].snapshot().txFrames,esai.getTxFrameCounter());
                }
                for(unsigned vector:{0x38u,0x3eu,0x78u}){
                    bool pending=false;
                    for(unsigned i=0;i<board.interrupts.pendingCount();++i)
                        pending=pending||board.interrupts.pendingAt(i)->vector==vector;
                    equal("Pending IRQ",pending,dsp.hasPendingInterrupt(vector));
                }
                compareRegisters(native.session().provisionalRegisters());
                const auto& journal=native.session().provisionalWrites();
                equal("X17 ring pointer",journal.latest(0x17).value_or(xScratch[0]),get(MemArea_X,0x17));
                const auto done=result.status==Status::returned;
                equal("Wait return",done,pc()==0x5525f);
                equal("Actual stack depth",reg(Reg_SP),done?0:1);
                if(!done)equal("Retained caller SSH",reg(Reg_SSH),0x5525f);
                returned=done;
            }
            if(!returned||!native.finish(cursor,writes)||cursor.phase!=wait_session::wait::Phase::afterPoll5525F)
                throw std::runtime_error("Unfinished wait or incorrect continuation");
            compareRegisters(cursor.registers);
            for(unsigned i=0;i<ring.size();++i)
                equal("Final physical ring word",writes.latest(*ti::canonical_bus::key(Space::y,ringBase+i)).value_or(ring[i]),get(MemArea_Y,ringBase+i));
            if(scene==2&&!blocked)throw std::runtime_error("Missing TX-capacity rollback coverage");
            if(linked){
                std::array<wait_session::audio::port::TxFrame,8> master;
                std::array<wait_session::audio::port::TxFrame,16> slave;
                std::array<wait_session::peer::stereo::Sample,8> output;
                const auto samples=transport->availableSamples();
                if(!samples||samples!=expectedPrimary.size()||transport->render(samples,master.data(),master.size(),
                    slave.data(),slave.size(),output.data(),output.size())!=wait_session::peer::Status::applied)
                    throw std::runtime_error("Missing linked wait PCM");
                for(std::size_t i=0;i<samples;++i)for(unsigned slot=0;slot<2;++slot){
                    const auto expected=expectedPrimary[i].slots[slot][2];
                    equal("Linked master word",master[i].slots[slot][2],expected);
                    if(output[i][slot]!=static_cast<float>(expected)*0x1p-23f)
                        throw std::runtime_error("Linked wait PCM differs");
                    ++checks;
                }
                linkedSamples+=unsigned(samples);
            }
            originalClock.setTickCallback({});
            px.setExecCallback({});
            px.getEsai().setWriteTxCallback({});
            py.getEsai().setWriteTxCallback({});
        }
        if(!ordinary||!longReturns||!fastReturns||!preludes||!frames||!ringFrames||shapedWords!=64||rollbacks!=1||
           linkedSamples!=2||linkedRollbacks!=1||hostReturns!=1||hostRollbacks!=1)
            throw std::runtime_error("Missing concrete clock, IRQ, physical ring delivery or backpressure coverage");
        std::cout<<"PASS native P5200A with actual ESAI prelude, long RTI and fast ordinary pairing, physical ring to TX, and original RTS"
                 <<" scenes=6 ordinary="<<ordinary<<" long="<<longReturns<<" fast="<<fastReturns<<" preludes="<<preludes
                 <<" frames="<<frames<<" shaped_ring_words="<<shapedWords<<" physical_ring_frames="<<ringFrames<<" rollbacks="<<rollbacks
                 <<" linked_samples="<<linkedSamples<<" linked_rollbacks="<<linkedRollbacks<<" host_IRQ="<<hostReturns
                 <<" host_rollbacks="<<hostRollbacks
                 <<" exact_checks="<<checks<<" max_error=0\n";
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
