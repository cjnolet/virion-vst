#include "virion/ti2_voice_admission.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace a=virion::ti2::voice_admission;
int main(int argc,char** argv) {
    if(argc!=3)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    unsigned value,at=0x4f000;
    std::ifstream program(argv[1]);while(program>>std::hex>>value)memory.set(MemArea_P,at++,value);
    at=0;std::ifstream internal(argv[2]);while(internal>>std::hex>>value)memory.set(MemArea_P,at++,value);
    if(!program.eof()||!internal.eof())return 2;
    auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    auto put=[&](EMemArea area,unsigned address,a::Word v){memory.set(area,address,unsigned(v)&0xffffffu);};
    auto get=[&](EMemArea area,unsigned address){return a::word24(memory.get(area,address));};
    auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    auto run=[&](unsigned pc,const auto& stops,unsigned limit=10000){
        dsp.setPC(pc);for(unsigned n=0;n<limit;++n){const unsigned here=dsp.getPC().var;for(auto stop:stops)if(here==stop)return here;dsp.execInterpreter();}std::cerr<<"timeout pc "<<std::hex<<dsp.getPC().var<<" start "<<pc<<"\n";return 0u;
    };
    std::mt19937 random(330033);unsigned immediate=0,delayed=0,pending=0;
    for(unsigned n=0;n<65536;++n) {
        a::Budget b;
        b.programState=(n%12)*0x10000;b.load=(random()%128)*0x10000;
        b.timestamp=a::word24(random());b.epoch=a::word24(std::int64_t(b.timestamp)+int(random()%0x100001)-0x80000);
        b.span=64<<(n%4);b.pending=n%5==0?1:0;b.busy=(random()%9)*0x10000;
        b.cost=random()%0x300001;b.governor=(random()%65)*0x10000;
        b.rebuilding=n%3==0?1:0;b.retired=random()%9;b.background=(random()%17)*0x10000;
        b.target=(random()%97)*0x10000;b.extra=(random()%4)*0x10000;b.baseRing=random()%1536;
        const auto result=a::decide(b);if(!result)return 2;
        reset();put(MemArea_X,0x1f3b,b.programState);put(MemArea_X,0x55248,b.load);
        put(MemArea_X,0x54145,b.timestamp);put(MemArea_X,0x55865,b.epoch);put(MemArea_Y,0x2a,b.span);
        put(MemArea_X,0x54141,b.pending);put(MemArea_X,0x548d8,b.busy);put(MemArea_X,0x1f5b,b.cost);
        put(MemArea_X,0x548d4,b.governor);put(MemArea_X,0x54144,b.rebuilding);put(MemArea_X,0x54142,b.retired);
        put(MemArea_X,0x545fc,b.background);put(MemArea_X,0x548cf,b.target);put(MemArea_X,0x548db,b.extra);
        put(MemArea_X,0x1f52,b.baseRing);put(MemArea_Y,0x34,-1234);
        const auto pc=run(0x546a7,std::array<unsigned,3>{0x546f5,0x54770,0x5479d});
        const auto expected=result->placement==a::Placement::immediate?0x546f5u:result->placement==a::Placement::delayed?0x54770u:0x5479du;
        if(pc!=expected){std::cerr<<"admission "<<n<<" pc "<<std::hex<<pc<<" expected "<<expected<<" cost "<<b.cost<<" retired "<<b.retired<<'\n';return 1;}
        if(result->writesElapsed && get(MemArea_Y,0x34)!=result->elapsed)return 1;
        if(result->placement!=a::Placement::delayed && get(MemArea_X,0x1f89)!=result->ring){std::cerr<<"ring "<<n<<'\n';return 1;}
        if(result->placement==a::Placement::immediate)++immediate;else if(result->placement==a::Placement::delayed)++delayed;else ++pending;
        // Original activity word before save, independent of graph callback.
        reset();const auto fade=a::Word(random()&0x7fffff),peak=a::Word(random()&0x7fffff),old=a::word24(random());
        put(MemArea_X,0x1f86,fade);put(MemArea_X,0x5413a,peak);put(MemArea_X,0x1f87,old);
        if(run(0x54464,std::array<unsigned,1>{0x5446f})!=0x5446f)return 2;
        if(get(MemArea_X,0x1f87)!=a::nextActivity(fade,peak,old)){std::cerr<<"activity "<<n<<'\n';return 1;}
        // The actual Q16 epoch increment and event-group readiness slices.
        reset();put(MemArea_X,0x55865,b.epoch);put(MemArea_Y,0x16,1);
        auto epoch=b.epoch;a::advanceEpoch(epoch);
        if(run(0x5588b,std::array<unsigned,1>{0x55894})!=0x55894 || get(MemArea_X,0x55865)!=epoch){std::cerr<<"epoch "<<n<<"\n";return 1;}
        const auto lookahead=a::Word(random()%1024),blocked=a::Word(n%3)-1,busy=a::Word(n%5==0);
        reset();put(MemArea_X,0x55865,b.epoch);put(MemArea_X,0x55869,b.timestamp);
        put(MemArea_X,0x5586c,lookahead);put(MemArea_X,0x482be,blocked);put(MemArea_X,0x482bf,busy);
        const auto eventPC=run(0x55895,std::array<unsigned,3>{0x558af,0x558cf,0x558de});
        if((eventPC==0x558af)!=a::eventGroupReady(b.timestamp,b.epoch,lookahead,blocked,busy)){std::cerr<<"event "<<n<<" pc "<<std::hex<<eventPC<<" ts "<<b.timestamp<<" epoch "<<b.epoch<<" lookahead "<<lookahead<<" blocked "<<blocked<<" busy "<<busy<<" expected "<<a::eventGroupReady(b.timestamp,b.epoch,lookahead,blocked,busy)<<"\n";return 1;}
        reset();put(MemArea_X,0x55868,b.timestamp);put(MemArea_X,0x55865,b.epoch);
        if(run(0x558cf,std::array<unsigned,1>{0x558dc})!=0x558dc ||
           get(MemArea_X,0x55868)!=a::finishRequestTime(b.timestamp,b.epoch)){std::cerr<<"request "<<n<<" ts "<<b.timestamp<<" epoch "<<b.epoch<<" got "<<get(MemArea_X,0x55868)<<" expected "<<a::finishRequestTime(b.timestamp,b.epoch)<<"\n";return 1;}
        const auto coefficient=a::word24(random()),accumulator=a::Word(random()%0x200001);
        reset();put(MemArea_X,0x1f5b,b.cost);put(MemArea_X,0x548d8,accumulator);put(MemArea_X,0x548d5,coefficient);
        if(run(0x546f5,std::array<unsigned,1>{0x54700})!=0x54700 ||
           get(MemArea_X,0x548d8)!=a::addGraphCost(accumulator,b.cost,coefficient)){std::cerr<<"cost "<<n<<"\n";return 1;}
    }
    for(unsigned n=0;n<8192;++n) {
        constexpr unsigned base=0x70000,part=0x73000;
        std::array<a::Candidate,55> chain{};const auto count=n%56;
        reset();put(MemArea_X,0x54134,count?base:0);put(MemArea_Y,0x17,0x7fffff);put(MemArea_X,0x54133,0);
        for(unsigned i=0;i<count;++i) {
            auto& c=chain[i];c.identity=base+i*0x20;c.state=(random()%8)*0x10000;
            c.activity=a::word24(random());if(n%5==0)c.activity=-1;
            c.partPriority=(random()%9)*0x10000;
            put(MemArea_X,c.identity+6,i+1<count?c.identity+0x20:0);
            put(MemArea_X,c.identity,part+i*0x40);put(MemArea_X,c.identity+7,c.state);
            put(MemArea_X,c.identity+0x10,c.activity);put(MemArea_X,part+i*0x40+0xa,c.partPriority);
        }
        const auto selected=a::selectSteal(chain.data(),count,0x7fffff);
        if(run(0x544ee,std::array<unsigned,1>{0x5451c})!=0x5451c)return 2;
        if(get(MemArea_X,0x34)!=selected.value_or(0)){std::cerr<<"steal "<<n<<" got "<<get(MemArea_X,0x34)<<" expected "<<selected.value_or(0)<<'\n';return 1;}
    }
    for(unsigned n=0;n<1024;++n) {
        reset();put(MemArea_X,0x1f44,0);
        constexpr unsigned base=0x75000;
        std::array<unsigned,55> previous{},next{};unsigned anchor=0;
        for(unsigned i=0;i<55;++i) {
            const auto identity=base+i*0x20,oldAnchor=anchor;
            const bool delayed=(random()&1)!=0;
            if(i) {
                const auto previousIndex=(previous[(oldAnchor-base)/0x20]-base)/0x20;
                previous[i]=previous[(oldAnchor-base)/0x20];next[i]=oldAnchor;
                next[previousIndex]=identity;previous[(oldAnchor-base)/0x20]=identity;
            } else previous[i]=next[i]=identity;
            anchor=!i||!delayed?identity:oldAnchor;
            put(MemArea_X,0x54135,identity);
            if(run(0x544bd,std::array<unsigned,1>{0x544d5})!=0x544d5)return 2;
            put(MemArea_X,identity+3,get(MemArea_X,0x1f7a));put(MemArea_X,identity+4,get(MemArea_X,0x1f7b));
            if(delayed&&i && run(0x54790,std::array<unsigned,1>{0x54794})!=0x54794)return 2;
            if(get(MemArea_X,0x1f44)!=int(anchor)){std::cerr<<"anchor "<<n<<' '<<i<<'\n';return 1;}
            for(unsigned j=0;j<=i;++j)if(get(MemArea_X,base+j*0x20+3)!=int(previous[j])||
                get(MemArea_X,base+j*0x20+4)!=int(next[j]))return 1;
        }
    }
    for(unsigned n=0;n<4096;++n) {
        std::array<a::Word,16> resource{};for(auto& v:resource)v=a::word24(random());
        const auto cursor=n%17;unsigned activationCursor=cursor,noteCursor=cursor;
        const auto activation=a::activationWord(resource,activationCursor);
        const auto overrideWord=n%2?a::word24(random()):0;
        const auto note=a::singletonNoteWord(overrideWord,resource,noteCursor);
        reset();put(MemArea_X,0x5ccea,0x5cceb+cursor);
        for(unsigned i=0;i<16;++i)put(MemArea_X,0x5cceb+i,resource[i]);
        if(run(0x5ccdb,std::array<unsigned,1>{0x5cce9})!=0x5cce9)return 2;
        std::int64_t result=0;dsp.readRegToInt(Reg_A,result);
        if(a::word24(result>>24)!=*activation||get(MemArea_X,0x5ccea)!=int(0x5cceb+activationCursor))return 1;
        reset();wr(Reg_R1,0x70000);put(MemArea_X,0x7000f,overrideWord);
        put(MemArea_Y,0x4848f,0x48490+cursor);
        for(unsigned i=0;i<16;++i)put(MemArea_X,0x48490+i,resource[i]);
        if(!run(0x52f8a,std::array<unsigned,2>{0x52f9c,0x101}))return 2;
        dsp.readRegToInt(Reg_A,result);
        if(a::word24(result>>24)!=*note||get(MemArea_Y,0x4848f)!=int(0x48490+noteCursor))return 1;
        a::PhysicalScan scan{int(0x50+(n%55)*0x32),int(n%56)};
        const auto chosen=random()%55;auto expected=scan;expected.admitted(chosen);
        reset();wr(Reg_R0,virion::ti2::voice_work::PhysicalPool::address(chosen));
        put(MemArea_X,0x49237,scan.lastAddress);put(MemArea_X,0x49236,scan.count);
        if(run(0x53419,std::array<unsigned,1>{0x5342b})!=0x5342b)return 2;
        if(get(MemArea_X,0x49237)!=expected.lastAddress||get(MemArea_X,0x49236)!=expected.count)return 1;
    }
    std::cout<<"PASS admission65536 immediate="<<immediate<<" delayed="<<delayed<<" pending="<<pending
        <<" activity65536 eventClock65536 graphCost65536 steal8192 circularInsert56320 resourceCycles4096 physicalHighwater4096\n";
}
