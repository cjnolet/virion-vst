// Original DSP sequencer prefix oracle. Note/program consumers are observation
// boundaries, not a claim to execute their downstream voice graph in this test.
#include "virion/ti2_arpeggiator.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <vector>
namespace a=virion::ti2::arpeggiator;using namespace dsp56k;
int main(int argc,char** argv){
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream file(argv[1]);unsigned area,address,value;
 while(file>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 if(!file.eof()||memory.get(MemArea_P,0x5148c)!=0x5eb500)return 2;
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto set=[&](a::Space s,unsigned at,a::Word v){memory.set(s==a::Space::x?MemArea_X:MemArea_Y,at,a::bits(v));};
 const auto get=[&](a::Space s,unsigned at){return a::store(memory.get(s==a::Space::x?MemArea_X:MemArea_Y,at));};
 const auto read=[&](a::Space s,unsigned at)->std::optional<a::Word>{return get(s,at);};
 const std::array<unsigned,12> endpoints{{0x5419e,0x53379,0x5348d,0x53569,0x535af,0x535f1,0x535f5,0x53372,0x5355f,0x523eb,0x523ed,0}};
 std::mt19937 random(0x5148c);std::uint64_t checks=0,scenarios=0;
 const auto verify=[&](a::Operation op,unsigned start,a::Registers input,a::Word flags,unsigned test,unsigned iteration){
  const auto part=input.part,partY=input.partY;
  input.context={a::Word(0x169),a::Word(-1),a::Word(-1),a::Word(0x4abcd)};input.context.r3=0x45678;input.context.m5=-1;input.context.r6=0x34567;input.context.m1=-1;
  std::vector<a::Request> nativeEvents,originalEvents;
  const auto consume=[&](const a::Request& request,const auto&,auto&)noexcept{nativeEvents.push_back(request);return true;};
  std::map<unsigned,a::Word> expected;
  const auto remember=[&](a::Space s,unsigned at){expected[virion::ti2::wave_cache::key(s,at)]=get(s,at);};
  for(unsigned off=0x93;off<=0x130;++off){remember(a::Space::x,part+off);remember(a::Space::y,partY+off);}
  for(unsigned at=0x70000;at<0x70200;++at)remember(a::Space::x,at);
  for(unsigned at=0x46ead;at<=0x46eb2;++at)remember(a::Space::x,at);
  remember(a::Space::x,0x54132);remember(a::Space::x,0x54136);remember(a::Space::x,0x4c000);remember(a::Space::y,0x46ac3);remember(a::Space::y,0x54145);remember(a::Space::x,0x51913);
  a::Journal journal;const auto status=a::process(op,input,read,consume,journal,flags);
  if(status!=a::Status::applied){std::cerr<<"native status test "<<test<<" row "<<iteration<<" status "<<unsigned(status)<<'\n';return false;}
  for(std::size_t i=0;i<journal.size();++i){const auto e=*journal.at(i);expected[e.address]=e.value;}
  wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,part);wr(Reg_R4,partY);wr(Reg_N1,0xa1);wr(Reg_N5,a::bits(*input.context.n5));wr(Reg_R3,0x45678);wr(Reg_R6,0x34567);wr(Reg_R5,a::bits(*input.context.r5));wr(Reg_Y1,a::bits(op==a::Operation::compile||op==a::Operation::user?flags:input.pitch));wr(Reg_Y0,a::bits(input.velocity));
  if(op==a::Operation::hold||op==a::Operation::sustain||op==a::Operation::mode){wr(Reg_A,0);wr(Reg_A1,a::bits(flags));}
  dsp.setPC(start);bool finished=false;
  for(unsigned budget=0;budget<100000;++budget){const unsigned pc=unsigned(dsp.getPC().var);
   if(std::find(endpoints.begin(),endpoints.end()-1,pc)!=endpoints.end()-1){
    originalEvents.push_back({a::Endpoint(pc),reg(Reg_R1),reg(Reg_R4),pc==0x5419e?reg(Reg_R1):0,a::store(reg(Reg_Y1)),a::store(reg(Reg_Y0)),a::store(reg(Reg_A1)),{a::store(reg(Reg_N5)),a::store(reg(Reg_M0)),a::store(reg(Reg_M6)),a::store(reg(Reg_R5))}});originalEvents.back().context.r3=a::store(reg(Reg_R3));originalEvents.back().context.m5=a::store(reg(Reg_M5));originalEvents.back().context.r6=a::store(reg(Reg_R6));originalEvents.back().context.m1=a::store(reg(Reg_M1));if(pc==0x523ed)wr(Reg_Y0,0);dsp.setPC(0x101);
   }
   const unsigned next=unsigned(dsp.getPC().var);if(memory.get(MemArea_P,next)==0xc&&reg(Reg_SP)==0){finished=true;break;}dsp.execInterpreter();
  }
  if(!finished){std::cerr<<"watchdog test "<<test<<" row "<<iteration<<" pc "<<std::hex<<unsigned(dsp.getPC().var)<<'\n';return false;}
  for(const auto& entry:expected){const auto s=(entry.first>>24)?a::Space::y:a::Space::x;const auto at=entry.first&0xffffffu;const auto actual=get(s,at);if(actual!=entry.second){std::cerr<<"mismatch test "<<test<<" row "<<iteration<<" at "<<std::hex<<entry.first<<" actual "<<actual<<" expected "<<entry.second<<std::dec<<'\n';return false;}++checks;}
  if(nativeEvents.size()!=originalEvents.size()){std::cerr<<"event count test "<<test<<" row "<<iteration<<" native "<<nativeEvents.size()<<" original "<<originalEvents.size()<<'\n';return false;}
  for(unsigned i=0;i<nativeEvents.size();++i){const auto& n=nativeEvents[i];const auto& o=originalEvents[i];if(n.context.r3!=o.context.r3||n.context.r6!=o.context.r6||n.context.m5!=o.context.m5||n.context.m1!=o.context.m1||n.context.n5!=o.context.n5||n.context.r5!=o.context.r5||n.context.m0!=o.context.m0||n.context.m6!=o.context.m6){std::cerr<<"context mismatch test "<<test<<" row "<<iteration<<" endpoint "<<std::hex<<unsigned(n.entry)<<" n5 "<<n.context.n5.value_or(-999)<<' '<<o.context.n5.value_or(-999)<<" r5 "<<n.context.r5.value_or(-999)<<' '<<o.context.r5.value_or(-999)<<'\n';return false;}if((n.entry==a::Endpoint::retireProgram&&n.program!=o.program)||n.entry!=o.entry||((n.entry==a::Endpoint::noteOn||n.entry==a::Endpoint::noteOnLegato||n.entry==a::Endpoint::noteOff||n.entry==a::Endpoint::matrixOn||n.entry==a::Endpoint::matrixOff||n.entry==a::Endpoint::sendOn||n.entry==a::Endpoint::sendOff)&&(n.pitch!=o.pitch||n.velocity!=o.velocity))||((n.entry==a::Endpoint::clearNotes||n.entry==a::Endpoint::modeOff||n.entry==a::Endpoint::modeOn)&&n.control!=o.control)){std::cerr<<"event mismatch test "<<test<<" row "<<iteration<<" event "<<i<<" entry "<<std::hex<<unsigned(n.entry)<<' '<<unsigned(o.entry)<<" pitch "<<n.pitch<<' '<<o.pitch<<" velocity "<<n.velocity<<' '<<o.velocity<<'\n';return false;}++checks;}
  ++scenarios;
  return true;
 };
 for(unsigned test=0;test<17;++test)for(unsigned iteration=0;iteration<1024;++iteration){
  const unsigned part=(iteration&1)?0x10000:0xc40,partY=part+(part>=0x4000?0x169:0),base=part+0xa1;
  for(unsigned off=0x93;off<=0x130;++off){set(a::Space::x,part+off,0);set(a::Space::y,partY+off,0);}
  for(unsigned at=0x70000;at<0x70200;++at)set(a::Space::x,at,0);
  for(unsigned at=0x46ead;at<=0x46eb2;++at)set(a::Space::x,at,0);
  set(a::Space::x,0,part);set(a::Space::y,0,partY);set(a::Space::y,0x16,1);set(a::Space::y,0x17,0x7fffff);
  set(a::Space::x,0x46eae,base);set(a::Space::x,0x46ead,1);set(a::Space::x,0x48113,a::Word(iteration&1));
  const unsigned count=1+random()%16;
  for(unsigned i=0;i<=count;++i){set(a::Space::x,base+i,a::Word((1+random()%125)*65536));set(a::Space::y,base+i+(base>=0x4000?0x169:0),a::Word((1+random()%127)*65536));}
  set(a::Space::y,partY+0x97,base+count);set(a::Space::x,part+0x97,base+random()%count);
  set(a::Space::x,part+0x98,a::Word((1+random()%125)*65536));
  const unsigned modes[]{0x51608,0x51622,0x51601,0x515cb,0x515e6,0x51600,0x51607};
  set(a::Space::x,part+0x95,modes[iteration%7]);set(a::Space::y,partY+0x98,(iteration&2)?0x51608:0x51622);
  set(a::Space::x,part+0x96,a::Word(iteration%8));set(a::Space::y,partY+0x96,a::Word((iteration/8)%8));
  set(a::Space::y,partY+0x9e,0x70000);set(a::Space::x,part+0x9e,96);
  set(a::Space::y,partY+0x9d,a::Word(random()%32));set(a::Space::x,part+0x9d,0x70000);
  set(a::Space::x,part+0x9c,1);set(a::Space::x,part+0x9a,count);
  set(a::Space::x,part+0x126,iteration&2?0x71000:0x1f38);set(a::Space::x,0x54133,iteration&4?0x71000:0x72000);set(a::Space::x,0x71002,0x100000);set(a::Space::x,0x1f3a,0x100000);set(a::Space::x,0x4c000,a::store(random()));set(a::Space::x,0x4c001,a::store(random()));
  a::Operation op=a::Operation::selectNote;unsigned start=unsigned(modes[iteration%7]);a::Word flags=0;
  if(test==1){op=a::Operation::retrigger;start=0x51585;}
  if(test==2){op=a::Operation::compact;start=0x517dd;for(unsigned i=0;i<count;++i)if(random()%3==0)set(a::Space::y,base+i+(base>=0x4000?0x169:0),-65536);}
  if(test==3){op=a::Operation::compile;start=0x5186a;flags=a::Word((1+iteration%63)*65536);}
  if(test==4){op=a::Operation::userChanged;start=0x51915;set(a::Space::x,part+0x9f,iteration%65?iteration%65*65536:7);}
  if(test==5){op=a::Operation::hold;start=0x51829;flags=(iteration%2)*65536;}
  if(test==6){op=a::Operation::sustain;start=0x5179c;flags=(iteration%2)*65536;}
  if(test==7){op=a::Operation::keyOff;start=0x51768;}
  if(test==8){op=a::Operation::pulse;start=0x514fd;}
  if(test==9){op=a::Operation::user;start=0x5191f;flags=0;}
  if(test==10){op=a::Operation::mode;start=0x51807;flags=a::Word((iteration%10)*65536);}
  if(test==11){op=a::Operation::service;start=0x5148c;}
  if(test==12){op=a::Operation::keyOn;start=0x516a4;}
  if(test==13){op=a::Operation::resetKeys;start=0x51974;}
  if(test==14){op=a::Operation::alignTransport;start=0x51597;set(a::Space::y,0x48573,a::Word(iteration%24));set(a::Space::x,part+0x9f,0x10000);}
  if(test==15){op=a::Operation::service;start=0x5148c;}
  if(test==16){op=a::Operation::keyOn;start=0x516a4;set(a::Space::y,partY+0x99,(iteration%2)*65536);for(unsigned i=0;i<count;++i)if(iteration%3==0)set(a::Space::y,base+i+(base>=0x4000?0x169:0),a::store(a::bits(get(a::Space::y,base+i+(base>=0x4000?0x169:0)))|1u));set(a::Space::x,part+0x9d,0x70000+(iteration%2));}
  // Per-operation physical state, including the extra source reads performed
  // by original compaction/chord traversal. No invented pattern table is used.
  set(a::Space::y,partY+0x9c,a::Word(get(a::Space::x,0x48576+iteration%17)*64));set(a::Space::y,partY+0x9f,a::Word((iteration%128)*65536));
  const auto swing=(iteration%128)*16384;set(a::Space::x,part+0xa0,a::Word(0x400000+swing));set(a::Space::y,partY+0xa0,a::Word(0x400000-swing));
  set(a::Space::x,0x70000,0x640006);set(a::Space::x,0x70001,-6);set(a::Space::x,0x70002,-65536);
  if(test==3||test==9)set(a::Space::x,part+0x9e,0);
  if(test==9){set(a::Space::x,0x47e4f,a::Word((iteration%32)*65536));for(unsigned i=0;i<32;++i){set(a::Space::x,0x47e51+6*i,a::Word((random()%128)*65536));set(a::Space::x,0x47e53+6*i,a::Word((random()%128)*65536));set(a::Space::x,0x47e55+6*i,(random()%3?1:0)*65536);}}
  if(test==8){if(iteration&1){set(a::Space::x,0x70000,-6);set(a::Space::x,0x70001,0x640006);}set(a::Space::x,part+0x9f,0);}
  if(test==12){set(a::Space::y,partY+0x97,base);set(a::Space::x,part+0x97,base);set(a::Space::x,part+0x9a,0);set(a::Space::x,part+0x9f,0x10000);}
  if(test==11||test==12||test==16){
   set(a::Space::y,0x35,0);set(a::Space::y,0x36,0x123456);set(a::Space::y,0x37,128);set(a::Space::x,part+0x9b,iteration%3?0:-1);
   set(a::Space::y,partY+0x9b,a::Word(iteration%896));set(a::Space::y,0x5586b,896);set(a::Space::x,0x53ebd,0x123456);
   set(a::Space::y,0x54145,0x400000);set(a::Space::y,0x55865,0x3fffff);
   set(a::Space::y,0x53eb7,0);set(a::Space::y,0x53eb8,0x123456);set(a::Space::y,0x53ec0,128);
   set(a::Space::x,0x53eba,iteration%3==0?0:1);set(a::Space::x,part+0x99,iteration%5==0?-65536:0);
  }
  if(test==15){
   for(unsigned at:{0x35u,0x36u,0x37u})set(a::Space::y,at,a::store(random()));
   set(a::Space::x,part+0x9b,a::store(random()));set(a::Space::x,part+0x99,0);set(a::Space::x,part+0x9f,0);set(a::Space::x,part+0x9c,100);
   set(a::Space::y,partY+0x9b,a::Word(random()%1024));set(a::Space::y,0x5586b,a::Word(random()%1024));
   set(a::Space::x,0x53ebd,a::store(random()));set(a::Space::y,0x55865,a::store(random()));
  }
  if((test==5||test==6)&&(iteration&2))set(a::Space::y,base+count+(base>=0x4000?0x169:0),a::store(a::bits(get(a::Space::y,base+count+(base>=0x4000?0x169:0)))|1u));
  a::Registers input{part,partY,get(a::Space::x,base),0x640000};
  if(!verify(op,start,input,flags,test,iteration))return 1;
 }

 // Retained timelines: input, release, hold and live pattern/clock/length/swing
 // edits share original physical state across every service and program edit.
 const unsigned part=0xc40,partY=part,base=part+0xa1;
 const unsigned modes[]{0x51608,0x51622,0x51601,0x515cb,0x515e6,0x51600,0x51607};
 for(unsigned mode=0;mode<7;++mode)for(unsigned hold=0;hold<2;++hold)for(unsigned transport=0;transport<3;++transport){
  for(unsigned off=0x93;off<=0x130;++off){set(a::Space::x,part+off,0);set(a::Space::y,partY+off,0);}
  set(a::Space::x,0,part);set(a::Space::y,0,partY);set(a::Space::x,part+0x95,modes[mode]);set(a::Space::x,part+0x96,3);
  set(a::Space::x,part+0x97,base);set(a::Space::y,partY+0x97,base);set(a::Space::y,partY+0x9e,0x70000);
  set(a::Space::x,part+0x9d,0x70000);set(a::Space::x,part+0x126,0x1f38);
  set(a::Space::y,partY+0x99,hold?65536:0);set(a::Space::x,part+0xa0,0x400000);set(a::Space::y,partY+0xa0,0x400000);
  set(a::Space::y,partY+0x9c,24*64);set(a::Space::y,partY+0x9f,64*65536);
  set(a::Space::x,0x53eba,a::Word(transport)-1);set(a::Space::y,0x5586b,896);set(a::Space::x,0x53ebd,0x123456);
  set(a::Space::x,0x46eae,base);set(a::Space::x,0x46eaf,0);set(a::Space::x,0x46eb1,0);
  set(a::Space::x,0x70000,0x640006);set(a::Space::x,0x70001,-6);set(a::Space::x,0x70002,-65536);
  if(!verify(a::Operation::compile,0x5186a,{part,partY,0,0},65536,13,mode))return 1;
  for(unsigned visit=0;visit<512;++visit){
   const auto high=a::Word(visit/4),low=a::Word((visit%4)*0x400000);
   set(a::Space::y,0x35,high);set(a::Space::y,0x36,low);set(a::Space::y,0x37,128);
   set(a::Space::y,0x53eb7,high);set(a::Space::y,0x53eb8,low);set(a::Space::y,0x53ec0,128);
   set(a::Space::y,0x55865,a::store(a::I(visit)*65536));set(a::Space::y,0x54145,a::store(a::I(visit)*65536+16384));
   if(visit%64==0||visit%64==16){const a::Registers key{part,partY,a::Word((visit%64?64:60)*65536),a::Word((64+visit%63)*65536)};if(!verify(a::Operation::keyOn,0x516a4,key,0,14,visit))return 1;}
   if(visit%64==32||visit%64==48){const a::Registers key{part,partY,a::Word((visit%64==32?60:64)*65536),0};if(!verify(a::Operation::keyOff,0x51768,key,0,15,visit))return 1;}
   if(visit%100==50){
    const a::Word flags=a::Word((1+(visit/100+mode)%63)*65536);set(a::Space::y,partY+0x9c,get(a::Space::x,0x48576+(visit/100)%17)*64);
    set(a::Space::y,partY+0x9f,a::Word((visit%128)*65536));set(a::Space::x,part+0xa0,a::Word(0x400000+(visit%128)*16384));set(a::Space::y,partY+0xa0,a::Word(0x400000-(visit%128)*16384));
    if(!verify(a::Operation::compile,0x5186a,{part,partY,0,0},flags,16,visit))return 1;
   }
   if(visit%200==75||visit%200==125){const auto value=a::Word(visit%200==75?65536:0);if(!verify(a::Operation::sustain,0x5179c,{part,partY,0,0},value,18,visit))return 1;}
   if(visit%256==90){const auto value=a::Word(hold?0:65536);if(!verify(a::Operation::hold,0x51829,{part,partY,0,0},value,19,visit))return 1;}
   if(!verify(a::Operation::service,0x5148c,{part,partY,0,0},0,17,visit))return 1;
  }
 }
 std::cout<<"PASS checks="<<checks<<" scenarios="<<scenarios<<'\n';
}
