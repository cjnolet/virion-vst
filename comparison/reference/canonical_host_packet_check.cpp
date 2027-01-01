#include <virion/ti2_canonical_frame_service.hpp>
#include <virion/ti2_canonical_single_packet.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include "dsp56kEmu/dsp.h"

#include <array>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string_view>
#include <vector>

using namespace dsp56k;
namespace service=virion::ti2::canonical_frame_service;
namespace mem=virion::ti2::canonical_memory;
namespace bus=virion::ti2::canonical_bus;

namespace {
constexpr unsigned stub=0x1ef0,returned=0x1ef2,hostControl=0xffffc2;
constexpr unsigned buffer=0x4c400,blob=0x47b51;
constexpr std::array<unsigned,12> packetWords{{
    0x482bd,0x482be,0x482bf,0x482c0,0x482c1,0x482c2,0x482c7,0x482e2,0x482e4,0x482e5,0x482e6,0x482e7}};

static_assert(!g_useJIT,"Matching interpreter reference required");

void require(bool ok,const char* message){
    if(!ok)throw std::runtime_error(message);
}
service::Word word(unsigned value){
    return service::Word(dsp_lab::sign_extend(value&0xffffffu,24));
}
mem::Area area(unsigned index){
    return index==0?mem::Area::p:index==1?mem::Area::x:mem::Area::y;
}
bool sameRegisters(const service::Registers& a,const service::Registers& b){
    return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&
        a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;
}
bool sameStack(const service::ReturnStack& a,const service::ReturnStack& b){
    if(a.size!=b.size)return false;
    for(unsigned i=0;i<a.size;++i)if(a.top[i]!=b.top[i])return false;
    return true;
}
struct StoppedCall {
    unsigned endpoint=0;
    service::Registers registers{};
    service::ReturnStack stack{};
    std::optional<unsigned> loopAddress{};
    std::uint64_t checked=0;
    bool matches=true;
    int control=0;
};
struct StopAtUnsupported {
    StoppedCall& witness;
    Memory& original;

    template<class Read,class Writes>
    service::Status operator()(unsigned entry,service::Registers& values,const Read& read,Writes&,
                               const service::ReturnStack* stack,std::optional<unsigned> loopAddress)const noexcept {
        witness.endpoint=entry;
        witness.registers=values;
        if(stack)witness.stack=*stack;
        witness.loopAddress=loopAddress;
        for(const auto space:{service::Space::x,service::Space::y}){
            const auto bank=space==service::Space::x?MemArea_X:MemArea_Y;
            const auto end=space==service::Space::x?mem::Owner::end:mem::Owner::externalBegin;
            for(unsigned at=0;at<end;++at){
                if(read(space,at)!=word(original.get(bank,at))){
                    witness.matches=false;
                    return service::Status::unsupportedCall;
                }
                ++witness.checked;
            }
        }
        witness.control=read(service::Space::x,hostControl).value_or(-99);
        return service::Status::unsupportedCall;
    }
};
struct ObserveLifecycle {
    service::ReturnStack& stack;
    std::optional<unsigned>& loopAddress;
    StopAtUnsupported stop;

    template<class Read,class Writes>
    service::Status operator()(unsigned entry,service::Registers& values,const Read& read,Writes& writes,
                               const service::ReturnStack* actual,std::optional<unsigned> actualLA)const noexcept {
        if(entry!=0x541fe)return stop(entry,values,read,writes,actual,actualLA);
        if(actual)stack=*actual;
        loopAddress=actualLA;
        const virion::ti2::canonical_single_packet::Calls<virion::ti2::canonical_receiver_services::ReceiverCalls,
                                                          StopAtUnsupported> calls{{},stop};
        return calls(entry,values,read,writes,actual,actualLA);
    }
};
}

