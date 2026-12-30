#include "virion/ti2_matrix_source_receivers.hpp"
#include <vector>
#include "virion/ti2_part_control_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace mw=virion::ti2::matrix_words;
namespace pc=virion::ti2::part_control;
namespace mp=virion::ti2::matrix_primary;namespace pr=virion::ti2::primary_receivers;
namespace ms=virion::ti2::matrix_source_receivers;namespace lc=virion::ti2::lfo_control;namespace so=virion::ti2::source_owner;
static std::vector<std::uint8_t> bytes(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){
 if(argc!=8)return 2;
 virion::ti2::lfo_words::Resources waveResources;
 {std::ifstream f(argv[7]);if(!virion::ti2::lfo_words::loadResources(f,waveResources))return 2;}
 auto data=bytes(argv[3]);auto primary=pr::Resources::parse(data.data(),data.size());
 data=bytes(argv[4]);auto metadata=virion::ti2_control_receivers::Metadata::parse(data.data(),data.size());
 data=bytes(argv[5]);auto lfo=lc::Resources::parse(data.data(),data.size());
 data=bytes(argv[6]);auto envelope=pc::Resources::parse(data.data(),data.size());
 if(!primary||!metadata||!lfo||!envelope)return 2;
 ms::Resources receiverResources{*primary,*lfo,*envelope};
 std::array<unsigned,55> destinations{};unsigned destinationCount=0;
 for(auto r:pr::receivers)destinations[destinationCount++]=r.ordinal;
 for(auto r:lc::receivers)destinations[destinationCount++]=r.ordinal;
 for(auto r:pc::receivers)destinations[destinationCount++]=r.ordinal;
 if(destinationCount!=55)return 2;
 mw::Resources resources;
 {std::ifstream f(argv[2],std::ios::binary);std::array<std::uint8_t,mw::Resources::byteSize>b{};f.read(reinterpret_cast<char*>(b.data()),b.size());auto r=mw::Resources::parse(b.data(),b.size());if(!r)return 2;resources=*r;}
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,address,value;while(f>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,std::int64_t v){memory.set(area,at,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea area,unsigned at){return mw::wrap(mw::Word(memory.get(area,at)));};
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value));};
 constexpr unsigned partBase=0x72040,partY=partBase+0x169,physical=0x50,expandedBase=0x45c80;
 std::mt19937 rng(610061);const auto word=[&](){return mw::Word(rng()&0xffffff)-8388608;};
 std::uint64_t compared=0;unsigned visits=0;
 pc::PartSnapshot retainedPart;pc::Expanded retainedExpanded;mw::Globals retainedGlobals;mp::Physical retainedPhysical;ms::Globals retainedReceiverGlobals;
 const auto run=[&](unsigned entry){put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);
  unsigned steps=0;while(dsp.getPC().var!=0x20002&&steps++<40000)dsp.execInterpreter();return dsp.getPC().var==0x20002;};
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,partBase);wr(Reg_R4,partY);put(MemArea_X,0,partBase);put(MemArea_Y,0,partY);put(MemArea_X,2,physical);put(MemArea_Y,2,expandedBase);};
 const auto check=[&](const char* what,int actual,int expected,unsigned test,unsigned index){++compared;if(actual==expected)return true;
  std::cerr<<"FAIL "<<what<<" test="<<test<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
 for(unsigned test=0;test<32768;++test){
  pc::PartSnapshot part;part.originalR1=partBase;for(auto&v:part.x)v=word();for(auto&v:part.y)v=word();
  pc::Expanded expanded;for(auto&v:expanded.cells)v=word();
  mw::Globals globals;globals.revision55FE4=word();globals.activeSource481A9=word();globals.oldSourceXB4F=word();globals.inputX5=word();globals.maskedY5=word();globals.savedPartX4=word();globals.savedPartY4=word();for(auto&v:globals.notificationMarks)v=word();
  if(test>=16384&&test%64){part=retainedPart;expanded=retainedExpanded;globals=retainedGlobals;}
  mp::Physical physicalRows;physicalRows.count=1+test%55;physicalRows.interpolationY4847A=word();
  for(unsigned i=0;i<55;++i){for(unsigned j=0;j<50;++j){physicalRows.rows[i].x[j]=word();physicalRows.rows[i].y[j]=word();}physicalRows.rows[i].x[0x2c]=i%3?int(partBase):0x75040;}
  if(test>=16384&&test%64)physicalRows=retainedPhysical;
  part.x[0x40+0xc]=mw::Word(rng()&0x7fffffu);
  part.x[0x40-8]=0x400000;
  for(unsigned lane=0;lane<3;++lane) {
   const auto at=0x40-0x27+8*lane;
   part.x[at+2]=mw::Word(rng()&0x7fffffu);part.y[at+3]=0;part.y[at+4]=mw::Word(rng()%0x200000);
  }
  if(test<14080)for(unsigned lane=0;lane<3;++lane)
   part.y[unsigned(-0x26+int(8*lane)+0x40)]=mw::wrap(int((1u<<((test/55)%24))|0x55aau));
  ms::Globals receiverGlobals;receiverGlobals.rate484B5=test&1?0x4406f7:0x3e8000;
  receiverGlobals.notification481AA=word();receiverGlobals.key4923A=0x20000;
  receiverGlobals.tempoHi53EB7=mw::Word(rng()&0x7fffffu);receiverGlobals.tempoLo53EB8=word();
  receiverGlobals.shared=envelope->shared;
  if(test>=16384&&test%64)receiverGlobals=retainedReceiverGlobals;

  mw::SourceWords current{};for(auto&v:current)v=word();
  mw::Inputs input{word(),word(),word(),{}};
  if(test<14080)input.noteX2E=int((test/12)%128)*65536+int(test%12);
  const auto random=word(),bend=word();
  input.negativeNoteWaveX48390.emplace();for(unsigned i=0;i<16;++i)(*input.negativeNoteWaveX48390)[i]=get(MemArea_X,0x48390+i);
  const auto setx=[&](int offset,mw::Word v){part.x[unsigned(offset+0x40)]=v;};
  const auto sety=[&](int offset,mw::Word v){part.y[unsigned(offset+0x40)]=v;};
  setx(0xb2,test%7?1:0);sety(0xb2,test%3?1:0);setx(0xca,test&1);setx(0xcb,(test>>1)&1);
  constexpr std::array<unsigned,6> offsets{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
  for(unsigned i=0;i<6;++i)setx(offsets[i],test%11==i?0:mw::Word(resources.sources[19+(test+i)%21].callback));
  for(unsigned i=0;i<20;++i){
   sety(0xc1+int(i),mw::Word(3*(test%2?rng()%20:i)));
   setx(0xd5+int(3*i),int(metadata->binding(destinations[(test+i)%55])->descriptor));
  }
  // Explicit authored/fractional receiver boundaries at null source depth.
  // Later cases retain the independent full-depth aliased-target cohort.
  if(test<14080)for(unsigned i=0;i<20;++i) {
   const auto ordinal=destinations[test%55];
   const int q=test<7040?int(test/55)*65536:std::array<int,10>{{0,1,0xffff,0x400000,0x400001,0x408000,0x7f0000,0x7f0001,0x7ffffe,0x7fffff}}[(test/55)%10];
   setx(0xc1+int(i),0);setx(0xd5+int(3*i),int(metadata->binding(ordinal)->descriptor));
   virion::ti2::MatrixTarget target(q);setx(0xd6+int(3*i),target.high());setx(0xd7+int(3*i),mw::wrap(int(target.low())));
  }
  physicalRows.rows[0].x[0x2f]=*input.velocityX2F;physicalRows.rows[0].y[0x2f]=*input.releaseVelocityY2F;physicalRows.rows[0].x[0x2e]=*input.noteX2E;
  for(unsigned i=0;i<55;++i)for(unsigned j=0;j<50;++j){put(MemArea_X,0x50+0x32*i+j,physicalRows.rows[i].x[j]);put(MemArea_Y,0x50+0x32*i+j,physicalRows.rows[i].y[j]);}
  put(MemArea_X,0x49236,physicalRows.count);put(MemArea_Y,0x4847a,physicalRows.interpolationY4847A);
  put(MemArea_X,0x484b5,receiverGlobals.rate484B5);put(MemArea_X,0x481aa,receiverGlobals.notification481AA);
  put(MemArea_X,0x4923a,receiverGlobals.key4923A);put(MemArea_X,0x53eb7,receiverGlobals.tempoHi53EB7);put(MemArea_X,0x53eb8,receiverGlobals.tempoLo53EB8);
  put(MemArea_Y,0x481a6,0);
  for(unsigned i=0;i<8;++i){put(MemArea_X,0xb12+i,receiverGlobals.shared[i].coefficient);put(MemArea_Y,0xb12+i,receiverGlobals.shared[i].target);}
  reset();
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,partBase-0x40+i,part.x[i]);put(MemArea_Y,partY-0x40+i,part.y[i]);}
  for(unsigned i=0;i<pc::Expanded::wordCount;++i)put(MemArea_X,expandedBase+i,expanded.cells[i]);
  for(unsigned i=0;i<7;++i)put(MemArea_Y,7+i,current[i]);
  put(MemArea_X,physical+0x2f,*input.velocityX2F);put(MemArea_Y,physical+0x2f,*input.releaseVelocityY2F);put(MemArea_X,physical+0x2e,*input.noteX2E);
  put(MemArea_X,expandedBase+0xe,random);expanded.at(0xe)=random;
  put(MemArea_Y,partY+0x9a,bend);sety(0x9a,bend);
  put(MemArea_X,0x55fe4,globals.revision55FE4);put(MemArea_X,0x481a9,globals.activeSource481A9);put(MemArea_X,0xb4f,globals.oldSourceXB4F);put(MemArea_X,5,globals.inputX5);put(MemArea_Y,5,globals.maskedY5);put(MemArea_X,4,globals.savedPartX4);put(MemArea_Y,4,globals.savedPartY4);
  for(unsigned i=0;i<20;++i)put(MemArea_X,0x481ab+i,globals.notificationMarks[i]);
  for(unsigned i=0;i<16;++i)put(MemArea_X,0x48490+i,resources.noteWave[i]);
  ms::Receiver receiver;if(!receiver.initialize(receiverResources,*metadata,physicalRows,receiverGlobals))return 2;
  const auto status=mw::service(part,expanded,globals,current,input,resources,receiver);
  if(status!=mw::Status::applied){std::cerr<<"native reject test="<<test<<" status="<<int(status)<<'\n';return 2;}
  if(!run(0xc79)||!run(0x37b)){std::cerr<<"timeout "<<test<<'\n';return 3;}
  for(unsigned i=0;i<pc::PartSnapshot::count;++i)if(!check("partX",get(MemArea_X,partBase-0x40+i),part.x[i],test,i)||!check("partY",get(MemArea_Y,partY-0x40+i),part.y[i],test,i))return 1;
  for(unsigned i=0;i<pc::Expanded::wordCount;++i)if(!check("expanded",get(MemArea_X,expandedBase+i),expanded.cells[i],test,i))return 1;
  for(unsigned i=0;i<7;++i)if(!check("sources",get(MemArea_Y,7+i),current[i],test,i))return 1;
  if(!check("revision",get(MemArea_X,0x55fe4),globals.revision55FE4,test,0)||!check("active",get(MemArea_X,0x481a9),globals.activeSource481A9,test,0)||!check("old",get(MemArea_X,0xb4f),globals.oldSourceXB4F,test,0)||!check("input",get(MemArea_X,5),globals.inputX5,test,0)||!check("masked",get(MemArea_Y,5),globals.maskedY5,test,0)||!check("savedX4",get(MemArea_X,4),globals.savedPartX4,test,0)||!check("savedY4",get(MemArea_Y,4),globals.savedPartY4,test,0))return 1;
  for(unsigned i=0;i<20;++i)if(!check("mark",get(MemArea_X,0x481ab+i),globals.notificationMarks[i],test,i))return 1;
  if(!check("interpolation",get(MemArea_Y,0x4847a),receiver.physical().interpolationY4847A,test,0))return 1;
  for(unsigned i=0;i<55;++i)for(unsigned j=0;j<50;++j)if(!check("physicalX",get(MemArea_X,0x50+0x32*i+j),receiver.physical().rows[i].x[j],test,i*50+j)||!check("physicalY",get(MemArea_Y,0x50+0x32*i+j),receiver.physical().rows[i].y[j],test,i*50+j))return 1;
  if(!check("notification",get(MemArea_X,0x481aa),receiver.globals().notification481AA,test,0))return 1;
  for(unsigned i=0;i<8;++i)if(!check("sharedX",get(MemArea_X,0xb12+i),receiver.globals().shared[i].coefficient,test,i)||!check("sharedY",get(MemArea_Y,0xb12+i),receiver.globals().shared[i].target,test,i))return 1;
  retainedReceiverGlobals=receiver.globals();
  retainedPart=part;retainedExpanded=expanded;retainedGlobals=globals;retainedPhysical=receiver.physical();++visits;
 }

 // Continued original P5648D visits use the same current row that receiver
 // scans mutate. No separately committed SourceState can overwrite those edits.
 unsigned sourceVisits=0,sourceOnly=0,retargets=0,phaseClears=0;
 std::uint64_t sourceCompared=0;
 for(unsigned scenario=0;scenario<256;++scenario) {
  pc::PartSnapshot p;p.originalR1=partBase;
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){p.x[i]=get(MemArea_X,0xc00+i);p.y[i]=get(MemArea_Y,0xc00+i);}
  for(unsigned bank=0;bank<4;++bank)for(unsigned stage=0;stage<6;++stage){p.x[6*bank+stage]=envelope->ordinary[bank][stage].coefficient;p.y[6*bank+stage]=envelope->ordinary[bank][stage].target;}
  p.y[0x40+0x32]=0;p.x[0x40+0xc]=0x100000;p.x[0x40-1]=0x400000;p.x[0x40-8]=0x400000;
  p.x[0x40-0x28]=0x1000;
  for(unsigned bank=0;bank<4;++bank){p.x[6*bank+2]=0;p.y[6*bank+2]=0x700000;}
  for(unsigned lane=0;lane<3;++lane) {
   const int at=-0x27+8*int(lane);p.x[unsigned(at+0x40)]=scenario%8==0?0:0x1000;
   p.x[unsigned(at+1+0x40)]=scenario%8==6?0x4f579:lfo->waves[scenario%6];p.x[unsigned(at+2+0x40)]=0x300000;
   p.y[unsigned(at+0x40)]=std::array<int,5>{{0,0x200000,0x400000,0x600000,0x7fffff}}[scenario%5];
   if(scenario%8==0)p.y[unsigned(at+0x40)]=0x400000;
   p.y[unsigned(at+1+0x40)]=int((scenario&8)?0x20002:2);if(p.y[unsigned(at+1+0x40)]>0x7fffff)p.y[unsigned(at+1+0x40)]=mw::wrap(p.y[unsigned(at+1+0x40)]);
   p.y[unsigned(at+2+0x40)]=0;p.y[unsigned(at+3+0x40)]=0;p.y[unsigned(at+4+0x40)]=0;
  }
  pc::Expanded ex;for(unsigned i=0;i<pc::Expanded::wordCount;++i)ex.at(i)=get(MemArea_X,expandedBase+i);ex.at(0xe)=word();
  mp::Physical rows;rows.count=55;rows.interpolationY4847A=word();
  for(unsigned i=0;i<55;++i) {
   rows.rows[i].x[0x2c]=i%3==2?0x75040:int(partBase);
   auto state=ms::readSources(rows.rows[i]);
   for(unsigned bank=0;bank<4;++bank){state.envelopes[bank].envelope.stage=std::uint32_t(rows.rows[i].x[0x2c])-0x3e + 6*bank;state.envelopes[bank].envelope.level48=std::int64_t(0x400000)*16777216;}
   for(auto& lane:state.lfos){lane.rateBasis=0x400000;lane.phase=scenario%8==0?0:0x123456;lane.phaseHistory=scenario%8==0?0:0x654321;}
   state.lfos[2].unusedY0=-0x100000;ms::writeSources(rows.rows[i],state);
  }
  rows.rows[0].x[0x2f]=0x500000;rows.rows[0].y[0x2f]=0x300000;rows.rows[0].x[0x2e]=int(scenario%128)*65536;
  ms::Globals rg;rg.rate484B5=scenario&1?0x4406f7:0x3e8000;rg.shared=envelope->shared;rg.tempoHi53EB7=0x100000;rg.key4923A=0x20000;
  ms::Receiver receiver;if(!receiver.initialize(receiverResources,*metadata,rows,rg))return 2;
  mw::Globals mg;
  mw::Inputs in{rows.rows[0].x[0x2f],rows.rows[0].y[0x2f],rows.rows[0].x[0x2e],{}};
  in.negativeNoteWaveX48390.emplace();for(unsigned i=0;i<16;++i)(*in.negativeNoteWaveX48390)[i]=get(MemArea_X,0x48390+i);
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,partBase-0x40+i,p.x[i]);put(MemArea_Y,partY-0x40+i,p.y[i]);}
  for(unsigned i=0;i<pc::Expanded::wordCount;++i)put(MemArea_X,expandedBase+i,ex.at(i));
  for(unsigned v=0;v<55;++v)for(unsigned i=0;i<50;++i){put(MemArea_X,physical+50*v+i,rows.rows[v].x[i]);put(MemArea_Y,physical+50*v+i,rows.rows[v].y[i]);}
  put(MemArea_X,0x49236,55);put(MemArea_X,0x484b5,rg.rate484B5);put(MemArea_X,0x481aa,0);put(MemArea_X,0x4923a,rg.key4923A);put(MemArea_X,0x53eb7,rg.tempoHi53EB7);put(MemArea_X,0x53eb8,rg.tempoLo53EB8);put(MemArea_Y,0x481a6,0);put(MemArea_Y,0x4847a,rows.interpolationY4847A);
  put(MemArea_X,0x55fe4,0);put(MemArea_X,0x481a9,0);put(MemArea_X,0xb4f,0);put(MemArea_X,5,0);put(MemArea_Y,5,0);put(MemArea_X,4,0);put(MemArea_Y,4,0);
  for(unsigned i=0;i<20;++i)put(MemArea_X,0x481ab+i,0);
  for(unsigned i=0;i<8;++i){put(MemArea_X,0xb12+i,rg.shared[i].coefficient);put(MemArea_Y,0xb12+i,rg.shared[i].target);}
  for(unsigned tick=0;tick<32;++tick) {
   const auto setx=[&](int offset,mw::Word value){p.x[unsigned(offset+0x40)]=value;put(MemArea_X,partBase+unsigned(offset),value);};
   const auto sety=[&](int offset,mw::Word value){p.y[unsigned(offset+0x40)]=value;put(MemArea_Y,partY+unsigned(offset),value);};
   setx(0xb2,tick%17?1:0);sety(0xb2,1);setx(0xca,tick%17?1:0);setx(0xcb,tick%17?1:0);
   constexpr std::array<unsigned,6> entries{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
   for(unsigned i=0;i<6;++i)setx(entries[i],i<2?int(resources.sources[19+(scenario+i)%21].callback):0);
   if(tick==0||tick==16)for(unsigned i=0;i<20;++i) {
    unsigned ordinal=destinations[(scenario+7*i+tick)%55];
    if(ordinal==146||ordinal==147||ordinal==149)ordinal=67;
    const auto* wave=lc::receiver(ordinal);int q=0x400000;
    if(wave&&wave->law==1)q=std::array<int,4>{{0,0x20000,0x50000,0xa0000}}[scenario%4];
    else if(wave&&wave->law==6)q=0x400000;
    else if(wave&&wave->law==8)q=0x7f0000;
    else q=std::array<int,5>{{0x200001,0x300123,0x400000,0x500001,0x7fffff}}[(scenario+i)%5];
    sety(0xc1+int(i),int(3*i));setx(0xc1+int(i),i%4==0?0:0x10000);
    setx(0xd5+int(3*i),int(metadata->binding(ordinal)->descriptor));
    virion::ti2::MatrixTarget target(q);setx(0xd6+int(3*i),target.high());setx(0xd7+int(3*i),mw::wrap(int(target.low())));
   }
   const auto noise=word();put(MemArea_X,0x4c000,noise);
   so::ClockInputs clock;clock.service.source=virion::ti2::lfo_words::SourceContext{noise};
   const auto shift=(scenario+tick)%8;put(MemArea_Y,0x4856b,int(shift));
   auto output=receiver.serviceSources(0,shift,waveResources,p,ex,mg,in,resources,&clock);
   if(!output){std::cerr<<"source native reject scenario="<<scenario<<" tick="<<tick<<'\n';return 2;}
   reset();if(!run(0x5648d)){std::cerr<<"source original timeout scenario="<<scenario<<" tick="<<tick<<'\n';return 3;}
   const auto compare=[&](const char* label,int actual,int expected,unsigned at){++sourceCompared;if(actual==expected)return true;std::cerr<<"source FAIL scenario="<<scenario<<" tick="<<tick<<" label="<<label<<" at="<<at<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
   for(unsigned i=0;i<7;++i)if(!compare("Y7..D",get(MemArea_Y,7+i),output->words[i],i))return 1;
   for(unsigned i=0;i<pc::PartSnapshot::count;++i)if(!compare("partX",get(MemArea_X,partBase-0x40+i),p.x[i],i)||!compare("partY",get(MemArea_Y,partY-0x40+i),p.y[i],i))return 1;
   for(unsigned i=0;i<pc::Expanded::wordCount;++i)if(!compare("expanded",get(MemArea_X,expandedBase+i),ex.at(i),i))return 1;
   for(unsigned v=0;v<55;++v)for(unsigned i=0;i<50;++i)if(!compare("physicalX",get(MemArea_X,physical+50*v+i),receiver.physical().rows[v].x[i],v*50+i)||!compare("physicalY",get(MemArea_Y,physical+50*v+i),receiver.physical().rows[v].y[i],v*50+i))return 1;
   if(!compare("scratch",get(MemArea_Y,0x4847a),receiver.physical().interpolationY4847A,0)||!compare("notification",get(MemArea_X,0x481aa),receiver.globals().notification481AA,0)||!compare("revision",get(MemArea_X,0x55fe4),mg.revision55FE4,0))return 1;
   for(unsigned i=0;i<8;++i)if(!compare("sharedX",get(MemArea_X,0xb12+i),receiver.globals().shared[i].coefficient,i)||!compare("sharedY",get(MemArea_Y,0xb12+i),receiver.globals().shared[i].target,i))return 1;
   const auto state=ms::readSources(receiver.physical().rows[0]);
   for(unsigned bank=0;bank<4;++bank)if(state.envelopes[bank].envelope.stage==0xb16)++retargets;
   for(auto lane:state.lfos)if(lane.phaseHistory==0)++phaseClears;
   if(tick%17==0)++sourceOnly;++sourceVisits;
  }
 }
 std::cout<<"PASS source_owner_visits="<<sourceVisits<<" source_only_nulls="<<sourceOnly<<" current_shared_retargets="<<retargets<<" current_phase_clears="<<phaseClears<<" compared_words="<<sourceCompared<<" max_word_error=0\n";
 std::cout<<"PASS matrix_visits="<<visits<<" compared_words="<<compared<<" independent_visits=16384 continued_visits=16384 families=3"<<" max_word_error=0 seed=610061\n";
}
