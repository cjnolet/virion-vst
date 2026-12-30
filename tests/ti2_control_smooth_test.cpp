#include "virion/ti2_control_smooth.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <vector>
namespace s=virion::ti2_control_smooth;
void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
int main(){
    s::Controller c;
    for(unsigned mode=0;mode<=20;++mode){check(c.setMode(mode),"all21 modes accepted");check(c.modeWord()==(mode<4?int(mode<<16):int(0x40000+s::quantiseTicks(mode))),"mode words preserve fixed-mode and musical subdivisions");}
    check(!c.setMode(21),"undefined mode rejected");
    std::vector<int> values;values.reserve(1000);
    const auto apply=[&](unsigned,int word){values.push_back(word);};
    c.reset();c.setMode(1);
    check(c.receive(40,127<<16,true)->value==(127<<16),"first admitted edit is immediate");
    check(c.receive(40,32<<16,true)->value==(127<<16),"second On edit retains current until tick");
    check(c.records()[0].increment==-12160,"On ramp uses original signed floor transfer");
    c.ordinaryTick(4,apply);check(values.back()==(127<<16)-194560,"explicit ordinary tick applies the stored increment");
    for(unsigned i=0;i<100;++i)c.ordinaryTick(4,apply);
    check(values.back()==(32<<16)&&!c.records()[0].active,"ordinary ramp clamps exactly to target");
    check(c.receive(40,64<<16,true)->value==(32<<16),"retired receiver retains current history for its next edit");
    c.reset();c.setMode(2);c.receive(40,127<<16,true);
    check(c.receive(40,32<<16,true)->value==(127<<16),"active Auto receiver retargets through ordinary ramp");
    c.reset();c.setMode(2);c.receive(40,127<<16,true);c.ordinaryTick(4,apply);
    check(c.receive(40,32<<16,true)->value==(32<<16)+0x300,"Auto jumps leave the original tiny positive tail");
    check(c.records()[0].increment==-1,"Auto tail rounds toward minus infinity");
    for(unsigned i=0;i<48;++i)c.ordinaryTick(4,apply);
    check(values.back()==(32<<16)&&!c.records()[0].active,"Auto tail retires after the literal tick count");
    c.reset();c.setMode(3);c.receive(40,10<<16,true);c.receive(40,100<<16,true);
    c.noteOn(apply);check(values.back()==(100<<16)&&!c.records()[0].active,"Note mode flushes pending target on note");
    c.reset();c.setMode(4);c.receive(40,10<<16,true);c.receive(40,100<<16,true);
    const auto before=values.size();c.ordinaryTick(4,apply);check(values.size()==before,"musical modes defer ordinary consumer");
    c.musicalTick(false,false,false,apply);check(c.countdown()==3,"idle musical service primes countdown");
    c.musicalTick(true,false,false,apply);c.musicalTick(true,false,false,apply);check(values.size()==before,"quantized target waits for exact subdivision");
    c.musicalTick(true,false,false,apply);check(values.back()==(100<<16)&&!c.records()[0].active,"quantized boundary flushes target");
    c.reset();c.setMode(1);for(unsigned i=0;i<16;++i)check(c.receive(1+i,0,true)->queued,"all16 original slots admit receivers");
    check(!c.receive(90,127<<16,true)->queued,"full active queue preserves original direct-dispatch admission");
    check(!c.receive(1,-1,true)&&!c.receive(0,0,true),"invalid receiver inputs rejected");
    check(!c.ordinaryTick(24,apply),"invalid global shift rejected");
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<1000;++i){c.receive(1,int(i%128)<<16,true);c.ordinaryTick(4,[](unsigned,int){});c.noteOn([](unsigned,int){});}
    allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"scheduler allocates nothing");
    std::cout<<"PASS:21 modes, first/repeated edit, original On/Auto/Note policies, quantized queue, limits and zero allocations\n";
}
