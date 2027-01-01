#include "virion/ti2_canonical_pre_output_frame.hpp"
#include "virion/ti2_canonical_builder_release_execution.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>

namespace frame = virion::ti2::canonical_pre_output_frame;
namespace builder = frame::builder;
namespace resource = frame::resource;
namespace release = virion::ti2::canonical_builder_release_execution;
namespace dma = virion::ti2::canonical_resource_dma;
namespace manager = virion::ti2::canonical_resources;
namespace bus = virion::ti2::canonical_bus;
namespace wc = virion::ti2::wave_cache;
using namespace dsp56k;

namespace {
constexpr unsigned inputCall = 0x5385f, builderCall = 0x53861, pollCall = 0x53863, outputCall = 0x53865;
constexpr unsigned freeStart = 0x90000, freeSize = 0x10000, releaseBlock = freeStart - 128;
constexpr unsigned retainedLA = 0x12345, retainedLC = 7;
constexpr unsigned dmaVector = 0x18;

unsigned bits(int value) { return unsigned(value)&0xffffffu; }
int stored(unsigned value) { return int(dsp_lab::sign_extend(value&0xffffffu,24)); }

struct Check {
    DefaultMemoryValidator validator;
    PeripheralsNop py;
    Peripherals56362 px{nullptr};
    Memory memory{validator,0x100000,0x100000,0x20000};
    DSP dsp{memory,&px,&py};
    std::vector<int> x = std::vector<int>(0xc0000);
    std::vector<int> y = std::vector<int>(0x20000);
    std::vector<int> p = std::vector<int>(0x20000);
    bus::Peripherals ports;
    std::unique_ptr<builder::Scratch> builderScratch = std::make_unique<builder::Scratch>();
    std::unique_ptr<builder::Output> built = std::make_unique<builder::Output>();
    std::unique_ptr<resource::Journal> writes = std::make_unique<resource::Journal>();
    auto read() const {
        return [this](wc::Space area,unsigned at)->std::optional<int> {
            if (at>=bus::peripheralBegin) return ports.read(area,at);
            if (at>=x.size()) return {};
            return area==wc::Space::y&&at<y.size()?y.at(at):x.at(at);
        };
    }
    std::mt19937 random{0x5385f};
    unsigned scenario = 0, activeInputs = 0, skippedInputs = 0, selectedBuilders = 0, earlyBuilders = 0;
    unsigned emptyQueues = 0, busyQueues = 0, reclaimedQueues = 0, pendingIRQs = 0;
    unsigned workspaceReleases = 0;
    std::uint64_t comparisons = 0;

