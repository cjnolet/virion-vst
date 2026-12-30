#pragma once
#include "ti2_graph_budget.hpp"
#include "ti2_quality_owner.hpp"
#include "ti2_work_retirement.hpp"
#include <utility>

namespace virion::ti2::graph_budget {
// Production bindings for P548EA. Retirement memory owns the shared accounting
// cells and physical scan; the quality owner owns source cells and graph clocks.
// Both refer to the same original slot identities, never native Engine slots.
template<class Retirement> class CanonicalOwners final {
public:
    using Memory=typename Retirement::State;
    CanonicalOwners(Memory& memory,quality_owner::State& quality,
                    quality_owner::PhysicalBank& physical,
                    const quality_owner::Resources& resources)noexcept
        :memory_(memory),quality_(quality),physical_(physical),resources_(resources) {}
    bool load(Word coordinate)noexcept {
        if(!publishCounts())return false;
        quality_owner::Owner owner(quality_,physical_,resources_);
        return owner.load(coordinate);
    }
    std::optional<bool> steal(State& accounting)noexcept {
        if(!accounting.valid()||memory_.scan.count<0||memory_.scan.count>55||!word(memory_.count5412E))return std::nullopt;
        auto snapshot=memory_;
        writeAccounting(snapshot,accounting);
        Retirement owner(std::move(snapshot));
        const auto result=owner.stealOne();if(!result)return std::nullopt;
        // Even an original null scan can change the selected-program context.
        auto nextAccounting=accounting;
        if(!readAccounting(owner.state(),nextAccounting))return std::nullopt;
        memory_=owner.state();accounting=nextAccounting;
        if(!publishCounts())return std::nullopt;
        return result;
    }
    bool qualityZero()noexcept {
        if(!publishCounts())return false;
        quality_owner::Owner owner(quality_,physical_,resources_);
        return owner.qualityZero();
    }
    Word cooldown()const noexcept{return quality_.cooldown54144;}
    bool publishCounts()noexcept {
        if(!word(memory_.count5412E)||memory_.scan.count<0||memory_.scan.count>55)return false;
        quality_.owners5412E=memory_.count5412E;
        physical_.count=unsigned(memory_.scan.count);return true;
    }
    static bool readAccounting(const Memory& memory,State& accounting)noexcept {
        for(auto value:{memory.busy548D8,memory.reconstruct548D9,memory.retired548DA,memory.extra548DB,memory.mode5413C})
            if(!word(value))return false;
        accounting.busy=memory.busy548D8;accounting.reconstruct=memory.reconstruct548D9;
        accounting.retired=memory.retired548DA;accounting.extra=memory.extra548DB;
        accounting.mode=memory.mode5413C;return true;
    }
    static void writeAccounting(Memory& memory,const State& accounting)noexcept {
        memory.busy548D8=accounting.busy;memory.reconstruct548D9=accounting.reconstruct;
        memory.retired548DA=accounting.retired;memory.extra548DB=accounting.extra;
        memory.mode5413C=accounting.mode;
    }
private:
    Memory& memory_;quality_owner::State& quality_;
    quality_owner::PhysicalBank& physical_;const quality_owner::Resources& resources_;
};
// A real ring/governor/quality/retirement composition. Explicit original service
// calls preserve P53840 ordering; no host-time or oscillator/source stand-in is
// supplied. The caller also owns deferred resource completion and graph visits.
template<class Retirement> class CanonicalSingle final {
    using Hooks=CanonicalOwners<Retirement>;
public:
    using Memory=typename Retirement::State;
    CanonicalSingle(Startup startup,Memory& memory,quality_owner::State& quality,
                    quality_owner::PhysicalBank& physical,
                    const quality_owner::Resources& resources)noexcept
        :memory_(memory),quality_(quality),physical_(physical),resources_(resources),
         hooks_(memory,quality,physical,resources),budget_(startup,hooks_) {}
    CanonicalSingle(const CanonicalSingle&)=delete;
    CanonicalSingle& operator=(const CanonicalSingle&)=delete;
    CanonicalSingle(CanonicalSingle&&)=delete;
    CanonicalSingle& operator=(CanonicalSingle&&)=delete;
    bool serviceAtGlobalBoundary(unsigned originalR7,Word background545FC,Word programHead54131)noexcept {
        if(!ready()||!pull())return false;
        const bool applied=budget_.serviceAtGlobalBoundary(originalR7,background545FC,programHead54131);
        push();return applied;
    }
    bool recordBackgroundLoad(unsigned originalR7)noexcept{return budget_.recordBackgroundLoad(originalR7);}
    bool beginAccountingPass()noexcept {
        if(!pull())return false;
        const bool applied=budget_.beginAccountingPass();push();return applied;
    }
    bool accountProgram(Word currentCost,Word fallbackCost,Word multiplicity,Word firstCost,Word secondCost)noexcept {
        if(!pull())return false;
        const bool applied=graph_budget::accountProgram(budget_.accounting(),currentCost,
            fallbackCost,multiplicity,firstCost,secondCost);
        push();return applied;
    }
    bool advanceReaderEpoch()noexcept{return budget_.advanceReaderEpoch();}
    bool refreshAdmission(voice_admission::Budget& admission,Word background545FC)noexcept {
        if(!pull()||!hooks_.publishCounts())return false;
        return budget_.refreshAdmission(admission,background545FC,memory_.fading54142,
            quality_.spanY2A,quality_.cooldown54144);
    }
    // Separate actual P53855 aging, after the intervening original services.
    bool finishGlobalService()noexcept {
        if(!pull())return false;
        quality_owner::Owner owner(quality_,physical_,resources_);
        return owner.finishGlobalService(budget_.snapshot().state.busy);
    }
    const Startup& snapshot()const noexcept{return budget_.snapshot();}
private:
    bool ready()const noexcept{return quality_.valid()&&physical_.valid()&&resources_.valid();}
    bool pull()noexcept{return Hooks::readAccounting(memory_,budget_.accounting());}
    void push()noexcept{Hooks::writeAccounting(memory_,budget_.snapshot().state);}
    Memory& memory_;quality_owner::State& quality_;
    quality_owner::PhysicalBank& physical_;const quality_owner::Resources& resources_;
    Hooks hooks_;SingleOwner<Hooks> budget_;
};
} // namespace virion::ti2::graph_budget
