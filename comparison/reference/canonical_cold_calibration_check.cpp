#include "virion/ti2_canonical_cold_calibration.hpp"
#include "virion/ti2_canonical_cold_owned_setup.hpp"
#include "virion/ti2_canonical_startup.hpp"
#include "virion/ti2_canonical_wait_epoch.hpp"
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/interrupts.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <string_view>
#include <vector>

namespace cal = virion::ti2::canonical_cold_calibration;
namespace startup = virion::ti2::canonical_startup;
namespace cm = virion::ti2::canonical_memory;
namespace bus = virion::ti2::canonical_bus;
namespace owned = virion::ti2::canonical_cold_owned_setup;
namespace resource = virion::ti2::canonical_resource_execution;
namespace wait_epoch = virion::ti2::canonical_wait_epoch;
using namespace dsp56k;

namespace {
constexpr unsigned bootCaller = 0x4f120, bootReturn = 0x4f122;
constexpr unsigned irqCaller = 0x1e10, irqReturn = 0x1e12;
constexpr unsigned firstSample = 0x48380, firstRequest = 0x483c0;

int stored(unsigned value) { return int(dsp_lab::sign_extend(value & 0xffffffu, 24)); }
unsigned bits(int value) { return unsigned(value) & 0xffffffu; }
EMemArea area(cm::Area bank) { return bank == cm::Area::x ? MemArea_X : bank == cm::Area::y ? MemArea_Y : MemArea_P; }

struct Check {
    DefaultMemoryValidator validator;
    PeripheralsNop py;
    Peripherals56367 pairedY;
    Peripherals56362 px;
    Memory memory{validator, 0x100000, 0x100000, 0x20000};
    DSP dsp;
    startup::Owner native;
    bus::Peripherals ports;
    std::unique_ptr<cal::Journal> writes = std::make_unique<cal::Journal>();
    cal::Registers registers;
    std::uint64_t comparisons = 0;
    unsigned stages = 0, interrupts = 0, timerVectors = 0, restartVisits = 0;
    unsigned disabled = 0, enabled = 0, pulseMask = 0;
    unsigned phase = 0;
    bool exerciseOwner = false;
    bool exerciseCarryContrast = false;
    bool measureMainCycles = false;
    cal::Result lastCalibration;
    unsigned coldEntryLA=0, coldEntryLC=0;

