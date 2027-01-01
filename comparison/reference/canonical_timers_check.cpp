#include "virion/ti2_canonical_timers.hpp"
#include "dsp56kEmu/dsp.h"
#include "dsp56kEmu/interrupts.h"

#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <vector>

namespace {
namespace timers=virion::ti2::canonical_timers;
using namespace dsp56k;
static_assert(!g_useJIT, "Use matching FORCE_INTERPRETER archives");

constexpr unsigned timerControl=0xffff8f, firstVector=0x54, lastVector=0x5e;
constexpr unsigned callSite=0x1e10, idleSite=0x1e12, firstHandler=0x1e40;
constexpr unsigned irqLog=0x1d00;
constexpr unsigned startupEntry=0x4f34d, startupLoad=0xffdff8;

struct Seed {EMemArea area;unsigned address,value;};

void require(bool condition,const char* failure){
    if(!condition)throw std::runtime_error(failure);
}

struct Counts {
    unsigned writes=0,updates=0,polls=0,requests=0,multiple=0,formerlyOutside=0;
    unsigned delayed=0,overdue=0;
    std::array<unsigned,6> vectors{};
    std::uint64_t checks=0;
};

class Check {
    DefaultMemoryValidator validator_;
    PeripheralsNop y_;
    Peripherals56362 x_;
    Memory memory_{validator_,0x100000,0x100000,0x20000};
    DSP dsp_{memory_,&x_,&y_};
    timers::Owner candidate_;
    Counts& counts_;

    std::uint64_t instruction()const noexcept{return dsp_.getInstructionCounter();}

    void equal(const char* field,unsigned address,std::uint64_t want,std::uint64_t original){
        ++counts_.checks;
        if(want==original)return;
        std::cerr<<field<<" X/vector="<<std::hex<<address<<" native="<<want
                 <<" original="<<original<<std::dec<<" instruction="<<instruction()<<'\n';
        throw std::runtime_error("timer differential");
    }

    void comparePorts(){
        for(unsigned address=0xffff84;address<=timerControl;++address){
            const auto port=candidate_.read(address);
            require(bool(port),"missing candidate timer MMIO register");
            equal("port",address,*port,x_.read(address,Nop));
        }
    }

    void status(unsigned word){
        require(dsp_.writeReg(Reg_SR,TReg24(word)),"write original interrupt mask");
    }

    void runIdle(unsigned count){
        for(unsigned i=0;i<count;++i){
            dsp_.setPC(idleSite);
            dsp_.execInterpreter();
        }
    }

    void compareQueued(const timers::Result& expected){
        for(unsigned vector=firstVector;vector<=lastVector;vector+=2){
            bool requested=false;
            for(unsigned i=0;i<expected.eventCount;++i)
                requested|=expected.vectors[i]==vector;
            equal("pending",vector,requested,dsp_.hasPendingInterrupt(vector));
        }
        if(!expected.eventCount)return;
        // Test-only handlers make the original pending FIFO visible. They
        // append their vector to fixture scratch, then return.
        require(dsp_.writeReg(Reg_R3,TReg24(irqLog)),"reset original fixture IRQ cursor");
        for(unsigned i=0;i<6;++i)memory_.set(MemArea_X,irqLog+i,0);
        status(0);
        dsp_.setPC(idleSite);
        for(unsigned step=0;step<96&&dsp_.hasPendingInterrupts();++step){
            const auto pc=unsigned(dsp_.getPC().var);
            if(pc!=idleSite&&pc>=idleSite+2&&pc<firstHandler)dsp_.setPC(idleSite);
            dsp_.execInterpreter();
        }
        status(0x300);
        require(!dsp_.hasPendingInterrupts(),"original test IRQ did not drain");
        TReg24 cursor;
        require(dsp_.readReg(Reg_R3,cursor),"read fixture IRQ cursor");
        equal("IRQ count",0,expected.eventCount,unsigned(cursor.var)-irqLog);
        for(unsigned i=0;i<expected.eventCount;++i){
            const auto vector=expected.vectors[i];
            equal("IRQ FIFO",vector,vector,memory_.get(MemArea_X,irqLog+i));
            ++counts_.vectors[(vector-firstVector)/2];
        }
    }

public:
    Check(const std::vector<Seed>& seeds,bool slave,unsigned interval,Counts& counts):counts_(counts){
        for(const auto& word:seeds)
            memory_.set(word.area,word.address,word.value);
        require(candidate_.prepareCold(interval)==timers::Status::applied,"candidate timer preparation");
        status(0x300);
        // Service the original timer explicitly at each declared instruction
        // boundary. Other ports remain in their original freshly reset state.
        x_.disableTimers(true);
        x_.getTimers().setTimerUpdateInterval(interval);
        memory_.set(MemArea_Y,0x48293,slave?0x8000:0);
        write(timerControl,0x2800); // the earlier P5211F timer-control word
        dsp_.memWriteP(callSite,0xbf080);
        dsp_.memWriteP(callSite+1,startupEntry);
        dsp_.memWriteP(idleSite,0);
        dsp_.memWriteP(idleSite+1,0);
        dsp_.setPC(callSite);
        for(unsigned step=0;unsigned(dsp_.getPC().var)!=idleSite&&step<40;++step)
            dsp_.execInterpreter();
        require(unsigned(dsp_.getPC().var)==idleSite&&!dsp_.hasPendingInterrupts(),
                "authentic timer startup did not return");
        for(unsigned timer=0;timer<(slave?1u:3u);++timer){
            const auto address=timerControl-4*timer;
            require(candidate_.write(address-1,startupLoad,instruction())==timers::Status::applied&&
                        candidate_.write(address,timer?0x1277:0x1371,instruction())==timers::Status::applied,
                    "candidate startup timer stores");
        }
        comparePorts();
        // Reuse the DSP's encodings of immediate-to-X0 at P4F350 and
        // X0-to-postincrement-R3 at P54E62 in the independent IRQ fixture.
        const auto loadX0=memory_.get(MemArea_P,0x4f350);
        const auto storeX0=memory_.get(MemArea_P,0x54e62);
        for(unsigned i=0;i<6;++i){
            const auto vector=firstVector+2*i;
            const auto handler=firstHandler+4*i;
            dsp_.memWriteP(vector,0xbf080);
            dsp_.memWriteP(vector+1,handler);
            dsp_.memWriteP(handler,loadX0);
            dsp_.memWriteP(handler+1,vector);
            dsp_.memWriteP(handler+2,storeX0);
            dsp_.memWriteP(handler+3,0x000004); // RTI
        }
    }

