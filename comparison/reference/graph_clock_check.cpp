// Component oracle: actual OsTIrus interpreter, no native audio claim.
#include "virion/ti2_graph_clock.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace s=virion::ti2_control_smooth;
int main(int argc,char** argv){
 if(argc!=3)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 const auto load=[&](const char* path,unsigned address){std::ifstream f(path);unsigned w;while(f>>std::hex>>w)memory.set(MemArea_P,address++,w);return f.eof();};
 if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0x5319c)!=0x5ef000)return 2;
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto prepare=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
 const auto run=[&](unsigned start,unsigned stop=0u){prepare();dsp.setPC(start);for(unsigned n=0;n<1000;++n){const auto pc=unsigned(dsp.getPC().var);TReg24 sp;dsp.readReg(Reg_SP,sp);if(pc==stop||(memory.get(MemArea_P,pc)==0xc&&sp.var==0))return true;dsp.execInterpreter();}return false;};
 const auto set=[&](EMemArea area,unsigned address,std::int32_t v){memory.set(area,address,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea area,unsigned address){return std::int32_t(dsp_lab::sign_extend(memory.get(area,address),24));};
 std::mt19937 rng(0x54ab6);unsigned checks=0;
 const auto put=[&](const s::GraphClockState& g){
 set(MemArea_X,0x54ab3,g.achieved);set(MemArea_X,0x54ab4,g.requested);set(MemArea_X,0x54ab5,g.previousOwners);
 set(MemArea_X,0x54143,g.changed);set(MemArea_X,0x54144,g.cooldown);set(MemArea_Y,0x2a,g.span);set(MemArea_Y,0x2b,g.exponent);set(MemArea_X,0x5413b,g.target);};
 const auto compare=[&](const s::GraphClockState& g,unsigned row){
 const int actual[]{get(MemArea_X,0x54ab3),get(MemArea_X,0x54ab4),get(MemArea_X,0x54ab5),get(MemArea_X,0x54143),get(MemArea_X,0x54144),get(MemArea_Y,0x2a),get(MemArea_Y,0x2b),get(MemArea_X,0x5413b)};
 const int expected[]{g.achieved,g.requested,g.previousOwners,g.changed,g.cooldown,g.span,g.exponent,g.target};
 for(unsigned j=0;j<8;++j){if(actual[j]!=expected[j]){std::cerr<<"row "<<row<<" field "<<j<<" actual "<<actual[j]<<" expected "<<expected[j]<<'\n';return false;}++checks;}return true;};
 set(MemArea_Y,0x16,1);
 // Explicit Q16 half-way ordinates. The frozen random cohort could miss
 // these ties when cooldown/span clamps mask the target difference.
 for(int coordinate=0x104000;coordinate<=0x400000;coordinate+=0x8000){
 s::GraphClockState g;put(g);set(MemArea_X,0x5412e,1);set(MemArea_X,0x545fd,0);
 const int ordinate=coordinate<=0x120000?0x600000:coordinate<=0x1d0000?0x400000:coordinate<=0x280000?0x200000:0;
 wr(Reg_A0,0);wr(Reg_A1,unsigned(ordinate));wr(Reg_A2,0);
 if(!run(0x54ab6))return 2;
 set(MemArea_X,0x54a2c,coordinate);
 if(!run(0x54b1e)||!s::graphClockLoad(g,coordinate,1,0)||!compare(g,200000+unsigned(coordinate)))return 1;
 }
 for(unsigned i=0;i<50000;++i){
 s::GraphClockState g;g.exponent=6+int(rng()%4);g.span=1<<g.exponent;g.achieved=g.exponent-6;g.requested=int(rng()%4);g.previousOwners=int(rng()%3);g.cooldown=i%3==0?-65536:int(rng()%10);g.changed=int(rng()%2);
 put(g);const auto busy=int(rng()%2);set(MemArea_X,0x548d8,busy);
 // Valid scheduler snapshots cannot request growth beyond maximum exponent.
 if(g.exponent==9 && g.cooldown<0)continue;
 if(!run(0x54ae2)||!s::finishGraphClockService(g,busy)||!compare(g,i))return 1;
 }
 for(unsigned i=0;i<50000;++i){
 s::GraphClockState g;g.exponent=6+int(rng()%4);g.span=1<<g.exponent;g.achieved=g.exponent-6;g.requested=int(rng()%4);g.previousOwners=int(rng()%3);g.cooldown=i%3==0?-65536:int(rng()%10);g.changed=int(rng()%2);
 const int load=1+int(rng()%0x400000),owners=int(rng()%3),rebuild=int(rng()%2);
 put(g);set(MemArea_X,0x5412e,owners);set(MemArea_X,0x545fd,rebuild);
 const int ordinate=load<=0xb0000?0x7fffff:load<=0x120000?0x600000:load<=0x1d0000?0x400000:load<=0x280000?0x200000:0;
 wr(Reg_A0,0);wr(Reg_A1,unsigned(ordinate));wr(Reg_A2,0);
 if(!run(0x54ab6))return 2;
 set(MemArea_X,0x54a2c,load);if(!run(0x54b1e)||!s::graphClockLoad(g,load,owners,rebuild)||!compare(g,50000+i))return 1;
 }
 // Ordered ownership cohort: actual original component instructions at each
 // site, with distinct load events between scale update and end-of-service.
 s::GraphMusicalClock c;c.graph.previousOwners=1;c.scale=1023;
 c.phase.nominalRate=0x30000;
 put(c.graph);
 for(unsigned a:{0x53eb7u,0x53eb8u,0x53eb5u,0x53eb6u,0x48574u,0x48573u})set(MemArea_Y,a,0);
 set(MemArea_X,0xb57,0);set(MemArea_Y,0xb57,0);set(MemArea_X,0x46eaf,0);set(MemArea_X,0x53eba,0);
 set(MemArea_Y,0x53ebf,c.phase.nominalRate);set(MemArea_X,0x5586b,c.scale);
 for(unsigned tick=0;tick<8192;++tick){
 const auto busy=int(tick%5==0);const int load=0x10000+int((tick/17)%64)*65536;
 const bool event=tick%17==0 && load!=c.graph.previousLoad;
 if(!run(0x53ed0,0x53ef6)||!run(0x5319c)||!run(0x53141)||!run(0x5586e,0x55886))return 2;
 if(event){
 set(MemArea_X,0x5412e,1);set(MemArea_X,0x545fd,0);
 const int ordinate=load<=0xb0000?0x7fffff:load<=0x120000?0x600000:load<=0x1d0000?0x400000:load<=0x280000?0x200000:0;
 wr(Reg_A0,0);wr(Reg_A1,unsigned(ordinate));wr(Reg_A2,0);
 if(!run(0x54ab6))return 2;
 set(MemArea_X,0x54a2c,load);if(!run(0x54b1e))return 2;
 }
 set(MemArea_X,0x548d8,busy);if(!run(0x54ae2))return 2;
 const auto words=s::serviceGraphMusicalClock(c,1,0,busy,[&](auto& next,auto){return !event||s::graphClockLoad(next.graph,load,1,0);});
 if(!words || !compare(c.graph,100000+tick))return 1;
 const int actual[]{get(MemArea_X,0xb54),get(MemArea_Y,0x48574),get(MemArea_Y,0x53ec0),get(MemArea_X,0x5586b)};
 const int expected[]{words->pulse,c.producer.pulseHistory,c.phase.rateWord,c.scale};
 for(unsigned j=0;j<4;++j){if(actual[j]!=expected[j]){std::cerr<<"ordered clock row "<<tick<<" field "<<j<<" actual "<<actual[j]<<" expected "<<expected[j]<<'\n';return 1;}++checks;}
 }
 std::cout<<"original scheduler words "<<checks<<" exact\n";
}