    explicit Check(const std::vector<cm::Seed>& seeds,bool useOwner=false):
         px(useOwner?&pairedY:nullptr),
         dsp(memory,&px,useOwner?static_cast<IPeripherals*>(&pairedY):static_cast<IPeripherals*>(&py)),
         exerciseOwner(useOwner) {
        if (native.freshOsTirusAllocation() != startup::Status::applied ||
            native.load(seeds.data(), seeds.size()) != startup::Status::applied)
            throw std::runtime_error("independent loader");
        if (ports.prepareActual(nullptr, 0) != bus::Status::applied)
            throw std::runtime_error("independent peripheral state");
        for (auto seed : seeds) {
            // External X/Y/P share backing. The mixed JIT comparison must
            // notify the emulator of executable stores before its first
            // visit to the high resource/part addresses.
            if (useOwner && (seed.area == cm::Area::p || seed.address >= cm::Owner::externalBegin))
                dsp.memWriteP(seed.address, bits(seed.value));
            else
                memory.set(area(seed.area), seed.address, bits(seed.value));
        }
        px.disableTimers(true);
        for (unsigned i = 0; i < 8; ++i) {
            registers.m[i] = 0xffffff;
            writeReg(EReg(Reg_M0 + i), registers.m[i]);
        }
        writeReg(Reg_SR, 0x880300);
        writeReg(Reg_SP, 0);
        writeReg(Reg_SC, 0);
    }
    unsigned reg(EReg which) {
        TReg24 value;
        if (!dsp.readReg(which, value)) throw std::runtime_error("read register");
        return value.var;
    }
    void writeReg(EReg which, unsigned value) {
        const auto ok = which == Reg_SC ? dsp.writeReg(which, TReg5(char(value))) :
                                         dsp.writeReg(which, TReg24(value & 0xffffff));
        if (!ok) throw std::runtime_error("write register");
    }
    void equal(const char* label, unsigned field, std::int64_t want, std::int64_t actual) {
        ++comparisons;
        if (want == actual) return;
        std::cerr << label << " phase=" << std::hex << phase << " field=" << field
                  << std::dec << " native=" << want << " original=" << actual << '\n';
        throw std::runtime_error("cold calibration mismatch");
    }
    void put(unsigned at, int word) {
        memory.set(MemArea_X, at, bits(word));
        if (native.memory().read(cm::Area::x, at) == word) return;
        writes->clear();
        if (!writes->stage(at, word) || native.publish(*writes) != startup::Status::applied)
            throw std::runtime_error("declared test seed");
    }
    void putPort(unsigned at, int word) {
        auto& peripheral = *dsp.getPeriph(MemArea_X);
        peripheral.write(at, bits(word));
        if (ports.writeKey(at, stored(peripheral.read(at, Nop))) != bus::Status::applied)
            throw std::runtime_error("declared peripheral state");
    }
    void stub(unsigned caller, unsigned entry) {
        dsp.memWriteP(caller, 0xbf080);
        dsp.memWriteP(caller + 1, entry);
        dsp.memWriteP(caller + 2, 0xc1e02);
        dsp.setPC(caller);
        dsp.execInterpreter();
    }
    void compareRegisters() {
        for (unsigned i = 0; i < 8; ++i) {
            equal("R", i, registers.r[i], reg(EReg(Reg_R0 + i)));
            equal("M", i, registers.m[i], reg(EReg(Reg_M0 + i)));
            equal("N", i, registers.n[i], reg(EReg(Reg_N0 + i)));
        }
        for (unsigned i = 0; i < 4; ++i)
            equal("data", i, std::array<int, 4>{{registers.x0, registers.x1, registers.y0, registers.y1}}[i],
                  stored(reg(EReg(Reg_X0 + i))));
        TReg56 a, b;
        dsp.readReg(Reg_A, a); dsp.readReg(Reg_B, b);
        equal("A", 0, registers.a, dsp_lab::sign_extend(a.var, 56));
        equal("B", 0, registers.b, dsp_lab::sign_extend(b.var, 56));
    }
    void compareAll(const cal::Journal* pending=nullptr) {
        // External RAM aliases X/Y/P; each internal bank has its own storage.
        for (auto bank : {cm::Area::x, cm::Area::y, cm::Area::p}) {
            const auto end = bank == cm::Area::x ? cm::Owner::end : cm::Owner::externalBegin;
            for (unsigned at = 0; at < end; ++at) {
                if (bank == cm::Area::p && at >= irqCaller && at <= irqReturn) continue;
                const auto staged=pending?pending->latest(*cm::Owner::key(bank,at)):std::nullopt;
                const auto expected=staged?staged:native.read(bank,at);
                if (!expected) throw std::runtime_error("missing native loader word");
                equal("whole physical image", at, *expected, stored(memory.get(area(bank), at)));
            }
        }
    }
    void compareStores(std::optional<unsigned> sentPort = std::nullopt) {
        for (unsigned i = 0; i < writes->size(); ++i) {
            const auto& item = *writes->at(i);
            const auto bank = cm::Area(item.address >> 24);
            if ((item.address & 0xffffffu) >= bus::peripheralBegin) {
                if (bank != cm::Area::x) throw std::runtime_error("unexpected port bank");
                if (writes->latest(item.address) != item.value) continue;
                unsigned observed = 0;
                if (sentPort && item.address == SHI::HTX) observed = *sentPort;
                else observed = dsp.getPeriph(MemArea_X)->read(item.address, Nop);
                if (item.address == SHI::HCSR) observed &= 0x3fff; // read-only FIFO status
                equal("port", item.address, item.value, stored(observed));
            } else {
                if (writes->latest(item.address) != item.value) continue;
                equal("word", item.address, item.value,
                      stored(memory.get(area(bank), item.address & 0xffffffu)));
            }
        }
        if (native.publishBootStores(ports, *writes) != startup::Status::applied)
            throw std::runtime_error("native boot stores");
    }
    void until(unsigned stop) {
        unsigned budget = 30000;
        do {
            if (!budget--) {
                std::cerr << "watchdog from=" << std::hex << phase << " at=" << dsp.getPC().var
                          << " expected=" << stop << std::dec << '\n';
                throw std::runtime_error("original watchdog");
            }
            dsp.execInterpreter();
        } while (unsigned(dsp.getPC().var) != stop);
    }
    cal::Result step(cal::Entry entry) {
        phase = unsigned(entry);
        equal("CPU entry", phase, phase, dsp.getPC().var);
        const bus::ReadView read{&native.memory(), &ports};
        const auto code = [&](unsigned at) { return native.read(cm::Area::p, at); };
        writes->clear();
        cal::Result answer;
        const auto status = cal::process(entry, registers, reg(Reg_SR), read, code, *writes, answer);
        if (status != cal::Status::applied) throw std::runtime_error("native phase rejected");
        if (entry == cal::Entry::start || entry == cal::Entry::restart) {
            until(0x52e3c);
            TReg56 a;
            dsp.readReg(Reg_A, a);
            equal("settling count", 0, answer.settlingToggles, a.var >> 24);
            pulseMask |= 1u << answer.settlingToggles;
        }
        until(answer.complete ? bootReturn : answer.continuation);
        compareRegisters();
        compareStores();
        ++stages;
        if (entry == cal::Entry::initializePanel) ++enabled;
        if (entry == cal::Entry::disablePanel) ++disabled;
        if (entry == cal::Entry::restart) ++restartVisits;
        lastCalibration=answer;
        return answer;
    }
    void rx(int value) {
        const auto resume = unsigned(dsp.getPC().var);
        const auto top = reg(Reg_SP);
        const auto originalStatus = reg(Reg_SR);
        const bool timer = interrupts % 2 == 0;
        phase = timer ? Vba_TIMER0_Overflow : 0x293;
        // Exercise the original Timer 0 vector and the independently tested
        // P293 trampoline with declared peer input and explicit event timing.
        px.getSHI().exchange(bits(value));
        if (!(px.getSHI().read(SHI::HCSR) & (1u << SHI::HCSR_HRNE)))
            throw std::runtime_error("reference RX FIFO");
        if (timer) {
            dsp.execInterrupt(Vba_TIMER0_Overflow);
            equal("ISR entry", 0, 0x0da1, dsp.getPC().var);
            ++timerVectors;
        } else {
            stub(irqCaller, 0x293);
        }
        cal::ReturnStack stack;
        stack.size = 1;
        stack.top[0] = reg(Reg_SSH);
        const auto saved = reg(Reg_SSL);
        const auto read = [&](cal::Space which, unsigned at)->std::optional<int> {
            if (which == cal::Space::x && at == SHI::HRX) return value;
            return native.read(which, at);
        };
        writes->clear();
        cal::InterruptReturn returned;
        if (cal::interrupt(registers, read, *writes, stack, saved, returned) != cal::Status::applied)
            throw std::runtime_error("native ADC interrupt rejected");
        until(timer ? resume : irqReturn);
        equal("RTI continuation", 0, returned.pc, dsp.getPC().var);
        equal("RTI status", 0, returned.savedStatus, reg(Reg_SR));
        equal("preserved status", 0, originalStatus, reg(Reg_SR));
        equal("outer stack", 0, top, reg(Reg_SP));
        compareRegisters();
        compareStores(px.getSHI().peekTx());
        if (px.getSHI().read(SHI::HCSR) & (1u << SHI::HCSR_HRNE))
            throw std::runtime_error("reference did not consume the admitted RX");
        dsp.setPC(resume);
        ++interrupts;
    }
    void prepare(unsigned attempt, int first, int second) {
        put(0x4c000, first); put(0x4c001, second);
        put(0x2a, 0x4c800);
        for (unsigned i = 0; i < 16; ++i) put(firstRequest + i, int(900 + attempt * 17 + i));
        // The fixture drives SHI transfers explicitly. Keep Timer 0 disabled
        // and vary its interrupt-enable bit without supplying live status.
        putPort(Timers::M_TCSR0, int(0x260 | (attempt & 2)));
        const auto midiControl = stored(dsp.getPeriph(MemArea_X)->read(0xffffc2, Nop));
        if (ports.writeKey(0xffffc2, midiControl) != bus::Status::applied)
            throw std::runtime_error("declared MIDI control state");
        if(exerciseOwner) {
            dsp.setPC(0x51ffc);
            dsp.execInterpreter();
            equal("outer cold boot frame",0,0x51ffe,reg(Reg_SSH));
        }
        dsp.setPC(bootCaller);
        dsp.execInterpreter();
        equal("original dispatcher return", 0, bootReturn, reg(Reg_SSH));
    }
    void samples(unsigned marker, bool nonzero, int first = 0) {
        rx(first);
        for (unsigned i = 1; i < 30; ++i) rx(i == marker ? stored(0x800000) : nonzero ? int(i + 2) : 0);
        equal("sample cursor", 0, 0x4839e, *native.read(cm::Area::x, 0x2b));
    }
    void prepareColdOwnerFixture() {
        // Original settled control leaves and physical prototypes from the
        // qualified startup fixture. No state is supplied at either target
        // handoff after the calibration call.
        writeReg(Reg_OMR,0x204080);
        auto jitConfiguration=dsp.getJit().getConfig();
        jitConfiguration.aguSupportBitreverse=true;
        jitConfiguration.maxDoIterations=32;
        dsp.getJit().setConfig(jitConfiguration);
        if(native.initializeControlLeaves()!=startup::Status::applied ||
           native.initializeVoiceTemplates()!=startup::Status::applied)
            throw std::runtime_error("native preceding cold leaves");
        for(unsigned entry:{0x51b0bu,0x51dc1u,0x4f6f5u,0x536fbu,0x51983u,0x50c89u,
                            0x50bacu,0x5147eu,0x4fe94u,0x5308du,0x52f46u}) {
            stub(irqCaller,entry);
            until(irqReturn);
        }
        // These are the independent qualified calibration fixture's entry
        // registers. They are never re-seeded between P52E1D and P4F126.
        for(unsigned i=0;i<8;++i) {
            writeReg(EReg(Reg_R0+i),registers.r[i]);
            writeReg(EReg(Reg_M0+i),registers.m[i]);
            writeReg(EReg(Reg_N0+i),registers.n[i]);
        }
        for(auto reg:{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1})writeReg(reg,0);
        if(!dsp.writeReg(Reg_A,TReg56(0))||!dsp.writeReg(Reg_B,TReg56(0)))
            throw std::runtime_error("calibration entry registers");
        // P51FF5 clears the interrupt mask before the real outer JSR.
        writeReg(Reg_SR,0x880000);writeReg(Reg_SP,0);writeReg(Reg_SC,0);
        for(unsigned i=0;i<6;++i) {
            const unsigned address=0xffffec-4*i;
            const auto current=stored(dsp.getPeriph(MemArea_X)->read(address,Nop));
            if(ports.writeKey(address,current)!=bus::Status::applied)
                throw std::runtime_error("initial DMA owner");
        }
        coldEntryLA=reg(Reg_LA);coldEntryLC=reg(Reg_LC);
        compareAll();
    }
    void continueColdOwner() {
        if constexpr (!g_useJIT) {
            throw std::runtime_error("cold resource comparison needs original JIT MMU scratch");
        } else {
            owned::Cursor cursor;
            cal::ReturnStack outer;
            outer.size=1;outer.top[0]=0x51ffe;
            equal("cold resource caller",0,0x4f122,dsp.getPC().var);
            equal("cold resource stack",0,1,reg(Reg_SP));
            equal("cold resource caller PC",0,outer.top[0],reg(Reg_SSH));
            equal("calibration preserved LA",0,coldEntryLA,reg(Reg_LA));
            equal("calibration preserved LC",0,coldEntryLC,reg(Reg_LC));
            auto waiting=lastCalibration;
            waiting.complete=false;
            if(cursor.resources(native,ports,waiting,registers,outer,coldEntryLA)!=startup::Status::invalidState ||
               native.heapReady() || cursor.stage()!=owned::Stage::resources)
                throw std::runtime_error("pending calibration admitted cold resources");
            auto nonlinear=registers;
            nonlinear.m[6]=0x7f;
            if(cursor.resources(native,ports,lastCalibration,nonlinear,outer,coldEntryLA)!=startup::Status::invalidState ||
               native.heapReady() || cursor.stage()!=owned::Stage::resources)
                throw std::runtime_error("unsupported cold modifier admitted");
            bus::Peripherals incomplete;
            if (incomplete.prepareActual(nullptr,0)!=bus::Status::applied)
                throw std::runtime_error("prepare incomplete peripheral control");
            for (unsigned i=0;i<5;++i) {
                const auto address=0xffffec-4*i;
                if (incomplete.writeKey(address,0x20000)!=bus::Status::applied)
                    throw std::runtime_error("seed incomplete peripheral control");
            }
            if (cursor.resources(native,incomplete,lastCalibration,registers,outer,coldEntryLA)!=startup::Status::missingMemory ||
                native.heapReady() || cursor.stage()!=owned::Stage::resources ||
                incomplete.read(cal::Space::x,0xffffec)!=0x20000)
                throw std::runtime_error("incomplete cold resources did not roll back");
            if(cursor.resources(native,ports,lastCalibration,registers,outer,coldEntryLA)!=startup::Status::applied)
                throw std::runtime_error("native cold resource handoff");
            // P5C422 alone uses the established JIT MMU access to its actual
            // invalid-address scratch. Other resource instructions use the
            // same interpreter as the calibration reference.
            unsigned steps=0, commands=0;
            while(unsigned(dsp.getPC().var)!=0x4f124 && steps++<2000000) {
                const auto pc=unsigned(dsp.getPC().var);
                if(pc>=0x5c422&&pc<=0x5c47d) {
                    dsp.getJit().checkModeChange();
                    if(!dsp.getJitEntries()[pc])dsp.getJit().destroyAllBlocks();
                    dsp.execJit();
                } else {
                    dsp.execInterpreter();
                    if ((pc>=0x5397a&&pc<=0x5397f)||pc==0x5c86a) {
                        if(commands>=cursor.dmaDisables().size())throw std::runtime_error("unexpected DMA disable");
                        const auto& expected=cursor.dmaDisables()[commands++];
                        equal("DMA disable order",commands,expected.pc,pc);
                        equal("DMA disable register",commands,expected.word,
                              stored(dsp.getPeriph(MemArea_X)->read(expected.address,Nop)));
                    }
                }
            }
            equal("DMA disable count",0,cursor.dmaDisables().size(),commands);
            equal("resource return",0,unsigned(cursor.stage()),dsp.getPC().var);
            equal("resource preserved R3",0,registers.r[3],reg(Reg_R3));
            equal("resource preserved LA",0,coldEntryLA,reg(Reg_LA));
            equal("resource preserved LC",0,coldEntryLC,reg(Reg_LC));
            for(unsigned i=0;i<6;++i)
                equal("resource preserved modifier",i,registers.m[i],reg(EReg(Reg_M0+i)));
            equal("resource stack",0,1,reg(Reg_SP));
            equal("resource caller PC",0,outer.top[0],reg(Reg_SSH));
            compareAll();
            const auto invalid=native.readDsp(cm::Area::x,0x8f0000);
            if(!invalid)throw std::runtime_error("unmapped boot scratch");
            equal("MMU invalid scratch",0,*invalid,stored(memory.getMemAreaPtr(MemArea_X)[0x8f0000]));

            if(exerciseCarryContrast){
                // Both sides reserve a real interval before creating the 16
                // parts. The relocated pointers must follow the new addresses.
                const unsigned count=1+registers.r[3]%8;
                startup::Word reserved=0;
                if(native.allocateInterval(count,false,reserved)!=startup::Status::applied)
                    throw std::runtime_error("cold part address contrast");
                writeReg(Reg_Y0,count);
                stub(irqCaller,0x53b0f);
                until(irqReturn);
                equal("cold part reserve",0,reserved,reg(Reg_Y1));
                dsp.setPC(0x4f124);
            }

            if(cursor.parts(native,registers)!=startup::Status::applied)
                throw std::runtime_error("native cold part handoff");
            until(0x562b4);
            // Execute the real hardware-DO context with JIT. The recursive
            // interpreter cannot handle P52044 temporarily removing SSH.
            steps=0;
            while(unsigned(dsp.getPC().var)!=0x562fa && steps++<2000000) {
                const auto pc=unsigned(dsp.getPC().var);
                dsp.getJit().checkModeChange();
                if(!dsp.getJitEntries()[pc])dsp.getJit().destroyAllBlocks();
                dsp.execJit();
            }
            equal("part original DO return point",0,0x562fa,dsp.getPC().var);
            until(0x4f126);
            equal("part return",0,unsigned(cursor.stage()),dsp.getPC().var);
            equal("part stack",0,1,reg(Reg_SP));
            equal("part caller PC",0,outer.top[0],reg(Reg_SSH));
            compareRegisters();
            compareAll();
            unsigned programs=0;
            auto allocated=native.read(cm::Area::x,0x54131);
            while(allocated&&*allocated>0&&programs<17) {
                ++programs;
                allocated=native.read(cm::Area::x,unsigned(*allocated)+1);
            }
            if(!allocated||*allocated||programs!=16)throw std::runtime_error("16 cold linked programs missing");
            continueColdRelease(cursor, outer);
        }
    }
    void continueColdRelease(const owned::Cursor& cursor,const cal::ReturnStack& outer) {
        phase=0x4f126;
        const auto previousLA=reg(Reg_LA),previousLC=reg(Reg_LC);
        const auto& channel=px.getDMA();
        resource::Execution execution;
        const auto instructions=dsp.getInstructionCounter();
        const auto masked=(reg(Reg_SR)>>8)&3u;
        if (!execution.prepareActualDisabled(instructions,masked,stored(channel.getDCR(0)),stored(channel.getDSR(0)),
                                             stored(channel.getDDR(0)),stored(channel.getDCO(0)),
                                             dsp.hasPendingInterrupt(0x18),dsp.getProcessingMode()==DSP::DefaultPreventInterrupt))
            throw std::runtime_error("cold release DMA epoch");
        const bus::ReadView read{&native.memory(),&ports};
        writes->clear();
        const auto failed=owned::stageScratchReleaseDMAOnly(cursor,registers,execution,outer,read,*writes,24);
        if (failed.status!=resource::Result::budget || writes->size() || execution.instructions!=instructions)
            throw std::runtime_error("cold release did not roll back");
        compareRegisters();
        const auto released=owned::stageScratchReleaseDMAOnly(cursor,registers,execution,outer,read,*writes,2000);
        if (!released || released.continuation!=0x51ffe)
            throw std::runtime_error("native cold release status "+std::to_string(unsigned(released.status)));
        until(released.continuation);
        const auto event=execution.clock.next();
        if (!execution.channel.active || !event || !execution.validEpoch())
            throw std::runtime_error("cold release lost active DMA");
        equal("cold release instructions",0,execution.instructions,dsp.getInstructionCounter());
        equal("cold release DCR",0,bits(execution.channel.control),channel.getDCR(0));
        equal("cold release DSR",0,bits(execution.channel.source),channel.getDSR(0));
        equal("cold release DDR",0,bits(execution.channel.destination),channel.getDDR(0));
        equal("cold release DCO",0,bits(execution.channel.counter),channel.getDCO(0));
        equal("cold release pending vector",0,execution.channel.interruptPending,dsp.hasPendingInterrupt(0x18));
        equal("cold release queue head",0,0x49241,stored(memory.get(MemArea_X,0x53b09)));
        equal("cold release queue tail",0,0x49b5c,stored(memory.get(MemArea_X,0x53b0a)));
        equal("cold release LA",0,previousLA,reg(Reg_LA));
        equal("cold release LC",0,previousLC,reg(Reg_LC));
        equal("cold release stack",0,0,reg(Reg_SP));
        compareRegisters();
        const auto originalPort=ports.read(cal::Space::x,0xffffec);
        const auto originalHead=native.read(cm::Area::x,0x53b09);
        auto malformed=std::make_unique<cal::Journal>(*writes);
        if (!malformed->stage(0x53b0a,0x49b5b) ||
            native.publishColdScratchRelease(ports,*malformed)!=startup::Status::invalidState ||
            native.resourceManager()->heap.coldScratch || ports.read(cal::Space::x,0xffffec)!=originalPort ||
            native.read(cm::Area::x,0x53b09)!=originalHead)
            throw std::runtime_error("cold aperture rejected release was not atomic");
        if (native.publishColdScratchRelease(ports,*writes)!=startup::Status::applied ||
            native.publishColdScratchRelease(ports,*writes)!=startup::Status::invalidState)
            throw std::runtime_error("cold release did not publish exactly once");
        auto beforeReclaim=*native.resourceManager();
        const auto reserved=virion::ti2::resource_completion::allocateInterval(beforeReclaim,1);
        if (reserved.status!=virion::ti2::resource_completion::Status::applied ||
            reserved.first<virion::ti2::resource_completion::heapFirst)
            throw std::runtime_error("pending cold DMA memory was made allocatable");
        compareAll();
        writes->clear();
        continueFirstMain(execution,read);
        continueColdReclaim(execution,read);
    }
    void continueFirstMain(resource::Execution& execution,const bus::ReadView& read) {
        phase=0x51ffe;
        const auto start=execution.instructions;
        const auto loop=reg(Reg_LA), remaining=reg(Reg_LC);
        if(dsp.getInstructionCounter()!=start)throw std::runtime_error("cold MAIN entry epoch");
        const cal::ReturnStack empty;
        const auto code=[&](unsigned at){return native.read(cm::Area::p,at);};
        auto returned=registers;
        if(owned::stageFirstMain(returned,execution,empty,read,code,*writes,false,2000).status!=resource::Result::invalidInput ||
           owned::stageFirstMain(returned,execution,empty,read,code,*writes,true,1).status!=resource::Result::budget ||
           writes->size()||execution.instructions!=start)
            throw std::runtime_error("cold MAIN rejected entry changed state");
        auto due=execution;
        if(!due.clock.reset(start)||!due.clock.scheduleAfter(1,0x18))
            throw std::runtime_error("cold MAIN event test setup");
        due.channel.completionAt=start+1;
        if(owned::stageFirstMain(returned,due,empty,read,code,*writes,true,2000).status!=resource::Result::clock ||
           writes->size()||due.instructions!=start||!due.validEpoch())
            throw std::runtime_error("cold MAIN skipped a due DMA event");

        wait_epoch::Cursor input{registers,wait_epoch::Phase::retire55253}, intermediate;
        auto retirement=std::make_unique<cal::Journal>();
        if(!wait_epoch::step(input,read,*retirement,intermediate)||intermediate.phase!=wait_epoch::Phase::advance55254)
            throw std::runtime_error("native cold MAIN retire control");
        const auto next=owned::stageFirstMain(returned,execution,empty,read,code,*writes,true,2000);
        if(!next||next.continuation!=0x53840)
            throw std::runtime_error("native cold MAIN entry");
        const auto savedConfig=dsp.getJit().getConfig();
        if(measureMainCycles){
            auto precise=savedConfig;
            precise.linkJitBlocks=false;
            precise.maxInstructionsPerBlock=1;
            dsp.getJit().setConfig(precise);
            dsp.getJit().destroyAllBlocks();
        }
        const auto runMainUntil=[&](unsigned stop){
            if(!measureMainCycles){until(stop);return;}
            for(unsigned steps=0;unsigned(dsp.getPC().var)!=stop;++steps){
                if(steps>=20000)throw std::runtime_error("first MAIN JIT watchdog");
                dsp.getJit().checkModeChange();
                dsp.execJit();
            }
        };
        const auto startCycles=dsp.getCycles();
        runMainUntil(0x55254);
        const auto retiredCycles=dsp.getCycles();
        registers=intermediate.registers;
        equal("first main retire instructions",0,next.retireInstructions,dsp.getInstructionCounter()-start);
        compareRegisters();
        compareAll(retirement.get());
        equal("first main retire stack",0,0,reg(Reg_SP));
        runMainUntil(next.continuation);
        if(measureMainCycles){
            equal("first main retire model cycles",0,335,retiredCycles-startCycles);
            equal("first main reader model cycles",0,31,dsp.getCycles()-retiredCycles);
            dsp.getJit().setConfig(savedConfig);
        }
        registers=returned;
        equal("first main final instructions",0,execution.instructions,dsp.getInstructionCounter());
        equal("first main entry stack",0,0,reg(Reg_SP));
        equal("first main LA",0,loop,reg(Reg_LA));
        equal("first main LC",0,remaining,reg(Reg_LC));
        compareRegisters();
        compareAll(writes.get());
        if(!execution.channel.active||execution.channel.completionAt<=execution.instructions||dsp.hasPendingInterrupt(0x18))
            throw std::runtime_error("unexpected DMA completion during first MAIN entry");
        if(native.publishRuntimeStores(ports,*writes)!=startup::Status::applied)
            throw std::runtime_error("native cold MAIN publication");
        writes->clear();
    }
    void continueColdReclaim(resource::Execution& execution,const bus::ReadView& read) {
        // Hold at a declared idle CPU fixture while the two real transfers
        // run. The IRQ body, time units, queue links and fill sites stay
        // original. The reference then enters the real P53863 call site.
        dsp.memWriteP(irqReturn,0);
        dsp.setPC(irqReturn);
        resource::detail::Machine<bus::ReadView,cal::Journal> clocked{read,*writes,registers,execution,10000};
        unsigned completed=0;
        while (clocked.good() && (execution.channel.active || execution.channel.interruptPending)) {
            const auto next=execution.clock.next();
            clocked.nop();
            if (next && execution.channel.interruptPending) ++completed;
            while (dsp.getInstructionCounter()<execution.instructions) {
                if (unsigned(dsp.getPC().var)==irqReturn+1) dsp.setPC(irqReturn);
                dsp.execInterpreter();
            }
            equal("cold DMA instruction epoch",0,execution.instructions,dsp.getInstructionCounter());
        }
        if (!clocked.good() || completed!=2 || !execution.validEpoch() || unsigned(dsp.getPC().var)!=irqReturn+1)
            throw std::runtime_error("cold workspace DMA did not complete");
        equal("cold DMA completed queue",0,0,stored(memory.get(MemArea_X,0x53b0b)));
        equal("cold DMA completed stack",0,0,reg(Reg_SP));
        compareRegisters();
        compareAll(writes.get());

        dsp.setPC(0x53863);
        clocked.nop();
        clocked.poll();
        if (!clocked.good()) throw std::runtime_error("cold workspace native reclaim rejected");
        until(0x53865);
        equal("cold reclaim instructions",0,execution.instructions,dsp.getInstructionCounter());
        equal("cold reclaim stack",0,0,reg(Reg_SP));
        equal("cold reclaim queue empty",0,0,stored(memory.get(MemArea_X,0x53b09)));
        equal("cold reclaim first pool",0,0x49241,stored(memory.get(MemArea_X,0x53983)));
        equal("cold reclaim first count",0,0x5bf,stored(memory.get(MemArea_X,0x53984)));
        equal("cold reclaim second pool",0,0x49b5c,stored(memory.get(MemArea_X,0x53985)));
        equal("cold reclaim second count",0,0x4a4,stored(memory.get(MemArea_X,0x53986)));
        compareRegisters();
        if (native.publishRuntimeStores(ports,*writes)!=startup::Status::applied)
            throw std::runtime_error("cold reclaim did not publish free-table ownership");
        compareAll();
        continueColdAllocation();
    }
    void continueColdAllocation() {
        namespace rc = virion::ti2::resource_completion;
        const auto& heap=native.resourceManager()->heap;
        const auto& first=rc::coldScratchPools[0];
        const auto& second=rc::coldScratchPools[1];
        const auto end=first.first+unsigned(first.size);
        if (!heap.coldScratch || !heap.contains(first.first,unsigned(first.size)) ||
            !heap.contains(second.first,unsigned(second.size)) || heap.contains(end,1) || heap.contains(end-1,2))
            throw std::runtime_error("cold scratch aperture spans reserved memory");
        auto copied=native;
        if (copied.resourceManager()->heap.data==heap.data || !copied.resourceManager()->heap.contains(first.first,1) ||
            copied.resourceManager()->heap.data!=copied.memory().initializedSpan(cm::Area::x,heap.base,heap.count))
            throw std::runtime_error("copied startup owner retained a foreign heap borrow");
        auto moved=std::move(copied);
        if (copied.heapReady() || !moved.resourceManager()->heap.contains(second.first,1) ||
            moved.resourceManager()->heap.data!=moved.memory().initializedSpan(cm::Area::x,heap.base,heap.count))
            throw std::runtime_error("moved startup owner did not retain its heap borrow");
        auto pending=*native.resourceManager();
        if (rc::freeInterval(pending,first.first+1,1)!=rc::Status::invalidState ||
            rc::freeInterval(pending,end-1,2)!=rc::Status::invalidState)
            throw std::runtime_error("cold free table accepted overlap or reserved memory");
        for (const auto& pool:rc::coldScratchPools) {
            startup::Word allocated=0;
            if (native.allocateInterval(pool.size,false,allocated)!=startup::Status::applied)
                throw std::runtime_error("native allocator did not use original reclaimed pool");
            writeReg(Reg_Y0,unsigned(pool.size));
            stub(irqCaller,0x53b0f);
            until(irqReturn);
            equal("cold reclaimed allocation",0,pool.first,reg(Reg_Y1));
            equal("native cold reclaimed allocation",0,pool.first,allocated);
            compareAll();
        }
    }
};
} // namespace

