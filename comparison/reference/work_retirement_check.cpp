#include "../../tests/ti2_work_retirement_fixture.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace r=virion::ti2::work_retirement;
using Owner=retirement_test::Owner;
int main(int argc,char** argv) {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream seed(argv[1]);unsigned area,at,value;
    while(seed>>std::hex>>area>>at>>value)memory.set(EMemArea(area),at,value);
    if(!seed.eof())return 2;
    auto put=[&](EMemArea a,unsigned address,r::Word w){memory.set(a,address,unsigned(w)&0xffffffu);};
    auto get=[&](EMemArea a,unsigned address){return virion::ti2::voice_work::word24(memory.get(a,address));};
    auto wr=[&](EReg reg,unsigned w){dsp.writeReg(reg,TReg24(w));};
    auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    auto run=[&](unsigned pc,const auto& stops){
        dsp.setPC(pc);
        for(unsigned n=0;n<10000;++n){const unsigned here=dsp.getPC().var;for(auto stop:stops)if(here==stop)return here;dsp.execInterpreter();}
        std::cerr<<"timeout pc="<<std::hex<<dsp.getPC().var<<" from="<<pc<<'\n';return 0u;
    };
    auto seedState=[&](const Owner::State& s) {
        reset();
        for(const auto& e:s.works)for(unsigned i=0;i<21;++i)put(MemArea_X,e.identity+i,e.saved.x[i]);
        for(const auto& p:s.programs)if(p.identity)for(unsigned i=0;i<63;++i){put(MemArea_X,p.identity+i,p.x[i]);if(p.identity==s.loaded54133)put(MemArea_X,0x1f38+i,p.x[i]);}
        for(const auto& p:s.parts){put(MemArea_X,p.identity+0x126,r::pointer(p.program126));put(MemArea_X,p.identity+0x118,p.active118);put(MemArea_X,p.identity+0xd,p.gateD);}
        for(unsigned i=0;i<55;++i){const auto a=virion::ti2::voice_work::PhysicalPool::address(i);const auto& v=s.physical.voices[i];
            put(MemArea_X,a+0x2c,v.part);put(MemArea_Y,a+0x2c,v.state);put(MemArea_X,a+0x30,v.pair);put(MemArea_Y,a+0x30,v.spread);}
        for(const auto& b:s.resources)if(b.identity){put(MemArea_X,b.identity,b.length);put(MemArea_X,b.identity+1,r::pointer(b.next));}
        put(MemArea_X,0x5412e,s.count5412E);put(MemArea_X,0x54141,s.pending54141);put(MemArea_X,0x54142,s.fading54142);put(MemArea_X,0x5413c,s.mode5413C);
        put(MemArea_X,0x54134,r::pointer(s.head54134));put(MemArea_X,0x54135,r::pointer(s.activeWork54135));put(MemArea_X,0x54132,r::pointer(s.selected54132));put(MemArea_X,0x54133,r::pointer(s.loaded54133));put(MemArea_X,0x54136,s.programWord54136);
        put(MemArea_X,0x548d9,s.reconstruct548D9);put(MemArea_X,0x548da,s.retired548DA);put(MemArea_X,0x548d8,s.busy548D8);put(MemArea_X,0x548db,s.extra548DB);
        put(MemArea_X,0x53b09,r::pointer(s.resourceHead53B09));put(MemArea_X,0x53b0a,r::pointer(s.resourceTail53B0A));put(MemArea_X,0x53b0b,r::pointer(s.resourceBusy53B0B));put(MemArea_X,0x53b0c,r::pointer(s.resourceCursor53B0C));
        put(MemArea_X,0x49236,s.scan.count);put(MemArea_X,0x49237,s.scan.lastAddress);
        put(MemArea_Y,0x16,s.y16);put(MemArea_Y,0x17,s.y17);put(MemArea_Y,0x4a,s.random4A);put(MemArea_Y,0x4b,s.random4B);
        for(unsigned i=0;i<21;++i)put(MemArea_X,0x1f77+i,s.loadedWork.x[i]);
    };
    auto compare=[&](const Owner::State& s,const char* context,unsigned n,bool loaded) {
        auto equal=[&](EMemArea a,unsigned address,r::Word expected){const auto actual=get(a,address);if(actual==expected)return true;
            std::cerr<<context<<' '<<n<<" cell="<<std::hex<<address<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
        for(const auto& e:s.works)for(unsigned i=0;i<21;++i)if(!equal(MemArea_X,e.identity+i,e.saved.x[i]))return false;
        for(const auto& p:s.programs)if(p.identity)for(unsigned i=0;i<63;++i)if(!equal(MemArea_X,p.identity==s.loaded54133?0x1f38+i:p.identity+i,p.x[i]))return false;
        for(const auto& p:s.parts)if(!equal(MemArea_X,p.identity+0x118,p.active118)||!equal(MemArea_X,p.identity+0xd,p.gateD))return false;
        for(unsigned i=0;i<55;++i){const auto a=virion::ti2::voice_work::PhysicalPool::address(i);const auto& v=s.physical.voices[i];
            if(!equal(MemArea_X,a+0x2c,v.part)||!equal(MemArea_Y,a+0x2c,v.state)||!equal(MemArea_X,a+0x30,v.pair)||!equal(MemArea_Y,a+0x30,v.spread))return false;}
        for(const auto& b:s.resources)if(b.identity&&(!equal(MemArea_X,b.identity,b.length)||!equal(MemArea_X,b.identity+1,r::pointer(b.next))))return false;
        for(const auto& cell:std::array<std::pair<unsigned,r::Word>,24>{{
            {0x5412e,s.count5412E},{0x54141,s.pending54141},{0x54142,s.fading54142},{0x5413c,s.mode5413C},
            {0x54134,r::pointer(s.head54134)},{0x54135,r::pointer(s.activeWork54135)},{0x54132,r::pointer(s.selected54132)},{0x54133,r::pointer(s.loaded54133)},{0x54136,s.programWord54136},
            {0x548d9,s.reconstruct548D9},{0x548da,s.retired548DA},{0x548d8,s.busy548D8},{0x548db,s.extra548DB},
            {0x53b09,r::pointer(s.resourceHead53B09)},{0x53b0a,r::pointer(s.resourceTail53B0A)},{0x53b0b,r::pointer(s.resourceBusy53B0B)},{0x53b0c,r::pointer(s.resourceCursor53B0C)},
            {0x49236,s.scan.count},{0x49237,s.scan.lastAddress},{0x1f3a,s.programs[0].x[2]},
            {0x1f3c,s.programs[0].x[4]},{0x1f3d,s.programs[0].x[5]},{0x1f3e,s.programs[0].x[6]},{0x1f40,s.programs[0].x[8]}}})if(!equal(MemArea_X,cell.first,cell.second))return false;
        if(!equal(MemArea_Y,0x4a,s.random4A)||!equal(MemArea_Y,0x4b,s.random4B))return false;
        if(loaded)for(unsigned i=0;i<21;++i)if(!equal(MemArea_X,0x1f77+i,s.loadedWork.x[i]))return false;
        return true;
    };
    std::mt19937 rng(390039);auto randomWord=[&](){return virion::ti2::voice_work::word24(rng());};
    unsigned steals=0,retirements=0,promotions=0,pressure=0,rings=0,cross=0;
    for(unsigned n=0;n<32768;++n) {
        auto s=retirement_test::fixture();const auto index=n%4;auto& selected=s.works[index];
        selected.saved.at(0x1f7e)=r::Word((rng()%7)*0x10000);
        if(index<3)selected.saved.at(0x1f7f)=r::Word((rng()%8)*0x10000);
        // A pending list and active circle are distinct actual cohorts.
        if(index<3&&selected.saved.at(0x1f7f)==0x70000)selected.saved.at(0x1f7f)=0x60000;
        s.programs[0].x[8]=r::Word((rng()%4)*0x10000);s.programs[0].x[0x23]=rng()%0x300001;
        s.reconstruct548D9=rng()%0x400001;s.retired548DA=rng()%0x400001;s.fading54142=rng()%32;
        s.programs[0].x[2]=n%3?0x100000:0;
        s.parts[0].active118=r::Word((1+rng()%55)*0x10000);s.parts[0].gateD=randomWord();if(n%13==0)s.parts[0].program126=0;
        const auto physical=n%55;selected.saved.at(0x1f8b)=virion::ti2::voice_work::PhysicalPool::address(physical);
        s.physical.voices[physical].part=0x30000;s.physical.voices[physical].state=n%2?0x40000:-0x30000;
        s.scan={virion::ti2::voice_work::PhysicalPool::address(std::max(3u,physical)),r::Word(std::max(4u,physical+1))};
        if(n%4==0){const auto peer=(physical+1)%55;s.physical.voices[physical].pair=virion::ti2::voice_work::PhysicalPool::address(peer);s.physical.voices[peer].pair=virion::ti2::voice_work::PhysicalPool::address(physical);s.physical.voices[peer].spread=randomWord();}
        if(n%5==0&&index==3)s.physical.voices[2].state=virion::ti2::voice_work::freeState;
        if(n%3==0){s.resources[0]={0x76000,0,20};s.resources[1]={0x76040,0x76080,17};s.resources[2]={0x76080,0,21};
            s.resourceHead53B09=s.resourceBusy53B0B=s.resourceTail53B0A=0x76000;s.resourceCursor53B0C=n%2?0x76000:0;selected.saved.at(0x1f8a)=0x76040;}
        else if(n%7==0){s.resources[0]={0x76000,0x76040,2};s.resources[1]={0x76040,0,1};selected.saved.at(0x1f8a)=0x76000;}
        const auto id=selected.identity;
        Owner expected(s);const auto result=expected.steal(*expected.handle(id));
        if(result.status!=r::Status::applied&&result.status!=r::Status::unchanged){std::cerr<<"native steal status "<<n<<'\n';return 1;}
        seedState(s);wr(Reg_R0,id);wr(Reg_R1,0x1f38);
        put(MemArea_P,0x1e00,0x0bf080);put(MemArea_P,0x1e01,0x54546);
        if(!run(0x1e00,std::array<unsigned,1>{0x1e02})||!compare(expected.state(),"steal",n,result.retired))return 1;
        ++steals;
        s=retirement_test::fixture();s.works[index].saved.at(0x1f7e)=r::Word((rng()%7)*0x10000);
        s.programs[0].x[2]=n%3?0x100000:0;s.retired548DA=rng()%0x400001;
        s.programs[0].x[0x23]=rng()%0x300001;
        s.parts[0].active118=r::Word((1+rng()%55)*0x10000);s.parts[0].gateD=randomWord();if(n%13==0)s.parts[0].program126=0;
        if(index==3&&n%5==0){s.physical.voices[2].state=virion::ti2::voice_work::freeState;s.physical.voices[1].state=virion::ti2::voice_work::freeState;}
        const auto retiredPhysical=(n/4)%55;
        s.works[index].saved.at(0x1f8b)=virion::ti2::voice_work::PhysicalPool::address(retiredPhysical);
        s.physical.voices[retiredPhysical].part=0x30000;s.physical.voices[retiredPhysical].state=0x40000;
        s.scan={virion::ti2::voice_work::PhysicalPool::address(std::max(3u,retiredPhysical)),r::Word(std::max(4u,retiredPhysical+1))};
        s.activeWork54135=id;s.loadedWork=s.works[index].saved;
        Owner retiring(s);const auto retired=retiring.retire(*retiring.handle(id));
        if(retired.status!=r::Status::applied){std::cerr<<"native retire status "<<n<<'\n';return 1;}
        seedState(s);wr(Reg_R0,id);wr(Reg_R1,0x1f38);
        if(!run(0x5457d,std::array<unsigned,1>{0x545ae})||!compare(retiring.state(),"retire",n,true))return 1;
        ++retirements;
        // Pressure admission retains fractions and lacks P546A7's early gates.
        virion::ti2::voice_admission::Budget b;b.load=rng()%0x800000;b.background=rng()%0x200000;b.target=rng()%0x600000;
        b.busy=rng()%0x100000;b.extra=rng()%0x100000;b.cost=rng()%0x300000;b.retired=rng()%16;b.governor=rng()%0x600000;b.rebuilding=n%3==0?1:0;
        seedState(s);put(MemArea_X,0x55248,b.load);put(MemArea_X,0x545fc,b.background);put(MemArea_X,0x548cf,b.target);
        put(MemArea_X,0x548d8,b.busy);put(MemArea_X,0x548db,b.extra);put(MemArea_X,0x1f5b,b.cost);put(MemArea_X,0x54142,b.retired);put(MemArea_X,0x548d4,b.governor);put(MemArea_X,0x54144,b.rebuilding);
        const auto allowed=r::promotionAllowed(b);if(!allowed)return 2;
        const auto gate=run(0x54714,std::array<unsigned,2>{0x5473e,0x101});
        if((gate==0x5473e)!=*allowed){std::cerr<<"promotion gate "<<n<<'\n';return 1;}++pressure;
        const auto timestamp=randomWord(),epoch=randomWord(),a=randomWord(),z=randomWord();const auto base=r::Word(rng()%1536);
        const auto ring=r::promotionRing(timestamp,epoch,base,a,z);if(!ring)return 2;
        reset();put(MemArea_X,0x1f89,timestamp);put(MemArea_X,0x55865,epoch);put(MemArea_X,0x1f52,base);put(MemArea_Y,0x4a,a);put(MemArea_Y,0x4b,z);
        if(!run(0x54744,std::array<unsigned,1>{0x54764})||get(MemArea_X,0x1f89)!=ring->ring||get(MemArea_Y,0x4a)!=ring->random4A||get(MemArea_Y,0x4b)!=ring->random4B){std::cerr<<"promotion ring "<<n<<" ts="<<timestamp<<" epoch="<<epoch<<" base="<<base<<" a="<<a<<" b="<<z<<" actual="<<get(MemArea_X,0x1f89)<<","<<get(MemArea_Y,0x4a)<<","<<get(MemArea_Y,0x4b)<<" expected="<<ring->ring<<","<<ring->random4A<<","<<ring->random4B<<'\n';return 1;}++rings;
        s=retirement_test::fixture();s.works[3].saved.at(0x1f89)=randomWord();s.random4A=randomWord();s.random4B=randomWord();
        r::PromotionInputs in;in.coefficient548D5=randomWord();in.epoch=randomWord();
        Owner promoting(s);const auto promoted=promoting.promoteHead(0x74000,in);if(promoted.status!=r::Status::applied)return 2;
        seedState(s);put(MemArea_X,0x55865,in.epoch);put(MemArea_X,0x548d5,in.coefficient548D5);
        put(MemArea_X,0x55248,in.load);put(MemArea_X,0x545fc,in.background);put(MemArea_X,0x548cf,in.target);put(MemArea_X,0x548d4,in.governor);put(MemArea_X,0x54144,in.rebuilding);
        if(!run(0x54714,std::array<unsigned,1>{0x54765})||!compare(promoting.state(),"promote",n,true))return 1;++promotions;
    }
    for(unsigned n=0;n<4096;++n) {
        auto s=retirement_test::fixture();s.programs[1]=s.programs[0];s.programs[1].identity=0x75000;
        s.programs[0].x[2]=n%2?0x100000:0;s.programs[1].x[2]=n%2?0:0x100000;
        s.works[0].saved.at(0x1f77)=0x75000;
        s.works[0].saved.at(0x1f7e)=n%5==0?0x10000:n%4?0x40000:0x20000;s.works[0].saved.at(0x1f7f)=0x40000;
        s.programs[1].x[0x23]=rng()%0x300001;s.programs[1].x[4]=rng()%16;s.programs[1].x[5]=rng()%16;
        Owner expected(s);const auto result=expected.steal(*expected.handle(0x70000));if((result.status!=r::Status::applied&&result.status!=r::Status::unchanged)||result.retired)return 1;
        seedState(s);wr(Reg_R0,0x70000);put(MemArea_P,0x1e00,0x0bf080);put(MemArea_P,0x1e01,0x54546);
        if(!run(0x1e00,std::array<unsigned,1>{0x1e02})||!compare(expected.state(),"cross-loaded",n,false))return 1;
        ++cross;
    }
    unsigned selectedScans=0;
    for(unsigned n=0;n<4096;++n) {
        auto s=retirement_test::fixture();s.programs[1]=s.programs[0];s.programs[1].identity=0x75000;
        s.programs[0].x[0xa]=n%4?0:0x7f0000;s.programs[1].x[0xa]=s.programs[0].x[0xa];
        s.programs[0].x[2]=n%2?0x100000:0;s.programs[1].x[2]=n%2?0:0x100000;
        for(unsigned i=0;i<4;++i) {
            auto& e=s.works[i];e.saved.at(0x1f77)=(i+n)%2?0x75000:0x74000;
            e.saved.at(0x1f7e)=r::Word((1+rng()%6)*0x10000);e.saved.at(0x1f7f)=0x40000;
            e.saved.at(0x1f87)=n%3? -1:r::Word(rng()%0x200001);
        }
        Owner expected(s);const auto changed=expected.stealOne();if(!changed)return 1;
        seedState(s);put(MemArea_P,0x1e00,0x0bf080);put(MemArea_P,0x1e01,0x544ee);
        if(!run(0x1e00,std::array<unsigned,1>{0x1e02})||!compare(expected.state(),"select-steal",n,true))return 1;
        if((get(MemArea_X,0x34)!=0)!=*changed)return 1;
        ++selectedScans;
    }
    unsigned chains=0;
    for(unsigned n=0;n<1024;++n) {
        auto s=retirement_test::fixture();const auto active=n%4;
        s.pending54141=4-active;s.programs[0].x[6]=active;s.programs[0].x[8]=0;
        s.programs[0].x[0xc]=active?r::pointer(s.works[active-1].identity):0;
        s.programs[0].x[0xf]=r::pointer(s.works[active].identity);s.programs[0].x[0xe]=r::pointer(s.works[3].identity);
        for(unsigned i=0;i<4;++i) {
            auto& saved=s.works[i].saved;
            if(i<active) {
                const unsigned before=active==1?0:i==0?1:(i==1&&active==3?2:0);
                const unsigned after=active==1?0:i==active-1?active==2?0:1:i==0?active-1:0;
                saved.at(0x1f7a)=r::pointer(s.works[before].identity);saved.at(0x1f7b)=r::pointer(s.works[after].identity);
                saved.at(0x1f7f)=0x40000;
            } else {
                saved.at(0x1f7a)=i>active?r::pointer(s.works[i-1].identity):0;
                saved.at(0x1f7b)=i<3?r::pointer(s.works[i+1].identity):0;
                saved.at(0x1f7f)=0x70000;saved.at(0x1f89)=randomWord();
            }
        }
        r::PromotionInputs in;in.epoch=randomWord();in.coefficient548D5=0x10000;
        s.random4A=randomWord();s.random4B=randomWord();s.programs[0].x[0x23]=0x10000;
        Owner expected(s);const auto count=expected.promoteReady(0x74000,in);if(!count||*count!=4-active)return 1;
        seedState(s);put(MemArea_X,0x55865,in.epoch);put(MemArea_X,0x548d5,in.coefficient548D5);
        put(MemArea_X,0x55248,in.load);put(MemArea_X,0x545fc,in.background);put(MemArea_X,0x548cf,in.target);put(MemArea_X,0x548d4,in.governor);put(MemArea_X,0x54144,in.rebuilding);
        put(MemArea_P,0x1e00,0x0bf080);put(MemArea_P,0x1e01,0x54714);
        if(!run(0x1e00,std::array<unsigned,1>{0x1e02})||!compare(expected.state(),"promotion-chain",n,true))return 1;
        ++chains;
    }
    std::cout<<"PASS original steals="<<steals<<" retirements="<<retirements<<" promotions="<<promotions<<" pressure="<<pressure<<" rings="<<rings<<" cross_loaded="<<cross<<" select_steal="<<selectedScans<<" promotion_chains="<<chains<<" max_error=0\n";
}