    explicit Check(std::istream& seeds) {
        unsigned area,at,value;
        while (seeds>>std::hex>>area>>at>>value) memory.set(EMemArea(area),at,value);
        if (!seeds.eof()) throw std::runtime_error("original loader");
        px.disableTimers(true);
        for (unsigned i=0;i<x.size();++i) x[i]=stored(memory.get(MemArea_X,i));
        for (unsigned i=0;i<y.size();++i) {
            y[i]=stored(memory.get(MemArea_Y,i));
            p[i]=stored(memory.get(MemArea_P,i));
        }
        if (ports.prepareActual(nullptr,0)!=bus::Status::applied) throw std::runtime_error("peripheral mirror");
    }
    void equal(const char* label,unsigned at,std::int64_t expected,std::int64_t original) {
        ++comparisons;
        if (expected==original) return;
        std::cerr<<label<<" scenario="<<scenario<<" pc="<<std::hex<<dsp.getPC().var<<" address="<<at
                 <<std::dec<<" native="<<expected<<" original="<<original<<'\n';
        throw std::runtime_error("pre-output frame differs");
    }
    void put(EMemArea area,unsigned at,int value) {
        (at>=0x20000||area==MemArea_X?x:area==MemArea_Y?y:p).at(at)=stored(bits(value));
        memory.set(area,at,bits(value));
    }
    void write(EReg reg,unsigned value) {
        const bool ok=reg==Reg_SC?dsp.writeReg(reg,TReg5(char(value))):dsp.writeReg(reg,TReg24(value&0xffffffu));
        if (!ok) throw std::runtime_error("register write");
    }
    unsigned reg(EReg which) {
        TReg24 value;
        if (!dsp.readReg(which,value)) throw std::runtime_error("register read");
        return value.var;
    }
    void until(unsigned stop) {
        for (unsigned i=0;unsigned(dsp.getPC().var)!=stop;++i) {
            if (i>=20000) throw std::runtime_error("original continuation watchdog");
            dsp.execInterpreter();
        }
    }
    template<class Journal> void publish(const Journal& journal) {
        for (unsigned i=0;i<journal.size();++i) {
            const auto& e=*journal.at(i);
            const auto at=e.address&0xffffffu,space=e.address>>24;
            if (at>=bus::peripheralBegin) {
                if (ports.writeKey(e.address,e.value)!=bus::Status::applied) throw std::runtime_error("peripheral store");
            } else (at>=0x20000||space==0?x:space==1?y:p).at(at)=e.value;
        }
    }
    void compare(const frame::Registers& native,unsigned depth,bool wholeMemory=true) {
        for (unsigned i=0;i<8;++i) {
            equal("R",i,native.r[i],reg(EReg(Reg_R0+i)));
            equal("M",i,native.m[i],reg(EReg(Reg_M0+i)));
            equal("N",i,native.n[i],reg(EReg(Reg_N0+i)));
        }
        const std::array<int,4> data{{native.x0,native.x1,native.y0,native.y1}};
        for (unsigned i=0;i<data.size();++i) equal("data",i,data[i],stored(reg(EReg(Reg_X0+i))));
        TReg56 a,b;
        if (!dsp.readReg(Reg_A,a)||!dsp.readReg(Reg_B,b)) throw std::runtime_error("accumulator read");
        equal("A",0,native.a,dsp_lab::sign_extend(a.var,56));
        equal("B",0,native.b,dsp_lab::sign_extend(b.var,56));
        TReg5 sc;
        if (!dsp.readReg(Reg_SC,sc)) throw std::runtime_error("SC read");
        equal("SC",0,depth,sc.var);
        equal("SP",0,depth,reg(Reg_SP));
        equal("LA",0,retainedLA,reg(Reg_LA));
        equal("LC",0,retainedLC,reg(Reg_LC));
        if (!wholeMemory) return;
        for (unsigned i=0;i<x.size();++i) equal("X",i,x[i],stored(memory.get(MemArea_X,i)));
        for (unsigned i=0;i<y.size();++i) {
            equal("Y",i,y[i],stored(memory.get(MemArea_Y,i)));
            equal("P",i,p[i],stored(memory.get(MemArea_P,i)));
        }
    }
    frame::Registers prepare() {
        frame::Registers input;
        input.m.fill(0xffffff);
        input.m[6]=scenario%2?0x1fff:0xffffff;
        for (unsigned i=0;i<8;++i) {
            input.r[i]=0x74000+(random()&255u);
            input.n[i]=random()&0xffffffu;
            write(EReg(Reg_M0+i),input.m[i]);
            write(EReg(Reg_N0+i),input.n[i]);
            write(EReg(Reg_R0+i),input.r[i]);
        }
        input.r[7]=0x4a800+scenario;
        write(Reg_R7,input.r[7]);
        input.x0=stored(random()); input.x1=stored(random());
        input.y0=stored(random()); input.y1=stored(random());
        write(Reg_X0,bits(input.x0)); write(Reg_X1,bits(input.x1));
        write(Reg_Y0,bits(input.y0)); write(Reg_Y1,bits(input.y1));
        input.a=std::int64_t(stored(random()))*0x1000000+(random()&0xffffffu);
        input.b=std::int64_t(stored(random()))*0x1000000+(random()&0xffffffu);
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(input.a)&0xffffffffffffffULL));
        dsp.writeReg(Reg_B,TReg56(std::uint64_t(input.b)&0xffffffffffffffULL));
        write(Reg_SP,0); write(Reg_SC,0); write(Reg_SR,0x300); write(Reg_LA,retainedLA); write(Reg_LC,retainedLC);

