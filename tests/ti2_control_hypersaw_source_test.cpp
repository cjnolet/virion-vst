#include "virion/ti2_hypersaw_word_source.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace h=virion::ti2::hypersaw_word;namespace fx=virion::ti2::fx_global;
int main(int argc,char**argv){
 h::Resources resources;resources.exponential.fill(0x400000);resources.distribution.fill(0x100000);resources.density={4,0,0x200000,0x400000,0x600000,0x7fffff};resources.spread[0]=resources.subMix[0]=32;resources.spreadScaleX5CCAA=32768;
 for(unsigned i=1;i<34;++i){resources.spread[i]=resources.subMix[i]=int((i-1)*0x3ffffu);resources.pairedGain[i-1]=int((i-1)*0x3ffffu);}resources.pairedGain[33]=0;
 for(unsigned i=0;i<13;++i)resources.pitchWarp[i]=int(i*65536);
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(f),{}};const auto r=h::Resources::parse(bytes.data(),bytes.size());assert(r);resources=*r;assert(!h::Resources::parse(bytes.data(),bytes.size()-1));bytes[0]^=1;assert(!h::Resources::parse(bytes.data(),bytes.size()));}
 assert(resources.valid());
 virion::ti2::part_control::PartSnapshot part;part.originalR1=0x70040;part.x[0x40+0x127]=0x10000;virion::ti2::primary_control::Scratch scratch;scratch.x566B2[0]=0x250000;scratch.x566B2[1]=0x400000;scratch.x566B2[2]=0x100000;scratch.x566B2[4]=0;scratch.y34=3;
 h::Source source;h::Ports ports{0x72000,0x73000,0x71003};assert(source.constructActual(ports));h::Context context;context.unityX1F04=0x7fffff;h::Buffer temporary{},output{};output.fill(123);h::Result result;
 fx::Owner owner;fx::Resources globals{{65536,12345,-23456},512};assert(owner.initialize(globals));int y35=17,y57f0f=0,x1f16=0;
 assert(source.service(resources,part,0,scratch,y35,y57f0f,x1f16,owner,temporary,output,context,result));assert(y57f0f==0x71003&&x1f16==result.x1F16);
 const auto oldState=source.state();const auto oldFx=*owner.snapshot();const auto oldInput=temporary,oldOutput=output;const auto oldScratch=scratch;const auto oldY35=y35,oldX1F16=x1f16;const auto oldResult=result;
 auto invalid=context;invalid.geometry.frames=63;assert(!source.service(resources,part,0,scratch,y35,y57f0f,x1f16,owner,temporary,output,invalid,result));assert(source.state().density==oldState.density&&temporary==oldInput&&output==oldOutput&&scratch.y34==oldScratch.y34&&y35==oldY35&&x1f16==oldX1F16&&result.increment==oldResult.increment&&owner.snapshot()->randomY4A==oldFx.randomY4A);
 assert(!source.service(resources,part,0,scratch,y35,y57f0f,x1f16,owner,temporary,temporary,context,result));
 auto wrong=part;wrong.x[0x40+0x127]=0x20000;assert(!source.service(resources,wrong,0,scratch,y35,y57f0f,x1f16,owner,temporary,output,context,result));
 part.y[0x40+0x127]=0x10000;scratch.x566B2[7]=0x260000;scratch.x566B2[8]=0x200000;scratch.x566B2[9]=0x300000;scratch.x566B2[11]=0x400000;const auto second=h::bindControls(part,scratch,1);assert(second&&second->pitch==0x260000&&second->crossSync==0x400000);
 auto copied=source;assert(copied.service(resources,part,0,scratch,y35,y57f0f,x1f16,owner,temporary,output,context,result));assert(source.state().prepare.history==oldState.prepare.history);
 auto badPorts=ports;badPorts.outputBase=badPorts.temporaryBase+1;assert(!source.constructActual(badPorts));assert(!source.constructActual({}));
 std::array<unsigned,23> distribution{};std::array<std::array<unsigned,5>,9> events{};for(unsigned i=0;i<9;++i)events[i]={1,2,3,4,5};
 auto constructor=h::constructPorts(distribution,{17,18},{19,20},events,{21,22,23,24});assert(constructor&&constructor->density[2]==-8388608&&constructor->prepare[1]==19&&constructor->events[3][1]==5&&constructor->events[3][2]==2&&constructor->events[3][3]==1&&constructor->integrate[4]==0);

 h::Source cold;assert(cold.constructActual(ports));scratch.x566B2[1]=0;scratch.x566B2[4]=0;context.subMixX566C0=0;auto expectedOwner=owner;assert(expectedOwner.serviceGlobal());
 assert(cold.service(resources,part,0,scratch,y35,y57f0f,x1f16,owner,temporary,output,context,result));
 assert(cold.state().events[0].stamp==65536&&cold.state().events[1].stamp==0&&owner.snapshot()->randomY4A==expectedOwner.snapshot()->randomY4A&&owner.snapshot()->randomY4B==expectedOwner.snapshot()->randomY4B);
 auto retained=cold.state();retained.previousGains[0]=1;assert(cold.restoreActual(retained,ports));expectedOwner=owner;assert(expectedOwner.serviceGlobal());
 assert(cold.service(resources,part,0,scratch,y35,y57f0f,x1f16,owner,temporary,output,context,result));
 assert(cold.state().events[1].stamp==65536&&cold.state().previousGains[0]==0&&cold.state().events[2].stamp==0&&owner.snapshot()->randomY4A==expectedOwner.snapshot()->randomY4A);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<512;++i){scratch.x566B2[1]=int((i*0x201u)&0x7fffffu);scratch.x566B2[4]=i%2?0x200000:0;assert(source.service(resources,part,0,scratch,y35,y57f0f,x1f16,owner,temporary,output,context,result));}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS HyperSaw source admission, canonical FX/Y34/Y35/history pointer, copies, rollback, ports, resources and zero allocations\n";
}
