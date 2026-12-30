#include "virion/ti2_filter_coefficient_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace fo=virion::ti2::filter_owner;
int main(int argc,char**argv) {
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,address,value;while(f>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!f.eof())return 2;}
 const auto get=[&](EMemArea area,unsigned address){auto v=memory.get(area,address);return v&0x800000?int(v)-0x1000000:int(v);};
 const auto put=[&](EMemArea area,unsigned address,int v){memory.set(area,address,unsigned(v)&0xffffff);};
 const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v));};
 const auto regs=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i){wr(EReg(Reg_M0+i),0xffffff);wr(EReg(Reg_N0+i),0);}};
 const auto run=[&](unsigned pc,unsigned stop){dsp.setPC(pc);unsigned steps=0;while(unsigned(dsp.getPC().var)!=stop&&steps++<20000)dsp.execInterpreter();return unsigned(dsp.getPC().var)==stop;};
 virion::ti2::FilterTables tables;
 for(unsigned i=0;i<288;++i)tables.feedback[i]=get(MemArea_Y,0x46b58+i);
 for(unsigned i=0;i<32;++i)tables.frequency[i]=get(MemArea_Y,0x46c78+i);
 for(unsigned row=0;row<4;++row)for(unsigned i=0;i<9;++i)tables.gain[row][i]=get(MemArea_Y,0x46af4+row*9+i);
 fo::Profiles profiles;for(unsigned row=0;row<3;++row)for(unsigned i=0;i<3;++i){profiles.rows[row].x[i]=get(MemArea_X,0xb3a+row*3+i);profiles.rows[row].y[i]=get(MemArea_Y,0xb3a+row*3+i);}
 std::mt19937 rng(380038);const auto word=[&](){return int(rng()&0xffffff)-8388608;};const auto positive=[&](){return int(rng()&0x7fffff);};
 constexpr std::array<unsigned,4> shapes{{0xa58,0xa6b,0xa7f,0x50238}};
 unsigned words=0,sections=0,firsts=0,seconds=0;
 const auto compare=[&](unsigned test,const char*label,int actual,int wanted){++words;if(actual==wanted)return true;std::cerr<<"FAIL case="<<test<<" field="<<label<<" original="<<actual<<" native="<<wanted<<'\n';return false;};
 // Full original filter initialization, including conditional history clearing.
 for(unsigned test=0;test<65536;++test) {
  fo::Initialization in{word(),word(),word(),word(),word(),word(),word(),word(),word()};
  if(test%3==0)in.triggerX49238=0;
  fo::InitialState state;for(auto& w:state.expandedX11)w=word();
  regs();wr(Reg_R1,0x74000);wr(Reg_R4,0x3000);wr(Reg_Y0,unsigned(in.registerY0));wr(Reg_Y1,unsigned(in.registerY1));
  put(MemArea_Y,2,0x4000);put(MemArea_Y,0x3019,in.ownerY19);put(MemArea_Y,0x3022,in.ownerY22);put(MemArea_Y,0x3015,in.ownerY15);put(MemArea_Y,0x3014,in.ownerY14);
  put(MemArea_X,0x73ff8,in.partXMinus8);put(MemArea_X,0x74019,in.partX19);put(MemArea_X,0x49238,in.triggerX49238);
  for(unsigned i=0;i<14;++i)put(MemArea_X,0x4011+i,state.expandedX11[i]);
  memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,0x4fe9a);
  if(!fo::initialize(state,in)||!run(0x1ef0,0x1ef2))return 3;
  for(unsigned i=0;i<14;++i)if(!compare(test,"initializedX11",get(MemArea_X,0x4011+i),state.expandedX11[i]))return 1;
 }
 // A05 through its actual shape callback; stop before the final source jump.
 for(unsigned test=0;test<32768;++test) {
  const unsigned cutoff=test<8192?test%7936:unsigned(rng())%7936;
  const int resonance=positive(),gain=positive();const unsigned shape=test%4;
  regs();wr(Reg_R4,0x3000);wr(Reg_Y0,unsigned(resonance));wr(Reg_Y1,cutoff);put(MemArea_X,0x3000,shapes[shape]);put(MemArea_X,0x3001,0x1ef0);put(MemArea_Y,0x46acd,gain);
  if(!run(0xa05,0xa2d))return 3;
  const auto c=virion::ti2::filterSection(tables,cutoff,resonance,gain,virion::ti2::FilterShape(shape));
  for(unsigned i=0;i<5;++i)if(!compare(test,"coefficientX",get(MemArea_X,0xb30+i),c[i])||!compare(test,"coefficientY",get(MemArea_Y,0xb30+i),c[i]))return 1;
  ++sections;
 }
 for(unsigned test=0;test<32768;++test) {
  fo::Inputs in;
  in.physicalX2F=positive();in.globalY8=word();in.globalYB=word();in.globalYC=word();in.rateX484B7=(test%3==0)?0:word()/16;
  in.partXMinusA=word();in.partX14=word();in.partX15=word();in.partX18=word();in.partX1A=word();in.partX1B=positive();in.partX1C=word();in.partX1D=word();in.partX1E=word();in.partX26=positive();
  in.ownerY14=word();in.ownerY15=word();in.ownerY18=word();in.ownerY1A=word();in.ownerY1B=positive();in.ownerY1C=word();
  in.scale11=word();in.scale13=word();in.offset11=word();in.offset13=word();in.globalX48163=test%2;in.globalYE=word();
  const auto route=test%4;in.partX1F=shapes[(test/4)%4];in.partX21=shapes[(test/16)%4];
  in.partX20=std::array<unsigned,4>{{0xa92,0xac5,0xa91,0x50201}}[route];in.partX22=std::array<unsigned,4>{{0xaf1,0xaf1,0xb2b,0x5021d}}[route];
  in.ownerY1F=0x46af4+9*((test/64)%4);in.ownerY21=0x46af4+9*((test/256)%4);in.ownerY20=0xb3a+3*(route<2?0:route-1);
  const auto first=fo::produce(tables,profiles,in,false);if(first.status!=fo::Status::applied){std::cerr<<"first rejected "<<int(first.status)<<'\n';return 4;}
  const auto setup=[&](){
   regs();wr(Reg_R0,0x2000);wr(Reg_R1,0x74000);wr(Reg_R4,0x3000);put(MemArea_Y,2,0x4000);
   put(MemArea_X,0x202f,in.physicalX2F);put(MemArea_Y,8,in.globalY8);put(MemArea_Y,0xb,in.globalYB);put(MemArea_Y,0xc,in.globalYC);put(MemArea_Y,0xe,in.globalYE);put(MemArea_X,0x484b7,in.rateX484B7);put(MemArea_X,0x48163,in.globalX48163);
   for(const auto& p:std::array<std::pair<int,int>,14>{{{-10,in.partXMinusA},{0x14,in.partX14},{0x15,in.partX15},{0x18,in.partX18},{0x1a,in.partX1A},{0x1b,in.partX1B},{0x1c,in.partX1C},{0x1d,in.partX1D},{0x1e,in.partX1E},{0x26,in.partX26},{0x1f,int(in.partX1F)},{0x20,int(in.partX20)},{0x21,int(in.partX21)},{0x22,int(in.partX22)}}})put(MemArea_X,unsigned(0x74000+p.first),p.second);
   for(const auto& p:std::array<std::pair<unsigned,int>,9>{{{0x14,in.ownerY14},{0x15,in.ownerY15},{0x18,in.ownerY18},{0x1a,in.ownerY1A},{0x1b,in.ownerY1B},{0x1c,in.ownerY1C},{0x1f,int(in.ownerY1F)},{0x20,int(in.ownerY20)},{0x21,int(in.ownerY21)}}})put(MemArea_Y,0x3000+p.first,p.second);
   put(MemArea_X,0x4011,in.scale11);put(MemArea_Y,0x4012,in.offset11);put(MemArea_X,0x4013,in.scale13);put(MemArea_Y,0x4014,in.offset13);
  };
  setup();if(!run(0x938,0xa2d))return 3;
  const auto check=[&](bool second,const fo::Output& o){
   for(unsigned i=0;i<5;++i){const auto c=std::array<int,5>{{o.coefficients.b0,o.coefficients.b1,o.coefficients.b2,o.coefficients.f1,o.coefficients.f2}}[i];if(!compare(test,"generatedX",get(MemArea_X,0xb30+i),c)||!compare(test,"generatedY",get(MemArea_Y,0xb30+i),c))return false;}
   return compare(test,"cutoff",get(MemArea_Y,second?0x46aca:0x46ac9),o.cutoff)&&compare(test,"resonance",get(MemArea_Y,second?0x46acc:0x46acb),o.resonance)&&compare(test,"gain",get(MemArea_Y,0x46acd),o.gain)&&compare(test,"YE",get(MemArea_Y,0xe),o.stageGain)&&(!second||compare(test,"source",get(MemArea_Y,0x46ace),o.source));
  };
  if(!check(false,first.output))return 1;++firsts;
  std::array<int,128> x{},y{};virion::ti2::filter_routing::FirstState firstState;
  const unsigned frames=4+2*((test/4)%63);
  if(test<2048) {
   for(auto& v:x)v=word();for(auto& v:y)v=word();for(auto& v:firstState.y)v=word();
   regs();wr(Reg_R0,0x5000);wr(Reg_R6,0xc00);wr(Reg_M6,127);wr(Reg_N6,2);
   put(MemArea_Y,0x4856c,frames);put(MemArea_Y,0x4856e,frames/2);
   for(unsigned i=0;i<6;++i)put(MemArea_Y,0x5000+i,firstState.y[i]);
   for(unsigned i=0;i<frames;++i){put(MemArea_X,0xc00+i,x[i]);put(MemArea_Y,0xc00+i,y[i]);}
   memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,in.partX20);
   if(!virion::ti2::filter_routing::processFirst(virion::ti2::filter_routing::Route(route),first.output.coefficients,first.output.stageGain,firstState,x.data(),y.data(),frames)||!run(0x1ef0,0x1ef2))return 3;
   for(unsigned i=0;i<frames;++i)if(!compare(test,"continuedF1X",get(MemArea_X,0xc00+i),x[i])||!compare(test,"continuedF1Y",get(MemArea_Y,0xc00+i),y[i]))return 1;
   for(unsigned i=0;i<6;++i)if(!compare(test,"continuedF1state",get(MemArea_Y,0x5000+i),firstState.y[i]))return 1;
  }
  const auto second=fo::produce(tables,profiles,in,true,&first.output);if(second.status!=fo::Status::applied){std::cerr<<"second rejected "<<int(second.status)<<'\n';return 4;}
  // F2 runs after F1; restore actual entry registers, retain produced globals.
  regs();wr(Reg_R0,0x2000);wr(Reg_R1,0x74000);wr(Reg_R4,0x3000);
  if(!run(0x98d,0xa2d))return 3;
  if(!check(true,second.output))return 1;++seconds;
  if(test<2048) {
   virion::ti2::filter_routing::State state{word(),word(),word(),word()};
   regs();wr(Reg_R0,0x6000);wr(Reg_R6,0xc00);wr(Reg_M6,127);wr(Reg_N6,2);
   put(MemArea_Y,0x46acf,0x6100);put(MemArea_Y,0x4856c,frames);put(MemArea_Y,0x4856e,frames/2);
   const auto history=std::array<int,4>{{state.input1,state.input2,state.output1,state.output2}};
   for(unsigned i=0;i<4;++i)put(MemArea_X,0x6000+i,history[i]);
   memory.set(MemArea_P,0x1ef0,0x0bf080);memory.set(MemArea_P,0x1ef1,in.partX22);
   if(!virion::ti2::filter_routing::processSecond(virion::ti2::filter_routing::Route(route),second.output.source,second.output.coefficients,state,x.data(),y.data(),frames)||!run(0x1ef0,0x1ef2))return 3;
   for(unsigned i=0;i<frames;++i)if(!compare(test,"continuedF2X",get(MemArea_X,0xc00+i),x[i])||!compare(test,"continuedF2Y",get(MemArea_Y,0xc00+i),y[i]))return 1;
   const auto final=std::array<int,4>{{state.input1,state.input2,state.output1,state.output2}};
   for(unsigned i=0;i<4;++i)if(!compare(test,"continuedF2state",get(MemArea_X,0x6000+i),final[i]))return 1;
  }
 }
 std::cout<<"PASS initializations=65536 A05_sections="<<sections<<" F1="<<firsts<<" F2="<<seconds<<" continued_pairs=2048 words="<<words<<" max_word_error=0 seed=380038\n";
}