        put(MemArea_Y,0x48293,scenario%3==2?0x8000:0);
        put(MemArea_X,0x48299,scenario%3==1?0:0x400000);
        put(MemArea_Y,0x16,1); put(MemArea_Y,0x27,int(scenario%3));
        for (unsigned c=0;c<2;++c) {
            const unsigned descriptor=c?0x51ec9:0x51ec4;
            put(MemArea_X,bits(x[descriptor+2]),0x200000+int(c)*0x200000);
            put(MemArea_X,descriptor+1,0x49000+int(c)*0x100);
            put(MemArea_X,descriptor+3,0);
            put(MemArea_X,0x4829c+c,stored(random()));
        }
        for (unsigned i=0;i<132;++i) put(MemArea_X,0x4c200+i,stored(random()));
        for (unsigned i=0;i<320;++i) put(MemArea_X,0x49000+i,stored(random()));
        put(MemArea_X,0x550a3,scenario%2?0x10000:0);
        put(MemArea_X,0x550a4,0x550e4); put(MemArea_X,0x550a6,0); put(MemArea_X,0x550a7,0);
        put(MemArea_X,0x550a8,0x400); put(MemArea_X,0x550a9,0);
        put(MemArea_X,0x54131,0); put(MemArea_X,0x54132,0); put(MemArea_X,0x54133,0);
        put(MemArea_X,0x55249,0); put(MemArea_X,0x5524a,0); put(MemArea_X,0x5524f,0); put(MemArea_X,0x55250,0);
        put(MemArea_Y,0x55247,0x4a000); put(MemArea_Y,0x4c,-1); put(MemArea_Y,0x4d,0x517);
        put(MemArea_X,0x53b03,0x53983); put(MemArea_X,0x53b04,0x53985); put(MemArea_X,0x53b05,0x53b03);
        put(MemArea_X,0x53b06,freeSize); put(MemArea_X,0x53981,0); put(MemArea_X,0x53982,0);
        for (unsigned i=0;i<192;++i) {
            put(MemArea_X,0x53983+2*i,i?0:freeStart);
            put(MemArea_X,0x53984+2*i,i?0:freeSize);
        }
        for (unsigned i=0x53b07;i<=0x53b0d;++i) put(MemArea_X,i,0);
        for (unsigned i=0;i<128;++i) put(MemArea_X,releaseBlock+i,stored(random()));
        return input;
    }
    void build(builder::Cursor& cursor,bool stopAtRelease=false) {
        virion::ti2::resource_completion::State resources;
        resources.configured=true;
        resources.heap={x.data()+releaseBlock,releaseBlock,0x20000};
        if (manager::gatherManager(read(),resources)!=wc::Status::applied) throw std::runtime_error("builder heap");
        const auto writable=[](unsigned at){ return at<0xc0000; };
        virion::ti2::source_bindings::Resources unusedTemplates;
        builder::Programs programs;
        dsp.execInterpreter();
        equal("builder entry",0,0x550aa,dsp.getPC().var);
        for (unsigned i=0;cursor.phase!=builder::Phase::done;++i) {
            if (stopAtRelease&&cursor.phase==builder::Phase::release55222) return;
            if (i>=4) throw std::runtime_error("unexpected builder work");
            const auto result=builder::step(cursor,resources,unusedTemplates,nullptr,programs,
                                            read(),writable,writable,*builderScratch,*built);
            if (!result||built->commands.size()||built->graph) throw std::runtime_error("builder boundary");
            cursor=built->cursor;
            resources=built->plan.manager;
            publish(built->plan.writes);
            unsigned stop=0;
            switch (cursor.phase) {
            case builder::Phase::select550E4: stop=0x550e4; ++selectedBuilders; break;
            case builder::Phase::release55222: stop=0x55222; break;
            case builder::Phase::done: stop=pollCall; if (!i) ++earlyBuilders; break;
            default: throw std::runtime_error("untested builder front");
            }
            until(stop);
            compare(cursor.registers,cursor.phase==builder::Phase::done?0:1,false);
        }
    }
    void run(unsigned row) {
        scenario=row;
        auto input=prepare();
        dsp.setPC(inputCall);
        builder::Cursor cursor;
        writes->clear();
        const auto started=frame::begin(input,read(),*writes,cursor);
        if (!started||started.continuation!=builderCall) throw std::runtime_error("native input stage");
        if (writes->size()) ++activeInputs; else ++skippedInputs;
        publish(*writes);
        until(builderCall);
        compare(cursor.registers,0);
        build(cursor);
        auto registers=cursor.registers;
        dsp.execInterpreter();
        equal("poll entry",0,0x53c24,dsp.getPC().var);
        const unsigned mode=scenario%4;
        resource::Execution execution;
        auto& channel=px.getDMA();
        channel.setDCR(0,0);
        if (!execution.prepareActualDisabled(dsp.getInstructionCounter(),3,0,stored(channel.getDSR(0)),
                                             stored(channel.getDDR(0)),stored(channel.getDCO(0)),false,false))
            throw std::runtime_error("native DMA snapshot");
        if (mode) {
            put(MemArea_X,0x53b09,releaseBlock); put(MemArea_X,0x53b0a,releaseBlock);
            put(MemArea_X,0x53b0b,mode==1||mode==3?releaseBlock:0);
            put(MemArea_X,releaseBlock,128); put(MemArea_X,releaseBlock+1,0);
        }
        if (mode==1||mode==3) {
            writes->clear();
            if (!writes->stage(0xffffef,0x4d)||!writes->stage(0xffffee,releaseBlock+2)||
                !writes->stage(0xffffed,125)||!writes->stage(0xffffec,stored(0xd802c1))||
                dma::arm(execution.channel,execution.clock,read(),*writes)!=dma::TransferStatus::applied)
                throw std::runtime_error("actual DMA command");
            channel.setDSR(0,0x4d); channel.setDDR(0,releaseBlock+2);
            channel.setDCO(0,125); channel.setDCR(0,0xd802c1);
            publish(*writes);
            if (mode==3) {
                const auto duration=2*126u;
                dsp.fastForward(duration,duration);
                channel.exec();
                execution.instructions=dsp.getInstructionCounter();
                writes->clear();
                const auto visit=[&](const auto& event,auto&) {
                    return dma::complete(event,execution.channel,*writes)==dma::TransferStatus::applied;
                };
                if (!execution.clock.advanceTo(execution.instructions,1,visit)||!execution.channel.interruptPending||
                    !dsp.hasPendingInterrupt(dmaVector)) throw std::runtime_error("genuine pending DMA");
                publish(*writes);
                execution.mask=0;
                write(Reg_SR,0);
                ++pendingIRQs;
            }
        }
        const auto startInstruction=dsp.getInstructionCounter();
        writes->clear();
        const auto finished=frame::finishDMAOnly(cursor,registers,execution,read(),*writes,2000);
        if (!finished||finished.continuation!=outputCall) throw std::runtime_error("native reclamation exit");
        publish(*writes);
        until(outputCall);
        compare(registers,0);
        equal("reclaim instructions",0,execution.instructions-startInstruction,dsp.getInstructionCounter()-startInstruction);
        equal("DMA DCR",0,bits(execution.channel.control),channel.getDCR(0));
        equal("DMA pending",0,execution.channel.interruptPending,dsp.hasPendingInterrupt(dmaVector));
        if (mode==1) {
            equal("busy block retained",0,releaseBlock,x[0x53b09]);
            ++busyQueues;
            dsp.fastForward(512,512);
            channel.exec();
            dsp.setPC(inputCall);
            write(Reg_SR,0);
            // Retire the already completed held-case IRQ outside the next
            // independent trial, then start from the resulting reference RAM.
            until(0x5213e);
            for (unsigned i=0;i<x.size();++i) x[i]=stored(memory.get(MemArea_X,i));
        } else {
            equal("queue drained",0,0,x[0x53b09]);
            if (mode) ++reclaimedQueues; else ++emptyQueues;
        }
    }
    void runWorkspace(unsigned row) {
        scenario=row;
        auto input=prepare();
        put(MemArea_X,0x550a9,1);
        constexpr std::array<unsigned,5> pointerCells{{0x1f8c,0x1f97,0x54d04,0x54dba,0x57e30}};
        constexpr std::array<unsigned,5> pools{{0x88000,0x89000,0x89200,0x89300,0x89500}};
        for (unsigned i=0;i<pools.size();++i) put(MemArea_X,pointerCells[i],int(pools[i]));
        dsp.setPC(inputCall);
        builder::Cursor cursor;
        writes->clear();
        const auto entry=frame::begin(input,read(),*writes,cursor);
        if (!entry) throw std::runtime_error("workspace input");
        publish(*writes);
        until(builderCall);
        build(cursor,true);
        equal("workspace release entry",0,0x55222,dsp.getPC().var);
        virion::ti2::canonical_registers::ReturnStack actualStack;
        actualStack.size=1;
        actualStack.top[0]=reg(Reg_SSH);
        equal("workspace actual stack",0,pollCall,actualStack.top[0]);

        auto& channel=px.getDMA();
        channel.setDCR(0,0);
        write(Reg_SR,0);
        resource::Execution execution;
        if (!execution.prepareActualDisabled(dsp.getInstructionCounter(),0,0,stored(channel.getDSR(0)),
                                             stored(channel.getDDR(0)),stored(channel.getDCO(0)),false,false))
            throw std::runtime_error("workspace DMA snapshot");
        // A real two-word fill already in flight at the start of release.
        // Its vector can run while the first original workspace is released.
        put(MemArea_X,0x53b09,releaseBlock); put(MemArea_X,0x53b0a,releaseBlock);
        put(MemArea_X,0x53b0b,releaseBlock); put(MemArea_X,releaseBlock,4); put(MemArea_X,releaseBlock+1,0);
        writes->clear();
        if (!writes->stage(0xffffef,0x4d)||!writes->stage(0xffffee,releaseBlock+2)||
            !writes->stage(0xffffed,1)||!writes->stage(0xffffec,stored(0xd802c1))||
            dma::arm(execution.channel,execution.clock,read(),*writes)!=dma::TransferStatus::applied)
            throw std::runtime_error("workspace prior transfer");
        channel.setDSR(0,0x4d); channel.setDDR(0,releaseBlock+2);
        channel.setDCO(0,1); channel.setDCR(0,0xd802c1);
        publish(*writes);

        const auto initialInstruction=dsp.getInstructionCounter();
        for (unsigned i=0;cursor.phase!=builder::Phase::done;++i) {
            if (i>=pools.size()) throw std::runtime_error("workspace release limit");
            writes->clear();
            const auto result=release::stepDMAOnly(cursor,execution,actualStack,read(),*writes,20000);
            if (!result) {
                std::cerr<<"workspace phase="<<i<<" status="<<unsigned(result.status)<<'\n';
                throw std::runtime_error("workspace execution");
            }
            publish(*writes);
            until(result.continuation);
            compare(cursor.registers,cursor.phase==builder::Phase::done?0:1);
            equal("workspace instructions",i,execution.instructions-initialInstruction,dsp.getInstructionCounter()-initialInstruction);
            equal("workspace DCR",i,bits(execution.channel.control),channel.getDCR(0));
            equal("workspace DDR",i,bits(execution.channel.destination),channel.getDDR(0));
            equal("workspace DCO",i,bits(execution.channel.counter),channel.getDCO(0));
            equal("workspace pending",i,execution.channel.interruptPending,dsp.hasPendingInterrupt(dmaVector));
            ++workspaceReleases;
        }
        equal("workspace disabled",0,0,x[0x550a9]);
        equal("old completed block reclaimed",0,0x517,x[releaseBlock]);
        equal("first workspace head",0,pools.front(),x[0x53b09]);
        equal("last workspace tail",0,pools.back(),x[0x53b0a]);
        if (!execution.channel.active||execution.channel.interruptPending)
            throw std::runtime_error("workspace lost future event");
        dsp.execInterpreter();
        equal("workspace poll call",0,0x53c24,dsp.getPC().var);
        equal("workspace poll entry epoch",0,execution.instructions+1,dsp.getInstructionCounter());
        execution.instructions=dsp.getInstructionCounter();
        if (execution.channel.completionAt<=execution.instructions)
            throw std::runtime_error("unexpected DMA at the poll JSR");
        auto registers=cursor.registers;
        writes->clear();
        const auto finished=frame::finishDMAOnly(cursor,registers,execution,read(),*writes,2000);
        if (!finished||finished.continuation!=outputCall) throw std::runtime_error("workspace poll exit");
        publish(*writes);
        until(outputCall);
        equal("workspace final epoch",0,execution.instructions,dsp.getInstructionCounter());
        equal("workspace active after poll",0,true,execution.channel.active);
        equal("workspace DCR after poll",0,bits(execution.channel.control),channel.getDCR(0));
        compare(registers,0);
    }
};
} // namespace

