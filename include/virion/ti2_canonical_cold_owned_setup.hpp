#pragma once

#include "ti2_canonical_cold_calibration.hpp"
#include "ti2_canonical_startup.hpp"
#include "ti2_canonical_resource_execution.hpp"
#include "ti2_canonical_wait_epoch.hpp"

namespace virion::ti2::canonical_cold_owned_setup {
namespace calibration=canonical_cold_calibration;
namespace startup=canonical_startup;
namespace resource=canonical_resource_execution;
namespace wait=canonical_wait_epoch;
using calibration::Registers;
using calibration::ReturnStack;
using startup::Status;

enum class Stage : unsigned { resources=0x4f122, parts=0x4f124, complete=0x4f126 };
struct DmaDisable {
    unsigned pc=0,address=0;
    calibration::Word word=0;
};

// Cold control, RAM and the actual caller belong to the same native owner.
// This continuation carries only the preserved context used by P56287.
// It does not return the helpers' unqualified volatile data registers.
class Cursor final {
public:
    Stage stage() const noexcept { return stage_; }
    const std::array<DmaDisable,7>& dmaDisables() const noexcept { return dmaDisables_; }

    // P4F122's actual P53871 call. Setup may allocate during the provisional
    // owner copy. This is an off-audio-thread API.
    Status resources(startup::Owner& owner, canonical_bus::Peripherals& ports,
                     const calibration::Result& calibrated,
                     const Registers& registers, const ReturnStack& stack,
                     unsigned previousLoopAddress) {
        if (stage_!=Stage::resources || !owner.loaded() || owner.heapReady() ||
            !calibrated.complete || calibrated.waiting || calibrated.continuation ||
            !stack.valid() || stack.size==0 || stack.size>10 || stack.top[0]!=0x51ffe ||
            previousLoopAddress>0xffffff || registers.r[3]>0xffffff)
            return Status::invalidState;
        for (const auto modifier:registers.m)
            if (modifier!=0xffffff) return Status::invalidState;

        const auto code=[&](unsigned address) { return owner.read(startup::Area::p,address); };
        if (code(0x4f122)!=0xbf080 || code(0x4f123)!=0x53871 ||
            code(0x4f124)!=0xbf080 || code(0x4f125)!=0x56287)
            return Status::invalidResource;

        // P5397A..P5397F clear all six channel enables. P5C86A clears the
        // fourth again. Keep the second store as a distinct command. The
        // supplied owner represents the caller's observed peripheral epoch.
        auto peripheral=ports;
        std::array<DmaDisable,7> commands{};
        for (unsigned i=0;i<commands.size();++i) {
            const unsigned address=i<6?0xffffec-4*i:0xffffe0;
            const auto old=peripheral.read(calibration::Space::x,address);
            if (!old) return Status::missingMemory;
            const auto word=calibration::Word(dsp_lab::sign_extend(unsigned(*old)&0xfdffffu,24));
            if (peripheral.writeKey(address,word)!=canonical_bus::Status::applied)
                return Status::invalidState;
            commands[i]={i<6?0x5397a+i:0x5c86a,address,word};
        }

        auto pending=owner;
        const auto initialized=pending.initializeResources(registers.r[3]);
        if (initialized!=Status::applied) return initialized;

        // The cold path has no active note-flush callback. Carry the real
        // unchanged addressing modifiers and the actual outer stack. The
        // next JSR itself contributes the known return at P4F126.
        startup::Owner::PartBootstrapContext next;
        next.snapshotRegisters.m0=calibration::Word(dsp_lab::sign_extend(registers.m[0],24));
        next.snapshotRegisters.m1=calibration::Word(dsp_lab::sign_extend(registers.m[1],24));
        next.snapshotRegisters.m4=calibration::Word(dsp_lab::sign_extend(registers.m[4],24));
        next.snapshotRegisters.m5=calibration::Word(dsp_lab::sign_extend(registers.m[5],24));
        next.count=stack.size+1;
        for (unsigned i=0;i<stack.size;++i)
            next.returnPCs[i]=calibration::Word(dsp_lab::sign_extend(stack.top[stack.size-i-1],24));
        next.returnPCs[stack.size]=unsigned(Stage::complete);
        next.previousLA=calibration::Word(dsp_lab::sign_extend(previousLoopAddress,24));
        owner=std::move(pending);
        ports=peripheral;
        dmaDisables_=commands;
        part_=next;
        carried_=registers;
        owner_=&owner;
        stage_=Stage::parts;
        return Status::applied;
    }