int main(int argc,char** argv){try {
    if(argc<2||argc>4)return 2;
    const bool authored=argc>=3;
    const bool forcedEditBuffer=argc==4&&std::string_view(argv[3])=="--forced-edit-buffer";
    if(argc==4&&!forcedEditBuffer)return 2;
    std::array<unsigned char,512> payload{};
    if(authored){
        std::ifstream program(argv[2],std::ios::binary);
        require(bool(program.read(reinterpret_cast<char*>(payload.data()),payload.size()))&&
                program.peek()==std::char_traits<char>::eof()&&payload[0]<=12,"authored Single fixture");
    }
    std::vector<mem::Seed> seeds;
    std::ifstream input(argv[1]);
    unsigned bank,address,value;
    while(input>>std::hex>>bank>>address>>value)seeds.push_back({area(bank),address,word(value)});
    require(input.eof(),"firmware seed");
    virion::ti2::canonical_startup::Owner seedOwner;
    require(seedOwner.freshOsTirusAllocation()==virion::ti2::canonical_startup::Status::applied&&
            seedOwner.load(seeds.data(),seeds.size())==virion::ti2::canonical_startup::Status::applied,"seed owner");
    DefaultMemoryValidator validator;
    Peripherals56367 py;
    Peripherals56362 px(&py);
    Memory original(validator,0x100000,0x100000,0x20000);
    auto cpu=std::make_unique<DSP>(original,&px,&py);
    auto& dsp=*cpu;
    constexpr std::array<std::pair<EMemArea,unsigned>,6> guardSlots{{
        {MemArea_X,0x1ffff},{MemArea_Y,0x1ffff},{MemArea_P,0x1ffff},
        {MemArea_X,0x20000},{MemArea_X,0x20001},{MemArea_X,0x20002}}};
    std::array<unsigned,guardSlots.size()> guards{};
    for(unsigned i=0;i<guards.size();++i)guards[i]=original.get(guardSlots[i].first,guardSlots[i].second);
    using Journal=virion::ti2::program_context::Journal;
    auto writes=std::make_unique<Journal>();
    const auto wr=[&](EReg which,unsigned data){dsp.writeReg(which,TReg24(data&0xffffffu));};
    const auto reg=[&](EReg which){TReg24 result;dsp.readReg(which,result);return unsigned(result.var);};
    const auto capture=[&](){
        service::Registers q;
        for(unsigned i=0;i<8;++i){q.r[i]=reg(EReg(Reg_R0+i));q.m[i]=reg(EReg(Reg_M0+i));q.n[i]=reg(EReg(Reg_N0+i));}
        q.x0=word(reg(Reg_X0));q.x1=word(reg(Reg_X1));q.y0=word(reg(Reg_Y0));q.y1=word(reg(Reg_Y1));
        TReg56 a,b;
        require(dsp.readReg(Reg_A,a)&&dsp.readReg(Reg_B,b),"accumulators");
        q.a=dsp_lab::sign_extend(a.var,56);q.b=dsp_lab::sign_extend(b.var,56);
        return q;
    };
    const auto captureStack=[&](){
        service::ReturnStack stack;
        stack.size=reg(Reg_SP);
        require(stack.size<=15,"original packet call stack");
        for(unsigned i=0;i<stack.size;++i)stack.top[i]=hiword(dsp.readRegs().ss[(stack.size-i)&0xfu]).var;
        return stack;
    };
    const auto load=[&](const service::Registers& q){
        wr(Reg_SR,0x300);wr(Reg_SP,0);wr(Reg_LA,0x12345);wr(Reg_LC,7);
        require(dsp.writeReg(Reg_SC,TReg5(0)),"stack setup");
        for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),q.r[i]);wr(EReg(Reg_M0+i),q.m[i]);wr(EReg(Reg_N0+i),q.n[i]);}
        wr(Reg_X0,unsigned(q.x0));wr(Reg_X1,unsigned(q.x1));wr(Reg_Y0,unsigned(q.y0));wr(Reg_Y1,unsigned(q.y1));
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(q.a)&0xffffffffffffffULL));
        dsp.writeReg(Reg_B,TReg56(std::uint64_t(q.b)&0xffffffffffffffULL));
    };
    const auto registerDifference=[&](const service::Registers& q,const service::Registers& truth){
        std::cerr<<std::hex;
        for(unsigned i=0;i<8;++i){
            if(q.r[i]!=truth.r[i])std::cerr<<"R"<<i<<' '<<q.r[i]<<'/'<<truth.r[i]<<'\n';
            if(q.m[i]!=truth.m[i])std::cerr<<"M"<<i<<' '<<q.m[i]<<'/'<<truth.m[i]<<'\n';
            if(q.n[i]!=truth.n[i])std::cerr<<"N"<<i<<' '<<q.n[i]<<'/'<<truth.n[i]<<'\n';
        }
        std::cerr<<"X "<<q.x0<<'/'<<truth.x0<<' '<<q.x1<<'/'<<truth.x1
                 <<" Y "<<q.y0<<'/'<<truth.y0<<' '<<q.y1<<'/'<<truth.y1
                 <<" A "<<q.a<<'/'<<truth.a<<" B "<<q.b<<'/'<<truth.b<<std::dec<<'\n';
    };
    constexpr std::array<unsigned,17> entries{{0x5256c,0x5257b,0x5258d,0x52594,0x5259a,0x525af,0x525c4,0x525e0,
                                              0x52672,0x52692,0x52f75,0x561aa,0x51dc5,0x52742,
                                              0x529ed,0x529cd,0x529f9}};
    std::array<unsigned,entries.size()> visits{};
    std::uint64_t checked=0;
    unsigned packedWords=0,collectorBytes=0,invalidSelectors=0,blocked=0,forced=0,sentinel=0,activation=0,lifecycle=0,confirmed=0;
    unsigned recordsChecked=0,legacyConfirmations=0;
    unsigned authoredCallbacks=0,authoredReceivers=0,authoredRecords=0;
    unsigned defaultRecords=0,defaultReceivers=0,forcedResetCalls=0,upgradeStages=0,upgradeReplies=0;
    constexpr std::array<unsigned,12> migrationEntries{{
        0x52747,0x5276d,0x52785,0x5279a,0x527aa,0x52807,0x5282d,0x52862,0x52907,0x5294f,0x5297a,0x529aa}};
    for(unsigned scene=authored?13:0;scene<(authored?14:13);++scene){
        const bool checkCatalog=scene==12;
        const bool checkLifecycle=authored||scene==8||scene==10||scene==11;
        const bool checkConfirmation=scene==8||scene==10;
        const bool checkBody=scene==1||checkLifecycle;
        const unsigned programPart=forcedEditBuffer?0:scene==1?15:scene==10?7:3;
        auto native=seedOwner.memory();
        for(unsigned at=0;at<mem::Owner::end;++at){
            original.set(MemArea_X,at,0);
            if(at<mem::Owner::externalBegin){original.set(MemArea_Y,at,0);original.set(MemArea_P,at,0);}
        }
        for(unsigned i=0;i<guards.size();++i)original.set(guardSlots[i].first,guardSlots[i].second,guards[i]);
        for(const auto& seed:seeds)
            original.set(seed.area==mem::Area::p?MemArea_P:seed.area==mem::Area::x?MemArea_X:MemArea_Y,
                         seed.address,unsigned(seed.value)&0xffffffu);
        const auto x=[&](unsigned at,service::Word data){
            original.set(MemArea_X,at,unsigned(data)&0xffffffu);
            require(native.write(mem::Area::x,at,data)==mem::Status::applied,"RAM fixture");
        };
        const auto y=[&](unsigned at,service::Word data){
            original.set(MemArea_Y,at,unsigned(data)&0xffffffu);
            require(native.write(mem::Area::y,at,data)==mem::Status::applied,"RAM fixture");
        };
        x(0x48157,scene&1?1:0);x(0x482be,0);x(0x482bf,0);x(0x482c0,0x101);
        x(0x482e3,scene==4?1:scene==5?-1:0);x(0x5586a,scene==6?1:0);x(0x25,0x4ca80);x(0x26,0x4ca80);
        if(checkBody){
            const unsigned physicalPart=authored||scene==8?0xc40:0x71040,descriptor=0x79000;
            // The boot phase binds these slots before a user preset enters.
            x(0x48469+programPart,int(physicalPart));x(physicalPart+0x126,int(descriptor));
            x(0x54133,int(descriptor));x(0x1f3a,int(0x100000+programPart));
            if(checkLifecycle){
                for(unsigned at=0;at<0x3f;++at){x(0x1f38+at,0);x(descriptor+at,0);}
                x(0x1f3a,int(0x100000+programPart));x(0x1f3b,0x40000);x(0x1f76,int(physicalPart));
                x(0x54131,int(descriptor));x(0x54132,int(descriptor));
                x(0x53b03,0x53983);x(0x53b04,0x53985);x(0x53b05,0x53b03);x(0x53b06,0x8000);
                x(0x53983,0x80000);x(0x53984,0x8000);
                for(unsigned at=0x53b07;at<=0x53b0d;++at)x(at,0);
                for(unsigned at=0;at<0x100;++at)x(0x7e800+at,0);
                const unsigned physicalPartY=virion::ti2::program_context::partY(physicalPart);
                y(physicalPartY+0x9e,0x7e800);y(physicalPartY+0x99,0);y(physicalPartY+0x118,0);
                x(physicalPart+0x95,0);x(0x49a61,0);
                for(unsigned at=0;at<80;++at)x(0x49a62+at,0);
                x(0x4994e,0);
                y(0x48352,scene==10?1:0);x(0x2a,scene==10?0x4cc1b:0x4cc00);
                if(forcedEditBuffer){
                    y(0x48467,0);y(0x48468,int(physicalPart));x(0x29,0x4cc00);
                    x(0x49236,1);y(0x7c,-0x40000);y(0x16,1);
                }
            }
        }
        if(scene==9){x(0x48176,0x52f89);y(0x48467,1);}
        if(checkCatalog){
            // A separate full-length table exercises the real 513th
            // sentinel check while using the original literal RTS receiver.
            y(0x48479,0x82000);y(0x482e6,0xc40);
            for(unsigned record=0;record<512;++record){
                x(0x82000+2*record,int(record));x(0x82001+2*record,0x101);
            }
            x(0x82400,0);x(0x82401,0x52f89);
        }
        px.write(hostControl,0x42);
        bus::Peripherals peripherals;
        const bus::Seed io{service::Space::x,hostControl,word(px.read(hostControl,Instruction(0)))};
        require(peripherals.prepareActual(&io,1)==bus::Status::applied,"host control");
        const bus::ReadView read{&native,&peripherals};
        // A real header, wrong family, wrong marker, busy positive/negative,
        // blocked intake, forced Single, and a complete ordinary Single body.
        std::vector<unsigned> symbols{scene==2?0xf47455u:scene==3?0xf47554u:0xf47555u};
        if(checkBody||scene==7||scene==9)
            symbols.push_back(scene==7||scene==9||forcedEditBuffer?0x104000:0x100000+(programPart<<8));
        if(checkBody){
            for(unsigned i=0;i<513;i+=3){
                const auto byte=[&](unsigned at){
                    if(at>=512)return 0u;
                    if(authored)return unsigned(payload[at]);
                    return at==0?(scene==11?11u:12u):(37*at+scene)&127u;
                };
                symbols.push_back((byte(i)<<16)|(byte(i+1)<<8)|byte(i+2));
            }
        }
        service::Registers state;
        state.m.fill(0xffffff);
        state.b=0x112233456789;state.a=-0x123456789abc;
        unsigned writeAt=scene==8?buffer+0x1ff:buffer;
        bool rejected=false;
        for(unsigned i=0;i<symbols.size();++i){
            const unsigned nextAt=buffer+((writeAt+1-buffer)&0x1ff);
            if(!checkCatalog){x(writeAt,word(symbols[i]));x(0x28,int(writeAt));x(0x27,int(nextAt));}
            writeAt=nextAt;
            const unsigned terminal=scene==7&&i==1?0x52ef9:scene==9&&i==1?0x51474:
                checkBody&&i+1==symbols.size()?(checkLifecycle?0x519b0:0x541fe):returned;
            const auto before=state;
            load(state);original.set(MemArea_P,stub,0x0bf080);original.set(MemArea_P,stub+1,checkCatalog?0x52f75:0x52275);
            dsp.setPC(stub);
            const bool defaultPhase=forcedEditBuffer&&i==1;
            if(authored&&(defaultPhase||i+1==symbols.size())){
                const virion::ti2::canonical_single_packet::Calls<> packet;
                unsigned stepsUsed=0;
                const auto seek=[&](unsigned stop){
                    while(unsigned(dsp.getPC().var)!=stop&&stepsUsed++<300000){
                        const auto current=unsigned(dsp.getPC().var);
                        if(current==returned||dsp.hasPendingInterrupts())return false;
                        if(current==0x52f87)++(defaultPhase?defaultRecords:authoredRecords);
                        if(!defaultPhase){
                            for(const auto entry:migrationEntries)upgradeStages+=current==entry;
                            if(current==0x529cd)++upgradeReplies;
                        }
                        dsp.execInterpreter();
                    }
                    return unsigned(dsp.getPC().var)==stop&&!dsp.hasPendingInterrupts();
                };
                const auto witnessed=[&](unsigned entry,service::Registers& values,const auto& pendingRead,auto& pending,
                                         const service::ReturnStack* stack,std::optional<unsigned> loopAddress){
                    if(!seek(entry)||!stack||!sameStack(*stack,captureStack())||loopAddress!=reg(Reg_LA)||
                       !sameRegisters(values,capture())){
                        std::cerr<<"authored receiver entry pc="<<std::hex<<entry<<" original="<<dsp.getPC().var
                                 <<std::dec<<" record="<<authoredRecords<<'\n';
                        registerDifference(values,capture());
                        return service::Status::invalidInput;
                    }
                    if(stack->top[0]==0x52f88)++(defaultPhase?defaultReceivers:authoredReceivers);
                    if(defaultPhase&&(entry==0x536e1||entry==0x5332b||entry==0x543b2))++forcedResetCalls;
                    const auto status=packet(entry,values,pendingRead,pending,stack,loopAddress);
                    if(status!=service::Status::applied){
                        std::cerr<<"authored receiver rejected pc="<<std::hex<<entry
                                 <<std::dec<<" record="<<authoredRecords<<" status="<<unsigned(status)<<'\n';
                        return status;
                    }
                    if(!seek(stack->top[0])||!sameRegisters(values,capture())){
                        std::cerr<<"authored receiver return pc="<<std::hex<<entry<<" original="<<dsp.getPC().var
                                 <<std::dec<<" record="<<authoredRecords<<'\n';
                        registerDifference(values,capture());
                        return service::Status::invalidInput;
                    }
                    for(std::size_t j=0;j<pending.size();++j){
                        const auto key=pending.at(j)->address;
                        const unsigned at=key&0xffffffu;
                        const auto area=key>>24;
                        const auto bank=area==0?MemArea_X:area==1?MemArea_Y:MemArea_P;
                        const auto expected=at>=0xffff80
                            ?word((area==0?px.read(at,Instruction(0)):py.read(at,Instruction(0))))
                            :word(original.get(bank,at));
                        if(pending.latest(key)!=expected){
                            std::cerr<<"authored receiver RAM pc="<<std::hex<<entry<<" addr="<<key
                                     <<" value="<<pending.latest(key).value_or(-999)<<'/'<<expected
                                     <<std::dec<<" record="<<authoredRecords<<'\n';
                            return service::Status::invalidInput;
                        }
                    }
                    ++authoredCallbacks;
                    return service::Status::applied;
                };
                writes->clear();
                service::ReturnStack caller;
                caller.size=1;caller.top[0]=returned;
                const auto status=service::process(0x52275,state,read,*writes,witnessed,&caller,0x12345);
                if(status!=service::Status::applied){
                    require(sameRegisters(state,before)&&!writes->size(),"authored packet rollback");
                    return 1;
                }
                require(seek(returned)&&sameRegisters(state,capture())&&reg(Reg_SP)==0&&
                        reg(Reg_LA)==0x12345&&reg(Reg_LC)==7,"authored packet original return");
                require(bus::publish(native,peripherals,*writes)==bus::Status::applied,"authored packet publication");
                require(read(service::Space::x,hostControl)==word(px.read(hostControl,Instruction(0))),"authored TX control");
                ++packedWords;
                if(defaultPhase)continue;
                break;
            }
            unsigned steps=0;
            service::ReturnStack originalLifecycleStack;
            unsigned originalLifecycleLA=0,replayStackWrites=0;
            while(unsigned(dsp.getPC().var)!=terminal&&steps++<100000){
                const unsigned pc=unsigned(dsp.getPC().var);
                if(pc==returned)break;
                if(pc==0x541fe){originalLifecycleStack=captureStack();originalLifecycleLA=reg(Reg_LA);}
                if(pc==0x561ec)++replayStackWrites;
                for(unsigned entry=0;entry<entries.size();++entry)visits[entry]+=entries[entry]==pc;
                require(!dsp.hasPendingInterrupts(),"unexpected pending interrupt");
                dsp.execInterpreter();
            }
            if(unsigned(dsp.getPC().var)!=terminal){
                std::cerr<<"original host packet scene="<<scene<<" word="<<i<<" pc="<<std::hex<<dsp.getPC().var
                         <<" expected="<<terminal<<'\n';return 1;
            }
            require(reg(Reg_LA)==0x12345&&reg(Reg_LC)==7&&!dsp.hasPendingInterrupts(),"loop/interrupt frontier");
            writes->clear();
            StoppedCall witness;
            service::ReturnStack caller;
            caller.size=1;caller.top[0]=returned;
            service::ReturnStack nativeLifecycleStack;
            std::optional<unsigned> nativeLifecycleLA;
            const StopAtUnsupported stop{witness,original};
            if(checkLifecycle&&terminal!=returned){
                const auto rejected=service::process(0x52275,state,read,*writes,virion::ti2::canonical_single_packet::Calls<>{});
                require(rejected==service::Status::missingStack&&sameRegisters(state,before)&&!writes->size(),
                        "packet lifecycle without original stack did not roll back");
            }
            const auto status=checkLifecycle
                ?service::process(0x52275,state,read,*writes,ObserveLifecycle{nativeLifecycleStack,nativeLifecycleLA,stop},&caller,0x12345)
                :checkCatalog?service::process(0x52f75,state,read,*writes)
                             :service::process(0x52275,state,read,*writes,stop,&caller,0x12345);
            const auto originalValues=capture();
            const auto report=[&](const service::Registers& got){
                std::cerr<<"host packet scene="<<scene<<" word="<<i<<" status="<<unsigned(status)
                         <<" endpoint="<<std::hex<<witness.endpoint<<" expected="<<terminal<<'\n';
                for(unsigned j=0;j<8;++j)if(got.r[j]!=originalValues.r[j])
                    std::cerr<<"R"<<j<<" native="<<got.r[j]<<" original="<<originalValues.r[j]<<'\n';
                std::cerr<<"X0 "<<got.x0<<'/'<<originalValues.x0<<" X1 "<<got.x1<<'/'<<originalValues.x1
                         <<" Y0 "<<got.y0<<'/'<<originalValues.y0<<" Y1 "<<got.y1<<'/'<<originalValues.y1
                         <<" A "<<got.a<<'/'<<originalValues.a<<" B "<<got.b<<'/'<<originalValues.b<<'\n';
            };
            if(terminal!=returned){
                if(status!=service::Status::unsupportedCall||witness.endpoint!=terminal||
                   !sameRegisters(witness.registers,originalValues)||!sameRegisters(state,before)||writes->size()||
                   !witness.matches||!sameStack(witness.stack,captureStack())||witness.loopAddress!=reg(Reg_LA)){
                    report(witness.registers);return 1;
                }
                checked+=witness.checked;
                require(witness.control==word(px.read(hostControl,Instruction(0))),"rejected packet context peripheral");
                if(terminal==0x52ef9)++forced;
                if(terminal==0x51474)++sentinel;
                if(terminal==0x541fe)++activation;
                if(checkLifecycle){
                    require(sameStack(nativeLifecycleStack,originalLifecycleStack)&&nativeLifecycleLA==originalLifecycleLA,
                            "original program lifecycle callback context");
                    require(replayStackWrites==1&&word(original.get(MemArea_X,0x52032))==int(originalLifecycleStack.size+1),
                            "original program lifecycle stack serialization");
                    ++lifecycle;
                }
                if(checkConfirmation)++confirmed;
                if(scene==11)++legacyConfirmations;
                rejected=true;
                break;
            }
            if(status!=service::Status::applied||!sameRegisters(state,originalValues)){report(state);return 1;}
            require(reg(Reg_SP)==0,"original return stack");
            require(bus::publish(native,peripherals,*writes)==bus::Status::applied,"packet publication");
            require(read(service::Space::x,hostControl)==word(px.read(hostControl,Instruction(0))),"host control result");
            for(unsigned j=0;j<packetWords.size();++j){
                const auto address=packetWords[j];
                require(read(service::Space::x,address)==word(original.get(MemArea_X,address))&&
                        read(service::Space::y,address)==word(original.get(MemArea_Y,address)),"packet context RAM");
            }
            for(std::size_t j=0;j<writes->size();++j){
                const auto at=writes->at(j)->address;
                if(at>=blob&&at<0x47f51&&(at&1u))++collectorBytes;
            }
            if(checkCatalog){
                require(writes->size()==513&&read(service::Space::y,0x48479)==0x82402,"full-length Single catalog completion");
                recordsChecked+=unsigned(writes->size()-1);
            }else ++packedWords;
        }
        if(scene==2||scene==3)++invalidSelectors;
        if(scene==6){require(read(service::Space::x,0x28)==int(buffer),"blocked word consumed");++blocked;}
        const auto compare=[&](mem::Area nativeArea,EMemArea refArea){
            // Rejected timelines were compared in the callback's provisional
            // RAM view. The native caller's committed RAM stayed untouched.
            if(rejected&&nativeArea!=mem::Area::p)return;
            for(unsigned at=0;at<(nativeArea==mem::Area::x?mem::Owner::end:mem::Owner::externalBegin);++at){
                if(nativeArea==mem::Area::p&&(at==stub||at==stub+1))continue;
                if(native.read(nativeArea,at)!=word(original.get(refArea,at))){
                    std::cerr<<"host packet RAM scene="<<scene<<" bank="<<unsigned(nativeArea)<<" address="<<std::hex<<at<<'\n';
                    throw std::runtime_error("complete packet RAM");
                }
                ++checked;
            }
        };
        compare(mem::Area::x,MemArea_X);compare(mem::Area::y,MemArea_Y);compare(mem::Area::p,MemArea_P);
    }
    if(authored){
        require(authoredRecords==512&&authoredReceivers==authoredRecords&&authoredCallbacks>authoredReceivers,
                "authored Single record coverage");
        require(upgradeStages==12u-unsigned(payload[0])&&upgradeReplies==unsigned(payload[0]<12),
                "authored Single migration stages and full-image reply");
        if(forcedEditBuffer)
            require(defaultRecords==15&&defaultReceivers==defaultRecords&&forcedResetCalls==3,
                    "forced edit-buffer default replay and reset coverage");
        std::cout<<"PASS authored Single fixture through actual P52275, activation and registered receivers"
                 <<" version="<<unsigned(payload[0])<<" packedWords="<<packedWords
                 <<" records="<<authoredRecords<<" witnessedCallbacks="<<authoredCallbacks
                 <<" migrationStages="<<upgradeStages<<" upgradeReplies="<<upgradeReplies
                 <<" defaultRecords="<<defaultRecords<<" forcedResetCalls="<<forcedResetCalls
                 <<" exactComparedWords="<<checked<<" maxError=0\n";
        return 0;
    }
    for(const auto count:visits)require(count!=0,"original host packet coverage");
    require(collectorBytes==2040&&invalidSelectors==2&&blocked==1&&forced==1&&sentinel==1&&activation==1&&
            lifecycle==3&&confirmed==2&&legacyConfirmations==1&&recordsChecked==512,
            "host packet coverage counts");
    std::cout<<"PASS P52275 host Single descriptor and body data"
             <<" packedWords="<<packedWords<<" committedBodyBytes="<<collectorBytes
             <<" invalidSelectors="<<invalidSelectors<<" blocked="<<blocked<<" forcedBoundary="<<forced
             <<" catalogSentinel="<<sentinel<<" activationBoundary="<<activation
             <<" originalLifecycle="<<lifecycle<<" confirmationPaths="<<confirmed
             <<" legacyConfirmations="<<legacyConfirmations
             <<" catalogRecords="<<recordsChecked
             <<" exactComparedWords="<<checked<<" maxError=0\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
