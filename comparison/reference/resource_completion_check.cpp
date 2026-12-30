#include "virion/ti2_work_retirement.hpp"
#include "../../tests/ti2_work_retirement_fixture.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <random>
#include <iterator>
#include <vector>
using namespace dsp56k;
namespace r=virion::ti2::resource_completion;
struct Snapshot {
    std::array<virion::ti2::work_retirement::ResourceBlock,4> resources{};
    r::State resourceManager;
    r::Address resourceHead53B09=0,resourceTail53B0A=0,resourceBusy53B0B=0,resourceCursor53B0C=0;
};
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream seed(argv[1]);unsigned area,at,value;
    while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);
    if(!seed.eof()||memory.get(MemArea_P,0x53b8c)!=0x637000||memory.get(MemArea_P,0x53c24)!=0x66f000)return 2;
    auto put=[&](EMemArea a,unsigned location,r::Word w){if(a==MemArea_P)dsp.memWriteP(location,unsigned(w)&0xffffff);else memory.set(a,location,unsigned(w)&0xffffff);};
    auto get=[&](EMemArea a,unsigned location){return r::Word(dsp_lab::sign_extend(memory.get(a,location),24));};
    auto wr=[&](EReg reg,unsigned w){dsp.writeReg(reg,TReg24(w));};
    auto reset=[&](){wr(Reg_SR,0x300);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    struct Command {unsigned source=0,destination=0,count=0,control=0;bool issued=false;} command;
    std::optional<unsigned> resourceR3;unsigned interruptsInRun=0;
    auto run=[&](unsigned start,unsigned stop,unsigned limit=20000){
        command={};resourceR3.reset();interruptsInRun=0;dsp.setPC(start);
        for(unsigned n=0;n<limit;++n) {
            if(unsigned(dsp.getPC().var)==stop)return true;
            const bool pendingBefore=dsp.hasPendingInterrupt(0x18);
            if(unsigned(dsp.getPC().var)==0x53beb){TReg24 observed;dsp.readReg(Reg_R3,observed);resourceR3=observed.var;}
            dsp.execInterpreter();if(pendingBefore&&!dsp.hasPendingInterrupt(0x18))++interruptsInRun;const unsigned pc=dsp.getPC().var;
            if(pc==0x53c11||pc==0xdd1)command={px.getDMA().getDSR(0),px.getDMA().getDDR(0),px.getDMA().getDCO(0),px.getDMA().getDCR(0),true};
        }
        std::cerr<<"timeout "<<std::hex<<start<<" pc="<<dsp.getPC().var<<'\n';return false;
    };
    auto cleanupDma=[&](){
        px.getDMA().setDCR(0,0);dsp.fastForward(0x10000,0x10000);px.getDMA().exec();
        // Only independent-case cleanup: acknowledge an already-accounted
        // pending DMA flag with a fast NOP vector before installing new data.
        const auto a=memory.get(MemArea_P,0x18),b=memory.get(MemArea_P,0x19);
        put(MemArea_P,0x18,0);put(MemArea_P,0x19,0);for(unsigned pc=0x1e10;pc<0x1e50;++pc)put(MemArea_P,pc,0);
        for(unsigned n=0;n<2||dsp.hasPendingInterrupt(0x18);++n){if(n==8)return false;reset();wr(Reg_SR,0);if(!run(0x1e10,0x1e50))return false;}
        put(MemArea_P,0x18,a);put(MemArea_P,0x19,b);
        return !dsp.hasPendingInterrupt(0x18);
    };
    auto deliverDma=[&](){
        if(!dsp.hasPendingInterrupt(0x18))return false;
        reset();wr(Reg_SR,0);put(MemArea_P,0x1e10,0);dsp.setPC(0x1e10);command={};bool entered=false;
        for(unsigned n=0;n<1000;++n){
            const unsigned before=dsp.getPC().var;if(entered&&before==0x1e10)return true;
            dsp.execInterpreter();const unsigned pc=dsp.getPC().var;
            if((pc>=0xdb5&&pc<=0xddf)||(before>=0xdb5&&before<=0xddf))entered=true;
            if(pc==0xdd1)command={px.getDMA().getDSR(0),px.getDMA().getDDR(0),px.getDMA().getDCO(0),px.getDMA().getDCR(0),true};
        }
        std::cerr<<"IRQ delivery timeout "<<std::hex<<dsp.getPC().var<<'\n';return false;
    };
    auto call=[&](unsigned target,unsigned limit=20000){put(MemArea_P,0x1e00,0x0bf080);put(MemArea_P,0x1e01,r::pointer(target));return run(0x1e00,0x1e02,limit);};
    std::mt19937 rng(450045);auto word=[&](){return r::Word(dsp_lab::sign_extend(rng()&0xffffffu,24));};
    std::uint64_t compared=0;unsigned freeCases=0,serviceCases=0,deferCases=0,interruptCases=0,persistentCases=0,allocationCases=0,headerCases=0,retirementCases=0,bootCases=0;
    auto install=[&](const Snapshot& s){
        if(!cleanupDma()){std::cerr<<"pending DMA cleanup failed\n";std::exit(2);}
        px.getDMA().setDSR(0,0);px.getDMA().setDDR(0,0);px.getDMA().setDCO(0,0);
        reset();const auto& m=s.resourceManager;const auto& f=m.free;
        put(MemArea_X,0x53b03,r::pointer(f.base));put(MemArea_X,0x53b04,r::pointer(f.end));put(MemArea_X,0x53b05,r::pointer(f.limit));put(MemArea_X,0x53b06,f.total);
        put(MemArea_X,0x53b07,r::pointer(m.savedR3_53B07));put(MemArea_X,0x53b0d,r::pointer(m.savedChain53B0D));
        put(MemArea_X,f.base-2,f.sentinelStart);put(MemArea_X,f.base-1,f.sentinelSize);
        for(unsigned i=0;i<192;++i){put(MemArea_X,f.base+2*i,r::pointer(f.entries[i].first));put(MemArea_X,f.base+2*i+1,f.entries[i].size);}
        put(MemArea_X,0x53b09,r::pointer(s.resourceHead53B09));put(MemArea_X,0x53b0a,r::pointer(s.resourceTail53B0A));put(MemArea_X,0x53b0b,r::pointer(s.resourceBusy53B0B));put(MemArea_X,0x53b0c,r::pointer(s.resourceCursor53B0C));
        put(MemArea_Y,0x4d,m.sourceY4D);put(MemArea_Y,0x4c,-1);
        for(unsigned i=0;i<m.heap.count;++i)put(MemArea_X,m.heap.base+i,m.heap.data[i]);
        wr(Reg_R3,m.originalR3);
    };
    auto compare=[&](const Snapshot& s,const char* kind,unsigned row){
        auto equal=[&](EMemArea a,unsigned location,r::Word expected){++compared;const auto actual=get(a,location);if(actual==expected)return true;
            std::cerr<<kind<<' '<<row<<" cell="<<std::hex<<location<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
        const auto& m=s.resourceManager;const auto& f=m.free;
        for(const auto& cell:std::array<std::pair<unsigned,r::Word>,10>{{{0x53b03,r::pointer(f.base)},{0x53b04,r::pointer(f.end)},{0x53b05,r::pointer(f.limit)},{0x53b06,f.total},{0x53b07,r::pointer(m.savedR3_53B07)},{0x53b0d,r::pointer(m.savedChain53B0D)},
            {0x53b09,r::pointer(s.resourceHead53B09)},{0x53b0a,r::pointer(s.resourceTail53B0A)},{0x53b0b,r::pointer(s.resourceBusy53B0B)},{0x53b0c,r::pointer(s.resourceCursor53B0C)}}})if(!equal(MemArea_X,cell.first,cell.second))return false;
        for(unsigned i=0;i<192;++i)if(!equal(MemArea_X,f.base+2*i,r::pointer(f.entries[i].first))||!equal(MemArea_X,f.base+2*i+1,f.entries[i].size))return false;
        for(unsigned i=0;i<m.heap.count;++i)if(!equal(MemArea_X,m.heap.base+i,m.heap.data[i]))return false;
        return true;
    };
    auto compareCommand=[&](const r::Dma& expected,const char* kind,unsigned row){
        if(!command.issued)return true;
        if(command.source==expected.source&&command.destination==expected.destination&&command.count==unsigned(expected.counter)&&command.control==(expected.control|0x800000u)){compared+=4;return true;}
        std::cerr<<kind<<" command "<<row<<' '<<std::hex<<command.source<<' '<<command.destination<<' '<<command.count<<' '<<command.control<<" expected "<<expected.source<<' '<<expected.destination<<' '<<expected.counter<<' '<<expected.control<<'\n';return false;
    };
    std::ifstream bootStream(argv[2],std::ios::binary);
    const std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(bootStream)),{});
    const auto boot=r::BootResource::parse(bytes.data(),bytes.size());if(!boot)return 2;
    std::vector<r::Word> bootHeap(unsigned(boot->size));
    for(unsigned n=0;n<4;++n) {
        Snapshot original;auto& m=original.resourceManager;
        m.heap={bootHeap.data(),boot->first,bootHeap.size()};m.sourceY4D=word();
        m.free.base=m.free.end=boot->tableBase;m.free.limit=boot->tableLimit;
        m.free.entries=boot->initial;m.free.sentinelStart=boot->sentinelStart;m.free.sentinelSize=boot->sentinelSize;
        m.free.total=word();m.originalR3=rng()&0xfffff;m.savedR3_53B07=rng()&0xfffff;m.savedChain53B0D=rng()&0xfffff;
        original.resourceHead53B09=0x76000;original.resourceTail53B0A=0x76100;original.resourceBusy53B0B=0x76080;original.resourceCursor53B0C=0x76180;
        for(auto& w:bootHeap)w=word();install(original);auto expected=original;
        if(r::initialize(expected,*boot,m.heap,m.sourceY4D)!=r::Status::applied||!call(0x53c3b,2000000)||!compare(expected,"boot",n))return 1;
        ++bootCases;
    }
    std::array<r::Word,512> payload{};
    auto base=[&](){
        Snapshot s;auto& m=s.resourceManager;m.configured=true;m.heap={payload.data(),0x76000,payload.size()};
        m.sourceY4D=word();m.originalR3=rng()&0xfffff;m.savedR3_53B07=rng()&0xffffff;m.savedChain53B0D=rng()&0xffffff;
        m.free.base=m.free.end=0x53983;m.free.limit=0x53b03;m.free.total=word();
        for(auto& entry:m.free.entries){entry.first=rng()&0xffffff;entry.size=word();}
        for(auto& w:payload)w=word();return s;
    };
    for(unsigned n=0;n<32768;++n) {
        auto s=base();auto& f=s.resourceManager.free;const unsigned count=1+rng()%16;f.end=f.base+count*2;
        for(unsigned i=0;i<count;++i)f.entries[i]={0x80000+i*128,r::Word(1+rng()%64)};
        const bool high=n%2,checked=n%4>=2;
        const auto requested=r::Word(checked?1+rng()%72:1+rng()%unsigned(f.entries[rng()%count].size));
        install(s);auto expected=s;
        const auto result=r::allocateInterval(expected.resourceManager,requested,high,checked);
        wr(Reg_Y0,unsigned(requested));
        const unsigned pc=checked?(high?0x53b54:0x53b38):(high?0x53b23:0x53b0f);
        if(!call(pc)||!compare(expected,"allocate",n))return 1;
        TReg24 actual;dsp.readReg(Reg_Y1,actual);
        if(unsigned(actual.var)!=(result.status==r::Status::applied?result.first:0)){std::cerr<<"allocation result "<<n<<'\n';return 1;}
        ++allocationCases;
        s=base();s.resourceManager.free.end=s.resourceManager.free.base+2;
        s.resourceManager.free.entries[0]={0x76000,512};
        const auto payloadSize=r::Word(rng()%128),previous=n%2?0x74000:0;
        install(s);put(MemArea_X,0x1f8a,previous);wr(Reg_R6,0x1f8a);wr(Reg_Y0,unsigned(payloadSize));
        expected=s;const auto linked=r::allocate(expected,payloadSize,previous);
        if(linked.status!=r::Status::applied||!call(0x53b71)||!compare(expected,"header",n))return 1;
        dsp.readReg(Reg_Y1,actual);if(unsigned(actual.var)!=linked.first||get(MemArea_X,0x1f8a)!=r::pointer(linked.chain))return 1;
        ++headerCases;
    }
    for(unsigned n=0;n<32768;++n) {
        auto s=base();auto& f=s.resourceManager.free;const unsigned count=rng()%16;f.end=f.base+2*count;
        for(unsigned i=0;i<count;++i)f.entries[i]={0x80000+i*128,r::Word(1+rng()%48)};
        const unsigned gap=rng()%(count+1);
        const unsigned low=gap?f.entries[gap-1].first+unsigned(f.entries[gap-1].size):0x7ffc0;
        const unsigned high=gap<count?f.entries[gap].first:low+64;
        unsigned first=low+1,size=high-low-2;
        if(n%4==0&&gap){first=low;size=(high-low)/2;}
        if(n%4==1&&gap<count){size=(high-low)/2;first=high-size;}
        if(n%4==2&&gap&&gap<count){first=low;size=high-low;}
        install(s);auto expected=s;const auto status=r::freeInterval(expected.resourceManager,first,r::Word(size));
        if(status!=r::Status::applied)return 2;
        wr(Reg_Y1,first);wr(Reg_Y0,size);
        if(!call(0x53b8c)||!compare(expected,"free",n)) {
            std::cerr<<"free inputs count="<<std::dec<<count<<" gap="<<gap<<" first="<<std::hex<<first<<" size="<<size<<'\n';
            for(unsigned j=0;j<std::min(count+2,18u);++j)std::cerr<<j<<" initial="<<f.entries[j].first<<","<<f.entries[j].size<<" expected="<<expected.resourceManager.free.entries[j].first<<","<<expected.resourceManager.free.entries[j].size<<'\n';
            return 1;
        }++freeCases;
    }
    // The final do-once compaction read aliases live X53B03/04 at capacity.
    for(unsigned n=0;n<1024;++n) {
        auto s=base();auto& f=s.resourceManager.free;f.end=f.limit;
        for(unsigned i=0;i<192;++i)f.entries[i]={0x80000+i*16,r::Word(1+rng()%7)};
        const unsigned first=f.entries[190].first+unsigned(f.entries[190].size);
        const unsigned size=f.entries[191].first-first;
        install(s);auto expected=s;
        if(r::freeInterval(expected.resourceManager,first,r::Word(size))!=r::Status::applied)return 2;
        wr(Reg_Y1,first);wr(Reg_Y0,size);
        if(!call(0x53b8c)||!compare(expected,"fullTable",n))return 1;++freeCases;
    }
    for(unsigned n=0;n<32768;++n) {
        auto s=base();
        for(unsigned i=0;i<4;++i) {
            auto& b=s.resources[i];b={0x76000+i*128,i==3?0u:0x76000+(i+1)*128,r::Word(1+rng()%64)};
            if(n%8==0)b.length=1+r::Word(i%2);
            payload[i*128]=b.length;payload[i*128+1]=r::pointer(b.next);
        }
        const unsigned mode=n%4;unsigned incoming=0x76000;
        if(mode==1){s.resources[0].next=0;payload[1]=0;s.resourceHead53B09=s.resourceTail53B0A=s.resourceBusy53B0B=0x76000;incoming=0x76080;}
        if(mode==2){s.resources[2].next=0;payload[257]=0;s.resourceHead53B09=0x76000;s.resourceTail53B0A=s.resourceBusy53B0B=0x76100;incoming=0x76180;}
        if(mode==3){s.resources[1].next=0;payload[129]=0;s.resourceHead53B09=0x76000;s.resourceTail53B0A=0x76080;incoming=0x76100;}
        install(s);put(MemArea_X,0x1f8a,r::pointer(incoming));wr(Reg_R6,0x1f8a);
        auto expected=s;r::Word chain=r::pointer(incoming);const auto status=r::defer(expected,chain,0x1f8a);
        if(status!=r::Status::applied){std::cerr<<"native defer "<<n<<'\n';return 2;}
        if(!call(0x53beb)||get(MemArea_X,0x1f8a)!=0||!compare(expected,"defer",n)||!compareCommand(expected.resourceManager.dma,"defer",n))return 1;
        ++deferCases;
        // A persistent real DMA-clear / interrupt-body / CPU-free sequence.
        if(n<4096&&mode==0) {
            for(unsigned step=0;step<5;++step) {
                const auto token=expected.resourceManager.dma.token();if(!token)break;
                dsp.fastForward(0x10000,0x10000);px.getDMA().exec();
                if(px.getDMA().getDCR(0)&0x800000){std::cerr<<"DMA did not complete\n";return 2;}
                expected.resourceManager.sourceY4D=word();put(MemArea_Y,0x4d,expected.resourceManager.sourceY4D);
                if(r::complete(expected,*token)!=r::Status::applied||!deliverDma()||!compare(expected,"IRQ",n)||!compareCommand(expected.resourceManager.dma,"IRQ",n))return 1;
                ++interruptCases;
                reset();wr(Reg_R3,expected.resourceManager.originalR3);
                if(r::service(expected)!=r::Status::applied||!call(0x53c24)||!compare(expected,"persistentCPU",n))return 1;
                ++persistentCases;
            }
        }
        // Independent CPU service, including head==busy and completed nodes.
        s=base();
        for(unsigned i=0;i<4;++i){auto& b=s.resources[i];b={0x76000+i*128,i==3?0u:0x76000+(i+1)*128,r::Word(1+rng()%64)};payload[i*128]=b.length;payload[i*128+1]=r::pointer(b.next);}
        s.resourceHead53B09=0x76000;s.resourceTail53B0A=0x76180;s.resourceBusy53B0B=n%5==4?0:0x76000+(n%4)*128;
        install(s);expected=s;
        if(r::service(expected)!=r::Status::applied||!call(0x53c24)||!compare(expected,"CPU",n))return 1;++serviceCases;
    }
    // The configured manager in the actual full P5457D retirement path.
    // Its native directory/list prefix is independently qualified by039.
    for(unsigned n=0;n<2048;++n) {
        auto input=retirement_test::fixture();auto component=base();
        for(unsigned i=0;i<4;++i){component.resources[i]={0x76000+128*i,i==3?0u:0x76000+128*(i+1),r::Word(1+rng()%48)};payload[128*i]=component.resources[i].length;payload[128*i+1]=r::pointer(component.resources[i].next);}
        const unsigned selected=n%4;
        if(n%3==1){component.resources[1].next=0;payload[129]=0;component.resourceHead53B09=0x76000;component.resourceBusy53B0B=component.resourceTail53B0A=0x76080;}
        if(n%3==2){component.resources[1].next=0;payload[129]=0;component.resourceHead53B09=0x76000;component.resourceTail53B0A=0x76080;}
        input.resourceManager=component.resourceManager;input.resources=component.resources;
        input.resourceHead53B09=component.resourceHead53B09;input.resourceTail53B0A=component.resourceTail53B0A;
        input.resourceBusy53B0B=component.resourceBusy53B0B;input.resourceCursor53B0C=component.resourceCursor53B0C;
        input.works[selected].saved.at(0x1f8a)=n%3?0x76100:0x76000;
        input.activeWork54135=input.works[selected].identity;input.loadedWork=input.works[selected].saved;
        input.programs[0].x[2]=n%2?0x100000:0;
        install(component);
        for(const auto& e:input.works)for(unsigned i=0;i<21;++i)put(MemArea_X,e.identity+i,e.saved.x[i]);
        for(const auto& p:input.programs)if(p.identity)for(unsigned i=0;i<63;++i){put(MemArea_X,p.identity+i,p.x[i]);if(p.identity==input.loaded54133)put(MemArea_X,0x1f38+i,p.x[i]);}
        for(const auto& p:input.parts){put(MemArea_X,p.identity+0x126,r::pointer(p.program126));put(MemArea_X,p.identity+0x118,p.active118);put(MemArea_X,p.identity+0xd,p.gateD);}
        for(unsigned i=0;i<55;++i){const auto a=virion::ti2::voice_work::PhysicalPool::address(i);const auto& v=input.physical.voices[i];put(MemArea_X,a+0x2c,v.part);put(MemArea_Y,a+0x2c,v.state);put(MemArea_X,a+0x30,v.pair);put(MemArea_Y,a+0x30,v.spread);}
        for(const auto& cell:std::array<std::pair<unsigned,r::Word>,13>{{{0x5412e,input.count5412E},{0x54141,input.pending54141},{0x54142,input.fading54142},{0x5413c,input.mode5413C},{0x54134,r::pointer(input.head54134)},{0x54135,r::pointer(input.activeWork54135)},{0x54132,r::pointer(input.selected54132)},{0x54133,r::pointer(input.loaded54133)},{0x54136,input.programWord54136},{0x548d9,input.reconstruct548D9},{0x548da,input.retired548DA},{0x49236,input.scan.count},{0x49237,input.scan.lastAddress}}})put(MemArea_X,cell.first,cell.second);
        put(MemArea_Y,0x16,input.y16);put(MemArea_Y,0x17,input.y17);
        for(unsigned i=0;i<21;++i)put(MemArea_X,0x1f77+i,input.loadedWork.x[i]);
        wr(Reg_R0,input.activeWork54135);wr(Reg_R1,0x1f38);
        if(!run(0x5457d,0x545ae)||!resourceR3)return 1;
        input.resourceManager.originalR3=*resourceR3;
        retirement_test::Owner expected(input);
        if(expected.retire(*expected.handle(input.activeWork54135)).status!=virion::ti2::work_retirement::Status::applied)return 1;
        for(unsigned event=0;event<interruptsInRun;++event){const auto token=expected.resourceDmaToken();if(!token||expected.completeResourceDma(*token)!=r::Status::applied)return 1;}
        const auto& actual=expected.state();Snapshot result;
        result.resources=actual.resources;result.resourceManager=actual.resourceManager;
        result.resourceHead53B09=actual.resourceHead53B09;result.resourceTail53B0A=actual.resourceTail53B0A;result.resourceBusy53B0B=actual.resourceBusy53B0B;result.resourceCursor53B0C=actual.resourceCursor53B0C;
        if(!compare(result,"fullRetire",n)||!compareCommand(result.resourceManager.dma,"fullRetire",n)){std::cerr<<"context selected="<<selected<<" IRQ="<<interruptsInRun<<" R3="<<std::hex<<*resourceR3<<" oldbusy="<<input.resourceBusy53B0B<<" cmd="<<command.issued<<" len="<<input.resources[1].length<<" cursor="<<get(MemArea_X,0x53b0c)<<" native="<<result.resourceCursor53B0C<<"\n";return 1;}
        for(const auto& e:actual.works)for(unsigned i=0;i<21;++i){++compared;if(get(MemArea_X,e.identity+i)!=e.saved.x[i]){std::cerr<<"retired work "<<n<<'\n';return 1;}}
        for(unsigned i=0;i<63;++i){++compared;if(get(MemArea_X,0x1f38+i)!=actual.programs[0].x[i]){std::cerr<<"retired program "<<n<<' '<<i<<'\n';return 1;}}
        for(unsigned i=0;i<21;++i){++compared;if(get(MemArea_X,0x1f77+i)!=actual.loadedWork.x[i])return 1;}
        if(get(MemArea_X,0x5412e)!=actual.count5412E||get(MemArea_X,0x5413c)!=actual.mode5413C||get(MemArea_X,0x54141)!=actual.pending54141)return 1;
        ++retirementCases;
    }
    std::cout<<"PASS original resource free="<<freeCases<<" defer="<<deferCases<<" service="<<serviceCases<<" IRQ="<<interruptCases<<" persistent="<<persistentCases<<" allocate="<<allocationCases<<" headers="<<headerCases<<" fullRetire="<<retirementCases<<" boot="<<bootCases<<" words="<<compared<<" maxerror=0\n";
}