int main(int argc,char** argv) try {
    if (argc!=2) return 2;
    std::ifstream seeds(argv[1]);
    auto check=std::make_unique<Check>(seeds);
    constexpr unsigned scenarios=24;
    for (unsigned i=0;i<scenarios;++i) check->run(i);
    check->runWorkspace(scenarios+1);
    if (!check->activeInputs||!check->skippedInputs||!check->selectedBuilders||!check->earlyBuilders||
        !check->emptyQueues||!check->busyQueues||!check->reclaimedQueues||!check->pendingIRQs||check->workspaceReleases!=5)
        throw std::runtime_error("missing pre-output branch");
    std::cout<<"PASS native P5385F input/builder/reclaim through P53865 scenarios="<<scenarios
             <<" active_inputs="<<check->activeInputs<<" skipped_inputs="<<check->skippedInputs
             <<" early_builders="<<check->earlyBuilders<<" selected_builders="<<check->selectedBuilders
             <<" empty_queues="<<check->emptyQueues<<" busy_queues="<<check->busyQueues
             <<" reclaimed_queues="<<check->reclaimedQueues<<" DMA_vector18="<<check->pendingIRQs
             <<" live_workspace_releases="<<check->workspaceReleases
             <<" exact_checks="<<check->comparisons<<" max_error=0\n";
} catch (const std::exception& error) {
    std::cerr<<error.what()<<'\n';
    return 1;
}
