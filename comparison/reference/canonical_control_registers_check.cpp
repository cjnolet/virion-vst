#include "virion/ti2_canonical_control_registers.hpp"
#include <map>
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
 if(argc!=9)return 2;
 virion::ti2::lfo_words::Resources waveResources;
 {std::ifstream f(argv[7]);if(!virion::ti2::lfo_words::loadResources(f,waveResources))return 2;}
 auto data=bytes(argv[3]);auto primary=pr::Resources::parse(data.data(),data.size());
 data=bytes(argv[4]);auto metadata=virion::ti2_control_receivers::Metadata::parse(data.data(),data.size());
 data=bytes(argv[5]);auto lfo=lc::Resources::parse(data.data(),data.size());
 data=bytes(argv[6]);auto envelope=pc::Resources::parse(data.data(),data.size());
 if(!primary||!metadata||!lfo||!envelope)return 2;
 ms::Resources receiverResources{*primary,*lfo,*envelope};
 data=bytes(argv[8]);auto noise=virion::ti2::noise_color::Resources::parse(data.data(),data.size());if(!noise)return 2;
 virion::ti2::canonical_control::Receiver canonical;if(!canonical.initialize({receiverResources,*noise},*metadata))return 2;
 std::array<unsigned,512> destinations{};unsigned destinationCount=0;
 for(unsigned i=0;i<512;++i)if(canonical.supports(i))destinations[destinationCount++]=i;
 mw::Resources resources;
 {std::ifstream f(argv[2],std::ios::binary);std::array<std::uint8_t,mw::Resources::byteSize>b{};f.read(reinterpret_cast<char*>(b.data()),b.size());auto r=mw::Resources::parse(b.data(),b.size());if(!r)return 2;resources=*r;}
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,address,value;while(f>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,std::int64_t v){memory.set(area,at,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea area,unsigned at){return mw::wrap(mw::Word(memory.get(area,at)));};
 for(unsigned destination=1;destination<128;++destination){const auto address=memory.get(MemArea_Y,0x48213+destination);if(address<0x47b51||!canonical.supports((address-0x47b51)/2)){std::cerr<<"missing catalog destination="<<destination<<'\n';return 2;}}
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value));};
 unsigned partBase=0x72040,partY=partBase+0x169;constexpr unsigned physical=0x50,expandedBase=0x45c80;
 std::mt19937 rng(610061);const auto word=[&](){return mw::Word(rng()&0xffffff)-8388608;};
 std::uint64_t compared=0;unsigned visits=0;
 pc::PartSnapshot retainedPart;pc::Expanded retainedExpanded;mw::Globals retainedGlobals;mp::Physical retainedPhysical;ms::Globals retainedReceiverGlobals;
 const auto run=[&](unsigned entry){put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);
  unsigned steps=0;while(dsp.getPC().var!=0x20002&&steps++<200000)dsp.execInterpreter();return dsp.getPC().var==0x20002;};
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,partBase);wr(Reg_R4,partY);put(MemArea_X,0,partBase);put(MemArea_Y,0,partY);put(MemArea_X,2,physical);put(MemArea_Y,2,expandedBase);};
 const auto check=[&](const char* what,int actual,int expected,unsigned test,unsigned index){++compared;if(actual==expected)return true;
  std::cerr<<"FAIL "<<what<<" test="<<test<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
 for(unsigned test=0;test<6144;++test){
  partBase=std::array<unsigned,3>{{0xc40,0x10000,0x72040}}[test%3];partY=partBase+(partBase>=0x4000?0x169:0);
  pc::PartSnapshot part;part.originalR1=partBase;for(auto&v:part.x)v=word();for(auto&v:part.y)v=word();
  pc::Expanded expanded;for(auto&v:expanded.cells)v=word();
  mw::Globals globals;globals.amountSourceXB50=word();globals.revision55FE4=word();globals.activeSource481A9=word();globals.oldSourceXB4F=word();globals.inputX5=word();globals.maskedY5=word();globals.savedPartX4=word();globals.savedPartY4=word();for(auto&v:globals.notificationMarks)v=word();
  if(test>=4096&&test%64){part=retainedPart;expanded=retainedExpanded;globals=retainedGlobals;}
  mp::Physical physicalRows;physicalRows.count=1+test%55;physicalRows.interpolationY4847A=word();
  for(unsigned i=0;i<55;++i){for(unsigned j=0;j<50;++j){physicalRows.rows[i].x[j]=word();physicalRows.rows[i].y[j]=word();}physicalRows.rows[i].x[0x2c]=i%3?int(partBase):0x75040;}
  if(test>=4096&&test%64)physicalRows=retainedPhysical;
  part.x[0x40+0xc]=mw::Word(rng()&0x7fffffu);
  part.x[0x40-8]=0x400000;
  for(unsigned lane=0;lane<3;++lane) {
   const auto at=0x40-0x27+8*lane;
   part.x[at+2]=mw::Word(rng()&0x7fffffu);part.y[at+3]=0;part.y[at+4]=mw::Word(rng()%0x200000);
  }
  if(test<4096)for(unsigned lane=0;lane<3;++lane)
   part.y[unsigned(-0x26+int(8*lane)+0x40)]=mw::wrap(int((1u<<((test/55)%24))|0x55aau));
  ms::Globals receiverGlobals;receiverGlobals.rate484B5=test&1?0x4406f7:0x3e8000;
  receiverGlobals.notification481AA=word();receiverGlobals.key4923A=0x20000;
  receiverGlobals.tempoHi53EB7=mw::Word(rng()&0x7fffffu);receiverGlobals.tempoLo53EB8=word();
  receiverGlobals.shared=envelope->shared;
  if(test>=4096&&test%64)receiverGlobals=retainedReceiverGlobals;

  mw::SourceWords current{};for(auto&v:current)v=word();
  mw::Inputs input{word(),word(),word(),{}};
  if(test<4096)input.noteX2E=int((test/12)%128)*65536+int(test%12);
  const auto random=word(),bend=word();
  input.negativeNoteWaveX48390.emplace();for(unsigned i=0;i<16;++i)(*input.negativeNoteWaveX48390)[i]=get(MemArea_X,0x48390+i);
  const auto setx=[&](int offset,mw::Word v){part.x[unsigned(offset+0x40)]=v;};
  const auto sety=[&](int offset,mw::Word v){part.y[unsigned(offset+0x40)]=v;};
  setx(0xb2,test%7?1:0);sety(0xb2,test%3?1:0);setx(0xca,test&1);setx(0xcb,(test>>1)&1);
  constexpr std::array<unsigned,6> offsets{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
  for(unsigned i=0;i<6;++i)setx(offsets[i],test%11==i?0:mw::Word(resources.sources[19+(test+i)%21].callback));
  for(unsigned i=0;i<20;++i){
   sety(0xc1+int(i),mw::Word(3*(test%2?rng()%20:i)));
   setx(0xd5+int(3*i),int(metadata->binding(destinations[(test+i)%destinationCount])->descriptor));
  }
  // Explicit authored/fractional receiver boundaries at null source depth.
  // Later cases retain the independent full-depth aliased-target cohort.
  if(test<4096)for(unsigned i=0;i<20;++i) {
   const auto ordinal=destinations[test%destinationCount];
   const int q=test<2048?int(test/55)*65536:std::array<int,10>{{0,1,0xffff,0x400000,0x400001,0x408000,0x7f0000,0x7f0001,0x7ffffe,0x7fffff}}[(test/55)%10];
   setx(0xc1+int(i),0);setx(0xd5+int(3*i),int(metadata->binding(ordinal)->descriptor));
   virion::ti2::MatrixTarget target(q);setx(0xd6+int(3*i),target.high());setx(0xd7+int(3*i),mw::wrap(int(target.low())));
  }
  part.y[0x40+0x70]=0x4847d;part.y[0x40+0x8b]=0x4847d;
  part.y[0x40+0x24]=0x4541c;
  part.x[0x40+0x126]=std::array<int,3>{{0,0x1f38,0x75040}}[(test/destinationCount)%3];
  put(MemArea_X,0x75042,0x123456);put(MemArea_X,0x75067,0x100);
  put(MemArea_X,0x1f3a,0x345678);put(MemArea_X,0x1f5f,0x200);
  put(MemArea_X,0x54133,test&2?0x75040:0x76040);put(MemArea_X,0x54132,0x76040);
  part.x[0x40+0x16]=int(rng()&0x7fffff);
  for(unsigned at:{0x28u,0x29u,0x2au})part.x[0x40+at]=int(rng()&0x7fffff);
  part.y[0x40+0x28]=int(rng()&0x7fffff);
  physicalRows.rows[0].x[0x2f]=*input.velocityX2F;physicalRows.rows[0].y[0x2f]=*input.releaseVelocityY2F;physicalRows.rows[0].x[0x2e]=*input.noteX2E;
  for(unsigned i=0;i<55;++i)for(unsigned j=0;j<50;++j){put(MemArea_X,0x50+0x32*i+j,physicalRows.rows[i].x[j]);put(MemArea_Y,0x50+0x32*i+j,physicalRows.rows[i].y[j]);}
  put(MemArea_X,0x49236,physicalRows.count);put(MemArea_Y,0x4847a,physicalRows.interpolationY4847A);
  put(MemArea_X,0x484b5,receiverGlobals.rate484B5);put(MemArea_X,0x481aa,receiverGlobals.notification481AA);
  put(MemArea_X,0x4923a,receiverGlobals.key4923A);put(MemArea_X,0x53eb7,receiverGlobals.tempoHi53EB7);put(MemArea_X,0x53eb8,receiverGlobals.tempoLo53EB8);
  put(MemArea_Y,0x481a6,0);
  for(unsigned i=0;i<8;++i){put(MemArea_X,0xb12+i,receiverGlobals.shared[i].coefficient);put(MemArea_Y,0xb12+i,receiverGlobals.shared[i].target);}
  const auto incomingOrdinal=destinations[test%destinationCount];const auto incomingBinding=*metadata->binding(incomingOrdinal);
  const int incomingWord=test<2048?int((test/destinationCount*37+test)%128)*65536:std::array<int,10>{{0,1,0xffff,0x400000,0x400001,0x408000,0x7f0000,0x7f0001,0x7ffffe,0x7fffff}}[(test/destinationCount)%10];
  constexpr std::array<unsigned,6> subscribed{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf}};
  const bool controller=incomingOrdinal==1||incomingOrdinal==2||incomingOrdinal==3||incomingOrdinal==4||incomingOrdinal==6||incomingOrdinal==8||incomingOrdinal==9||incomingOrdinal==11||(incomingOrdinal>=12&&incomingOrdinal<=16)||incomingOrdinal==65||incomingOrdinal==66;
  for(unsigned i=0;i<6;++i)setx(subscribed[i],controller&&test%3?int(incomingBinding.descriptor):0);
  for(unsigned i=0;i<20;++i){sety(0xd5+int(3*i),int(rng()&0x7fffffu));if(test%3==0)setx(0xd5+int(3*i),0x481c0);}
  if(test>=4096)for(unsigned i=0;i<20;++i){setx(0xd6+int(3*i),test&1?0x7fffff:-8388608);setx(0xd7+int(3*i),word());sety(0xd5+int(3*i),test&2?0:0x7fffff);}
  reset();
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,partBase-0x40+i,part.x[i]);put(MemArea_Y,partY-0x40+i,part.y[i]);}
  for(unsigned i=0;i<pc::Expanded::wordCount;++i)put(MemArea_X,expandedBase+i,expanded.cells[i]);
  for(unsigned i=0;i<7;++i)put(MemArea_Y,7+i,current[i]);
  put(MemArea_X,physical+0x2f,*input.velocityX2F);put(MemArea_Y,physical+0x2f,*input.releaseVelocityY2F);put(MemArea_X,physical+0x2e,*input.noteX2E);
  put(MemArea_X,expandedBase+0xe,random);expanded.at(0xe)=random;
  put(MemArea_Y,partY+0x9a,bend);sety(0x9a,bend);
  put(MemArea_X,0xb50,globals.amountSourceXB50);put(MemArea_X,0x55fe4,globals.revision55FE4);put(MemArea_X,0x481a9,globals.activeSource481A9);put(MemArea_X,0xb4f,globals.oldSourceXB4F);put(MemArea_X,5,globals.inputX5);put(MemArea_Y,5,globals.maskedY5);put(MemArea_X,4,globals.savedPartX4);put(MemArea_Y,4,globals.savedPartY4);
  for(unsigned i=0;i<20;++i)put(MemArea_X,0x481ab+i,globals.notificationMarks[i]);
  for(unsigned i=0;i<16;++i)put(MemArea_X,0x48490+i,resources.noteWave[i]);
  using Space=virion::ti2::wave_cache::Space;
  dsp_lab::runtime::FixedWriteJournal<int,unsigned,8192> writes;
  std::map<unsigned,int> before;
  const auto read=[&](Space area,unsigned address)->std::optional<int>{
   const auto key=virion::ti2::wave_cache::key(area,address);const auto found=before.find(key);
   if(found!=before.end())return found->second;
   const auto value=get(area==Space::x?MemArea_X:MemArea_Y,address);before.emplace(key,value);return value;
  };
  for(unsigned ordinal=0;ordinal<512;++ordinal){read(Space::x,0x47b51+2*ordinal);read(Space::x,0x47b52+2*ordinal);}
  read(Space::x,0x47b4d);read(Space::x,0x47b4e);read(Space::x,0x47b4f);read(Space::x,0x47b50);
  virion::ti2::canonical_control::CallbackRegisters returned{partBase,partY,0x65432,0x76543,mw::wrap(int(((test%256)<<16)|0xffff)),mw::wrap(int((((test/3)%256)<<16)|0xffff)),mw::wrap(int((((test/7)%256)<<16)|0xffff)),mw::wrap(int((((test/11)%256)<<16)|0xffff)),mw::wrap(int(std::array<unsigned,6>{{0xffffff,0,5,0x8007,0x10001,0x800001}}[test%6]))};
  wr(Reg_R3,0x65432);wr(Reg_R6,0x76543);wr(Reg_M0,unsigned(*returned.m0)&0xffffffu);wr(Reg_M1,unsigned(*returned.m1)&0xffffffu);wr(Reg_M4,unsigned(*returned.m4)&0xffffffu);wr(Reg_M5,unsigned(*returned.m5)&0xffffffu);wr(Reg_M6,unsigned(*returned.m6)&0xffffffu);
  if(!canonical.receive({incomingOrdinal,incomingBinding,incomingWord},returned,expandedBase,read,writes)){std::cerr<<"native reject test="<<test<<'\n';return 2;}
  const auto native=[&](Space area,unsigned address){const auto value=writes.latest(virion::ti2::wave_cache::key(area,address));return value?*value:*read(area,address);};
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){part.x[i]=native(Space::x,partBase-0x40+i);part.y[i]=native(Space::y,partY-0x40+i);}
  for(unsigned i=0;i<pc::Expanded::wordCount;++i)expanded.at(i)=native(Space::x,expandedBase+i);
  for(unsigned i=0;i<7;++i)current[i]=native(Space::y,7+i);
  for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i){physicalRows.rows[row].x[i]=native(Space::x,0x50+50*row+i);physicalRows.rows[row].y[i]=native(Space::y,0x50+50*row+i);}
  physicalRows.interpolationY4847A=native(Space::y,0x4847a);receiverGlobals.notification481AA=native(Space::x,0x481aa);
  for(unsigned i=0;i<8;++i)receiverGlobals.shared[i]={native(Space::x,0xb12+i),native(Space::y,0xb12+i)};
  globals.revision55FE4=native(Space::x,0x55fe4);globals.amountSourceXB50=native(Space::x,0xb50);
  globals.activeSource481A9=native(Space::x,0x481a9);globals.oldSourceXB4F=native(Space::x,0xb4f);
  globals.inputX5=native(Space::x,5);globals.maskedY5=native(Space::y,5);globals.savedPartX4=native(Space::x,4);globals.savedPartY4=native(Space::y,4);
  for(unsigned i=0;i<20;++i)globals.notificationMarks[i]=native(Space::x,0x481ab+i);
  ms::Receiver receiver;if(!receiver.initialize(receiverResources,*metadata,physicalRows,receiverGlobals))return 2;
  wr(Reg_R2,incomingBinding.descriptor);wr(Reg_Y0,unsigned(incomingWord));
  if(!run(0xcb4)){std::cerr<<"timeout "<<test<<'\n';return 3;}
  for(const auto& pair:std::array<std::pair<EReg,unsigned>,9>{{{Reg_R1,returned.r1},{Reg_R4,returned.r4},{Reg_R3,unsigned(*returned.r3)&0xffffffu},{Reg_R6,unsigned(*returned.r6)&0xffffffu},{Reg_M0,unsigned(*returned.m0)&0xffffffu},{Reg_M1,unsigned(*returned.m1)&0xffffffu},{Reg_M4,unsigned(*returned.m4)&0xffffffu},{Reg_M5,unsigned(*returned.m5)&0xffffffu},{Reg_M6,unsigned(*returned.m6)&0xffffffu}}}){TReg24 value;dsp.readReg(pair.first,value);if(!check("returned-register",int(value.var),int(pair.second),test,unsigned(pair.first))){std::cerr<<" ordinal="<<incomingOrdinal<<'\n';return 1;}}
  for(const auto& entry:before){const auto key=entry.first;const auto actual=get(key&0x1000000?MemArea_Y:MemArea_X,key&0xffffff);const auto staged=writes.latest(key);
   if(!check("canonical",actual,staged?*staged:entry.second,test,key)){std::cerr<<" ord="<<destinations[test%destinationCount]<<" flags55="<<part.readY(0x55)<<" rate="<<receiverGlobals.rate484B5<<" raw56="<<part.readX(0x56)<<'\n';for(const auto& row:before)if(row.first>=0x4696c&&row.first<0x469db)std::cerr<<std::hex<<row.first<<"="<<row.second<<std::dec<<' ';std::cerr<<'\n';return 1;}}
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


 std::cout<<"PASS canonical_matrix_visits="<<visits<<" supported_callbacks="<<destinationCount<<" original_catalog_entries=128 compared_words="<<compared<<" max_word_error=0 seed=610061\n";
}