    void write(unsigned address,unsigned raw){
        require(candidate_.write(address,raw,instruction())==timers::Status::applied,
                "candidate timer MMIO write");
        x_.write(address,raw);
        ++counts_.writes;
        comparePorts();
    }

    void step(unsigned retired){
        runIdle(retired);
        const auto now=instruction();
        const auto result=candidate_.service(now);
        require(bool(result),"candidate timer service");
        const auto delay=x_.getTimers().exec();
        equal("deadline",0,result.delayInstructions,delay);
        equal("absolute deadline",0,candidate_.snapshot().nextService,now+delay);
        comparePorts();
        compareQueued(result);
        ++counts_.polls;
        counts_.updates+=result.updated;
        counts_.delayed+=!result.updated;
        counts_.overdue+=!delay;
        counts_.requests+=result.eventCount;
        counts_.multiple+=result.eventCount>1;
    }
};
}

int main(int argc,char** argv)try{
    require(argc==2,"usage: canonical_timers_check LOADER_SEED");
    std::vector<Seed> seeds;
    std::ifstream input(argv[1]);
    unsigned area,address,value;
    while(input>>std::hex>>area>>address>>value)seeds.push_back({EMemArea(area),address,value});
    require(input.eof()&&!seeds.empty(),"authenticated loader seed required");

    Counts counts;
    for(unsigned scene=0;scene<16;++scene){
        const bool slave=bool(scene&1);
        const unsigned interval=(scene&2)?2u:2048u;
        auto check=std::make_unique<Check>(seeds,slave,interval,counts);
        const unsigned lanes=slave?1u:3u;
        for(unsigned lane=0;lane<lanes;++lane){
            const auto control=timerControl-4*lane;
            const unsigned load=(scene&4)?0xffffe0+lane*2:startupLoad;
            if(scene&4)check->write(control-1,load);
            const unsigned compare=(scene&8)?0:(scene&4)?load+7:0xfffff8;
            check->write(control-2,compare);
            check->write(control,0x1271|((scene&2)?0:6));
            if(scene&1){
                check->write(control-3,load-5);
                ++counts.formerlyOutside;
            }else check->write(control-3,0xfffffa);
        }
        for(auto delta:{0u,1u,2u,17u,63u,2047u,2048u,4097u,16417u})
            check->step(delta);
        for(unsigned lane=0;lane<lanes;++lane){
            const auto control=timerControl-4*lane;
            check->write(control,0x301270); // explicit flag clear while disabling PWM
            check->write(control-2,0xfffffb);
            check->write(control,0x1277); // a live re-enable does not reload the prior PWM count
        }
        for(auto delta:{0u,3u,34u,8194u,32805u})check->step(delta);
    }
    require(counts.formerlyOutside&&counts.requests&&counts.multiple&&counts.delayed&&counts.overdue,
            "timer coverage is vacuous");
    for(auto vectors:counts.vectors)require(vectors!=0,"one original Timer vector was never delivered");
    std::cout<<"PASS original TI2 PWM timers roles=16 polls="<<counts.polls
             <<" updates="<<counts.updates<<" writes="<<counts.writes
             <<" IRQ="<<counts.requests<<" multisource="<<counts.multiple
             <<" early="<<counts.delayed<<" overdue="<<counts.overdue
             <<" exact_checks="<<counts.checks<<'\n';
    return 0;
}catch(const std::exception& e){
    std::cerr<<e.what()<<'\n';
    return 1;
}