int main(int argc, char** argv) try {
    if (argc != 2 && argc != 3) return 2;
    const auto coldMode=argc==3?std::string_view(argv[2]):std::string_view{};
    const bool jitMain=coldMode=="--cold-main-jit";
    if(argc==3&&coldMode!="--cold-owner"&&!jitMain)return 2;
    const bool coldOwner=argc==3;
    if(coldOwner)std::cout.setf(std::ios::unitbuf);
    std::vector<cm::Seed> seeds;
    std::ifstream loader(argv[1]);
    unsigned index, address, value;
    while (loader >> std::hex >> index >> address >> value)
        seeds.push_back({index == 0 ? cm::Area::p : index == 1 ? cm::Area::x : cm::Area::y, address, stored(value)});
    if (!loader.eof()) return 2;
    std::unique_ptr<Check> check;
    if(!coldOwner)check=std::make_unique<Check>(seeds);
    std::mt19937 rng(0x52e1d);
    const unsigned scenarios=coldOwner?16:120;
    std::uint64_t coldChecks=0;
    unsigned markerMask = 0, rejectedAlignment = 0, retryLimit = 0;
    for (unsigned scenario = 0; scenario < scenarios; ++scenario) {
        if(coldOwner){
            check=std::make_unique<Check>(seeds,true);
            check->measureMainCycles=jitMain;
            check->exerciseCarryContrast=scenario>=8;
            if(check->exerciseCarryContrast){
                const unsigned row=scenario-8;
                check->registers.r[3]=0x123+row;
                check->registers.r[7]=0x4a000+2*row;
                check->registers.n[2]=0x25+row;
                check->registers.n[3]=0x34+row;
                check->registers.n[6]=0x46+row;
                check->registers.n[7]=0x57+row;
            }
            check->prepareColdOwnerFixture();
        }
        check->prepare(scenario, stored(rng()), stored(rng()));
        check->step(cal::Entry::start);
        if (!check->step(cal::Entry::samplePoll).waiting) throw std::runtime_error("initial poll");
        const bool success = scenario % 4 == 0;
        const bool noMarkerRetry = scenario % 4 == 1;
        const bool rejectAlignment = scenario % 8 == 3;
        const bool exhaustRetry = scenario % 8 == 7;
        const auto marker = (scenario / 4) % 29 + 1;
        const auto activeMarker = success || rejectAlignment ? marker : 40;
        if (exhaustRetry) check->put(0x483d7, 100);
        if (scenario == 1) check->put(0x483d7, 99);
        check->samples(activeMarker, noMarkerRetry || success || rejectAlignment || exhaustRetry,
                       success ? stored(0xa90000) : 0);
        if (check->step(cal::Entry::samplePoll).waiting) throw std::runtime_error("sample poll end");
        auto next = check->step(cal::Entry::evaluate);
        if (success || rejectAlignment) {
            if (next.continuation != unsigned(cal::Entry::alignmentPoll)) throw std::runtime_error("marker path");
            const auto firstCursor = 0x4839f - marker;
            check->equal("alignment begins at declared cursor", 0, firstCursor,
                         *check->native.read(cm::Area::x, 0x2b));
            unsigned budget = 32;
            next = check->step(cal::Entry::alignmentPoll);
            while (next.waiting) {
                if (!budget--) throw std::runtime_error("alignment events");
                const auto cursor = *check->native.read(cm::Area::x, 0x2b);
                check->rx(success && cursor == int(firstSample) ? stored(0xa90000) : 0);
                if (*check->native.read(cm::Area::x, 0x2b) == 0x48386)
                    next = check->step(cal::Entry::alignmentPoll);
            }
        }
        if (success) {
            if (next.continuation != unsigned(cal::Entry::initializePanel)) throw std::runtime_error("valid alignment");
            check->step(cal::Entry::initializePanel);
            markerMask |= 1u << marker;
        } else {
            if (noMarkerRetry || rejectAlignment) {
                if (next.continuation != unsigned(cal::Entry::restart)) throw std::runtime_error("retry path");
                if (rejectAlignment) ++rejectedAlignment;
                check->step(cal::Entry::restart);
                check->samples(40, false);
                check->step(cal::Entry::samplePoll);
                next = check->step(cal::Entry::evaluate);
            }
            if (exhaustRetry) {
                check->equal("retry limit", 0, 101, *check->native.read(cm::Area::x, 0x483d7));
                ++retryLimit;
            }
            if (next.continuation != unsigned(cal::Entry::disablePanel)) throw std::runtime_error("disable path");
            check->step(cal::Entry::disablePanel);
        }
        if (scenario % 4 == 0 || scenario < 8 || scenario + 1 == scenarios) check->compareAll();
        if(coldOwner) {
            check->continueColdOwner();
            coldChecks+=check->comparisons;
            if(scenario==0&&(check->native.load(seeds.data(),seeds.size())!=startup::Status::applied||
               check->native.heapReady()||check->native.initializeHeap()!=startup::Status::applied||
               check->native.resourceManager()->heap.coldScratch))
                throw std::runtime_error("loader retained a stale cold scratch permission");
        }
    }
    if(coldOwner) {
        std::cout << "PASS actual P4F122, P4F124 and P4F126 returns, first MAIN entry, DMA/P53C24 reclaim and P53B0F allocation, scenarios="
                  << scenarios << " retained_programs=" << scenarios*16
                  << " register_carry_contrasts=" << scenarios-8
                  << " first_MAIN_JIT_model_cycles=" << (jitMain?366:0)
                  << " DMA_disable_stores=" << scenarios*7
                  << " DMA_workspace_releases=" << scenarios*2
                  << " exact_checks=" << coldChecks << " max_error=0\n";
        return 0;
    }
    if (check->pulseMask != 0xf || markerMask != 0x3ffffffe || check->enabled != 30 || check->disabled != 90 ||
        !check->timerVectors || check->timerVectors >= check->interrupts ||
        check->restartVisits != 45 || rejectedAlignment != 15 || retryLimit != 15)
        throw std::runtime_error("missing branch coverage");
    std::cout << "PASS original cold calibration and SHI ADC CPU/RTI, scenarios=" << scenarios << " stages=" << check->stages
              << " admitted_transfers=" << check->interrupts << " panel_enabled=" << check->enabled
              << " panel_disabled=" << check->disabled << " retries=" << check->restartVisits
              << " original_timer_vectors=" << check->timerVectors
              << " rejected_alignment=" << rejectedAlignment << " retry_limits=" << retryLimit
              << " count_mask=" << check->pulseMask << " exact_checks=" << check->comparisons << " max_error=0\n";
} catch (const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}