    // P4F124's actual P56287 call. All 16 retained program and part snapshots
    // are built by the startup owner. An active pending receiver is outside
    // this cold boundary and the existing receiver admission rejects it.
    Status parts(startup::Owner& owner, Registers& returned) {
        if (stage_!=Stage::parts || owner_!=&owner || !owner.heapReady())
            return Status::invalidState;
        auto pending=owner;
        const auto initialized=pending.initializeParts(part_);
        if (initialized!=Status::applied) return initialized;
        const auto read=[&](unsigned at){return pending.read(startup::Area::x,at);};
        const auto partX=read(0), partY=pending.read(startup::Area::y,0);
        const auto descriptorBase=read(0x1f5c), descriptorLength=read(0x1f5e);
        const auto allocated=read(0x54132), previous=read(0x54133);
        const auto savedStackCount=read(0x52032), savedStackEnd=read(0x52033);
        if(!partX||!partY||!descriptorBase||!descriptorLength||!allocated||!previous||!savedStackCount||!savedStackEnd)
            return Status::missingMemory;
        if(*savedStackCount<0||*savedStackCount>15)return Status::invalidState;

        // P5396A's free-DMA-list stride survives until the next dispatcher.
        // P56287's last snapshot/stack restore and return publish its actual
        // RAM-derived words; R3/R7 and the untouched N/M values stay carried.
        auto projection=carried_;
        const auto bits=[](calibration::Word value){return unsigned(value)&0xffffffu;};
        projection.r[0]=0x48469;
        projection.r[1]=bits(*partX);
        projection.r[2]=bits(*descriptorBase+*descriptorLength);
        projection.r[4]=bits(*partY);
        projection.r[5]=bits(*savedStackEnd-*savedStackCount-1);
        projection.r[6]=0x1f4e;
        projection.n[0]=projection.n[1]=7;
        projection.n[4]=0x169;
        projection.n[5]=2;
        projection.x0=0x100000;
        projection.x1=*partX;
        projection.y0=0x2d2;
        projection.y1=*allocated;
        projection.a=0;
        projection.b=std::int64_t(*previous)*0x1000000;
        owner=std::move(pending);
        returned=projection;
        stage_=Stage::complete;
        return Status::applied;
    }
private:
    Stage stage_=Stage::resources;
    startup::Owner* owner_=nullptr;
    startup::Owner::PartBootstrapContext part_{};
    Registers carried_{};
    std::array<DmaDisable,7> dmaDisables_{};
};

struct ReleaseResult {
    resource::Result status=resource::Result::applied;
    unsigned continuation=0;
    explicit operator bool() const noexcept { return status==resource::Result::applied; }
};

// The two cold setup scratch pools leave through P4F126's actual call and
// the two nested P53BDC calls. This only stages the release. The caller
// owns the incoming P4F126 registers and commits the mixed RAM/I/O journal.
// A long transfer may remain active on return to the main-loop caller.
template<class Read,class Writes,class Prelude>
ReleaseResult stageScratchRelease(const Cursor& setup, Registers& registers, resource::Execution& execution,
                                  const ReturnStack& stack, const Read& read, Writes& writes,
                                  Prelude& prelude, std::uint64_t maximumInstructions) noexcept {
    using Result=resource::Result;
    if (setup.stage()!=Stage::complete || !execution.validEpoch() || !maximumInstructions ||
        !stack.valid() || !stack.size || stack.top[0]!=0x51ffe)
        return {Result::invalidInput,0};
    for (unsigned i=0;i<8;++i)
        if (registers.r[i]>0xffffffu || registers.m[i]>0xffffffu || registers.n[i]>0xffffffu)
            return {Result::invalidInput,0};
    for (auto word:{registers.x0,registers.x1,registers.y0,registers.y1})
        if (!wave_cache::word(word)) return {Result::invalidInput,0};
    constexpr auto accumulatorLimit=std::int64_t(1)<<55;
    if (registers.a < -accumulatorLimit || registers.a >= accumulatorLimit ||
        registers.b < -accumulatorLimit || registers.b >= accumulatorLimit)
        return {Result::invalidInput,0};

    auto returned=registers;
    auto epoch=execution;
    auto pending=writes;
    auto peripherals=prelude;
    resource::detail::Machine<Read,Writes,Prelude> cpu{read,pending,returned,epoch,maximumInstructions};
    if constexpr (!std::is_same_v<Prelude,resource::detail::LegacyPrelude>) cpu.sharedPrelude=&peripherals;

    cpu.nop(); // P4F126 JSR P4F129.
    for (const auto& pool : resource_completion::coldScratchPools) {
        cpu.op([&] { returned.y1=calibration::Word(pool.first); });
        cpu.op([&] { returned.y0=pool.size; });
        cpu.nop(); // JSR P53BDC.
        cpu.free();
    }
    cpu.nop(); // P4F135 RTS.
    cpu.nop(); // P4F128 RTS.
    if (cpu.error!=Result::applied) return {cpu.error,0};
    using MemoryStatus=resource::Status;
    switch (cpu.status) {
    case MemoryStatus::applied: break;
    case MemoryStatus::missingWord: return {Result::memory,0};
    case MemoryStatus::capacity: return {Result::capacity,0};
    case MemoryStatus::invalidAddress:
    case MemoryStatus::unsupportedAddressing: return {Result::address,0};
    default: return {Result::invalidInput,0};
    }
    registers=returned;
    execution=epoch;
    writes=pending;
    prelude=peripherals;
    return {Result::applied,stack.top[0]};
}

template<class Read,class Writes>
ReleaseResult stageScratchReleaseDMAOnly(const Cursor& setup, Registers& registers, resource::Execution& execution,
                                         const ReturnStack& stack, const Read& read, Writes& writes,
                                         std::uint64_t maximumInstructions) noexcept {
    resource::detail::LegacyPrelude prelude;
    return stageScratchRelease(setup,registers,execution,stack,read,writes,prelude,maximumInstructions);
}

struct FirstMainResult {
    resource::Result status=resource::Result::applied;
    unsigned continuation=0;
    unsigned retireInstructions=0;
    explicit operator bool() const noexcept { return status==resource::Result::applied; }
};

// P51FFE jumps to P55253 and leaves no outer return address on the hardware
// stack. The qualified cold branch only visits disabled descriptors whose
// clear countdown is already inactive. The board must certify that only the
// retained instruction-clock DMA epoch needs consideration in this window.
template<class Read,class ReadP,class Writes>
FirstMainResult stageFirstMain(Registers& registers,resource::Execution& execution,
                              const ReturnStack& stack,const Read& read,const ReadP& code, Writes& writes,
                              bool noOtherPreludeThroughExit,std::uint64_t maximumInstructions) noexcept {
    using Result=resource::Result;
    if (stack.size || registers.m[1]!=0xffffff || !noOtherPreludeThroughExit || !execution.validEpoch() ||
        execution.channel.interruptPending)
        return {Result::invalidInput};
    if (code(0x51ffe)!=0xaf080 || code(0x51fff)!=0x55253 || code(0x55253)!=0x50880 ||
        code(0x55254)!=0x50850 || code(0x55255)!=0xaf080 || code(0x55256)!=0x53840)
        return {Result::memory};
    const auto load=[&](unsigned address) -> std::optional<calibration::Word> {
        const auto key=canonical_bus::key(calibration::Space::y,address);
        if(!key)return {};
        const auto pending=writes.latest(*key);
        return pending?pending:read(calibration::Space::y,address);
    };
    const auto first=load(0x55251), count=load(0x55252);
    if(!first||!count)return {Result::memory};
    if(*first<=0||*count<=0||*count>1024)return {Result::invalidInput};
    for(int i=0;i<*count;++i){
        const unsigned address=unsigned(*first)+5u*unsigned(i);
        const auto active=load(address+3), clear=load(address+4);
        if(!active||!clear)return {Result::memory};
        if(*active||*clear>0)return {Result::invalidInput};
    }

    // JMP, BSR, three setup moves, DO and RTS enclose twelve retired
    // instructions per inactive descriptor. Reader stride and the final
    // JMP add eleven further retirements, including its conditional SUB.
    const unsigned retire=7+12u*unsigned(*count);
    const unsigned elapsed=retire+11;
    if(maximumInstructions<elapsed)return {Result::budget};
    if(execution.instructions>std::uint64_t(-1)-elapsed)return {Result::clock};
    auto epoch=execution;
    epoch.instructions+=elapsed;
    if(!epoch.clock.advanceTo(epoch.instructions-1,0,[](const auto&,auto&) noexcept {return false;}))
        return {Result::clock};
    epoch.preventInterrupt=false;

    auto pending=writes;
    wait::Cursor input{registers,wait::Phase::retire55253}, retired, advanced;
    const auto step=[&](const wait::Cursor& start,wait::Phase end,wait::Cursor& output){
        const auto result=wait::step(start,read,pending,output);
        if(result&&output.phase==end)return Result::applied;
        if(result.status==wait::Status::missingWord)return Result::memory;
        if(result.status==wait::Status::capacity)return Result::capacity;
        return Result::invalidInput;
    };
    const auto firstStep=step(input,wait::Phase::advance55254,retired);
    if(firstStep!=Result::applied)return {firstStep};
    const auto secondStep=step(retired,wait::Phase::complete53840,advanced);
    if(secondStep!=Result::applied)return {secondStep};
    registers=advanced.registers;
    execution=epoch;
    writes=pending;
    return {Result::applied,0x53840,retire};
}
} // namespace virion::ti2::canonical_cold_owned_setup
