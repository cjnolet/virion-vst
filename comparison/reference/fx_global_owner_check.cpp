#include "virion/ti2_fx_global_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace g=virion::ti2::fx_global;
int main(int argc,char** argv) {try {
    if(argc!=3&&argc!=4)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    {std::ifstream f(argv[1]);unsigned area,address,value;while(f>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!f.eof())return 2;}
    std::ifstream f(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});
    const auto resources=g::Resources::parse(bytes.data(),bytes.size());if(!resources)return 2;
    std::vector<g::Context> live;if(argc==4){std::ifstream input(argv[3]);g::Context c;while(input>>c.stamp54146>>c.randomY4A>>c.randomY4B)live.push_back(c);if(!input.eof()||live.empty())return 2;}
    const auto put=[&](EMemArea area,unsigned at,g::Word v){memory.set(area,at,unsigned(v)&0xffffffu);};
    const auto get=[&](EMemArea area,unsigned at){return virion::ti2::fx_oscillator::raw(memory.get(area,at));};
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
    const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    const auto run=[&](unsigned entry,unsigned stop){dsp.setPC(entry);unsigned steps=0;while(unsigned(dsp.getPC().var)!=stop&&steps++<100000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("interpreter timeout");};
    const auto call=[&](unsigned entry){reset();put(MemArea_P,0x1ef0,0x0bf080);put(MemArea_P,0x1ef1,int(entry));run(0x1ef0,0x1ef2);};
    std::uint64_t checked=0,accumulators=0,phaseVisits=0;
    const auto check=[&](const char* field,g::I actual,g::I expected,unsigned test,unsigned index){++checked;if(actual==expected)return;std::cerr<<"FAIL "<<field<<" test="<<test<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';throw std::runtime_error(field);};
    const auto reg=[&](EReg r){TReg56 value;dsp.readReg(r,value);return std::uint64_t(value.var)&0xffffffffffffffULL;};
    const auto registers=[&](const g::Draw& d,unsigned test){if(reg(Reg_A)!=(std::uint64_t(d.accumulatorA)&0xffffffffffffffULL)||reg(Reg_B)!=(std::uint64_t(d.accumulatorB)&0xffffffffffffffULL)){std::cerr<<"accumulator mismatch test="<<test<<'\n';throw std::runtime_error("accumulator");}accumulators+=2;};
    const auto write=[&](g::Context c){put(MemArea_X,0x54146,c.stamp54146);put(MemArea_Y,0x4a,c.randomY4A);put(MemArea_Y,0x4b,c.randomY4B);};
    const auto verify=[&](const g::Owner& owner,unsigned test){const auto c=*owner.snapshot();check("marker",get(MemArea_X,0x54146),c.stamp54146,test,0);check("randomA",get(MemArea_Y,0x4a),c.randomY4A,test,0);check("randomB",get(MemArea_Y,0x4b),c.randomY4B,test,0);};
    std::mt19937 rng(620062);const auto word=[&](){return g::Word(rng()&0xffffffu)-8388608;};
    g::Owner owner;if(!owner.initialize(*resources))return 2;
    constexpr std::array<g::Word,8> edges{{-8388608,-8388607,-3,-1,0,1,8388606,8388607}};
    for(unsigned test=0;test<65536;++test) {
        g::Context c{resources->boot.stamp54146,word(),word()};if(test<64){c.randomY4A=edges[test%8];c.randomY4B=edges[test/8];}
        if(!owner.restoreActual(c))return 2;write(c);const auto d=owner.serviceGlobal();if(!d)return 2;
        call(0x53111);verify(owner,test);registers(*d,test);
    }
    for(unsigned test=0;test<32768;++test) {
        const unsigned frames=2u<<(test%9),offset=test%3?(512-frames)/2:0;
        g::Context c{resources->boot.stamp54146,word(),word()};if(test<64){c.randomY4A=edges[test%8];c.randomY4B=edges[test/8];}
        if(!owner.restoreActual(c))return 2;write(c);g::Vector output;output.fill(1234567);
        for(unsigned i=0;i<512;++i)put(MemArea_X,0x72400+i,output[i]);
        put(MemArea_Y,0x25,int(frames/2));put(MemArea_Y,0x27,int(offset));
        const auto d=owner.randomVector(frames,offset,output);if(!d)return 2;
        reset();put(MemArea_X,0x70000,0x72400);put(MemArea_X,0x70001,0x71000);wr(Reg_R3,0x70000);run(0x59360,0x71000);
        verify(owner,test);registers(*d,test);
        for(unsigned i=0;i<512;++i)check("vector",get(MemArea_X,0x72400+i),output[i],test,i);
    }
    for(unsigned scenario=0;scenario<256;++scenario) {
        if(!owner.initialize(*resources))return 2;if(!live.empty()&&!owner.restoreActual(live[scenario%live.size()]))return 2;
        std::array<virion::ti2::fx_oscillator::Phase,3> instances{};write(*owner.snapshot());
        for(unsigned visit=0;visit<128;++visit) {
            const unsigned test=scenario*128+visit;
            const auto d=owner.serviceGlobal();if(!d)return 2;call(0x53111);verify(owner,test);registers(*d,test);
            for(unsigned lane=0;lane<3;++lane) {
                if(visit%17==lane)instances[lane]={};
                const auto old=instances[lane];const auto rate=(test+lane)%5?word():0;const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[(test+lane)%5];
                virion::ti2::fx_oscillator::Vector output{};
                if(!owner.phase(instances[lane],rate,frames,output))return 2;
                put(MemArea_X,0x74000,rate);put(MemArea_Y,0x22,int(frames));put(MemArea_Y,0x24,int(frames-1));put(MemArea_Y,0x26,int(frames/2-1));put(MemArea_Y,0x27,0);
                reset();put(MemArea_X,0x70000,old.stamp);put(MemArea_X,0x70001,0x74000);put(MemArea_X,0x70002,0x72400);put(MemArea_X,0x70003,old.phase);put(MemArea_X,0x70004,0x71000);wr(Reg_R3,0x70000);
                run(0x58efc,0x71000);verify(owner,test);check("phase marker",get(MemArea_X,0x70000),instances[lane].stamp,test,lane);check("phase history",get(MemArea_X,0x70003),instances[lane].phase,test,lane);
                for(unsigned i=0;i<frames;++i)check("phase",get(MemArea_X,0x72400+i),output[i],test,i);++phaseVisits;
            }
        }
    }
    std::cout<<"PASS scalar_visits=65536 vector_visits=32768 global_continued_visits=32768 phase_visits="<<phaseVisits<<" checked_words="<<checked<<" checked_full56_accumulators="<<accumulators<<" live_contexts="<<live.size()<<" max_word_error=0 seed=620062\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
