#include "virion/ti2_matrix_primary_receivers.hpp"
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
static std::vector<std::uint8_t> bytes(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char**argv){
 if(argc!=5&&argc!=6)return 2;
 std::vector<std::array<int,32>> live;
 if(argc==6){std::ifstream f(argv[5]);unsigned count=0;if(!(f>>count)||!count||count>1024)return 2;live.resize(count);for(auto& row:live)for(auto& value:row)if(!(f>>value)||!mw::word(value))return 2;f>>std::ws;if(!f.eof())return 2;}
 auto data=bytes(argv[3]);auto primary=pr::Resources::parse(data.data(),data.size());data=bytes(argv[4]);auto metadata=virion::ti2_control_receivers::Metadata::parse(data.data(),data.size());if(!primary||!metadata)return 2;
 mw::Resources resources;
 {std::ifstream f(argv[2],std::ios::binary);std::array<std::uint8_t,mw::Resources::byteSize>b{};f.read(reinterpret_cast<char*>(b.data()),b.size());auto r=mw::Resources::parse(b.data(),b.size());if(!r)return 2;resources=*r;}
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,address,value;while(f>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,std::int64_t v){memory.set(area,at,unsigned(v)&0xffffff);};
 const auto get=[&](EMemArea area,unsigned at){return mw::wrap(mw::Word(memory.get(area,at)));};
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value));};
 constexpr unsigned partBase=0x72040,partY=partBase+0x169,physical=0x50,expandedBase=0x45c80;
 std::mt19937 rng(590059);const auto word=[&](){return mw::Word(rng()&0xffffff)-8388608;};
 std::uint64_t compared=0;unsigned visits=0;
 pc::PartSnapshot retainedPart;pc::Expanded retainedExpanded;mw::Globals retainedGlobals;mp::Physical retainedPhysical;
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
  mw::SourceWords current{};for(auto&v:current)v=word();
  mw::Inputs input{word(),word(),word(),{}};
  if(test<3072)input.noteX2E=int((test/12)%128)*65536+int(test%12);
  const auto random=word(),bend=word();
  input.negativeNoteWaveX48390.emplace();for(unsigned i=0;i<16;++i)(*input.negativeNoteWaveX48390)[i]=get(MemArea_X,0x48390+i);
  const auto setx=[&](int offset,mw::Word v){part.x[unsigned(offset+0x40)]=v;};
  const auto sety=[&](int offset,mw::Word v){part.y[unsigned(offset+0x40)]=v;};
  setx(0xb2,test%7?1:0);sety(0xb2,test%3?1:0);setx(0xca,test&1);setx(0xcb,(test>>1)&1);
  constexpr std::array<unsigned,6> offsets{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
  for(unsigned i=0;i<6;++i)setx(offsets[i],test%11==i?0:mw::Word(resources.sources[19+(test+i)%21].callback));
  for(unsigned i=0;i<20;++i){
   sety(0xc1+int(i),mw::Word(3*(test%2?rng()%20:i)));
   setx(0xd5+int(3*i),int(metadata->binding(pr::receivers[(test+i)%12].ordinal)->descriptor));
  }
  // Explicit authored/fractional receiver boundaries at null source depth.
  // Later cases retain the independent full-depth aliased-target cohort.
  if(test<3072)for(unsigned i=0;i<20;++i) {
   const auto ordinal=pr::receivers[test%12].ordinal;
   const int q=test<1536?int(test/12)*65536:std::array<int,10>{{0,1,0xffff,0x400000,0x400001,0x408000,0x7f0000,0x7f0001,0x7ffffe,0x7fffff}}[(test/12)%10];
   setx(0xc1+int(i),0);setx(0xd5+int(3*i),int(metadata->binding(ordinal)->descriptor));
   virion::ti2::MatrixTarget target(q);setx(0xd6+int(3*i),target.high());setx(0xd7+int(3*i),mw::wrap(int(target.low())));
  }
  if(!live.empty())for(unsigned i=0;i<16;++i){
   (*input.negativeNoteWaveX48390)[i]=live[test%live.size()][i];resources.noteWave[i]=live[test%live.size()][16+i];
   put(MemArea_X,0x48390+i,(*input.negativeNoteWaveX48390)[i]);
  }
  physicalRows.rows[0].x[0x2f]=*input.velocityX2F;physicalRows.rows[0].y[0x2f]=*input.releaseVelocityY2F;physicalRows.rows[0].x[0x2e]=*input.noteX2E;
  for(unsigned i=0;i<55;++i)for(unsigned j=0;j<50;++j){put(MemArea_X,0x50+0x32*i+j,physicalRows.rows[i].x[j]);put(MemArea_Y,0x50+0x32*i+j,physicalRows.rows[i].y[j]);}
  put(MemArea_X,0x49236,physicalRows.count);put(MemArea_Y,0x4847a,physicalRows.interpolationY4847A);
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
  mp::Receiver receiver;if(!receiver.initialize(*primary,*metadata,physicalRows))return 2;
  if(mw::service(part,expanded,globals,current,input,resources,receiver)!=mw::Status::applied)return 2;
  if(!run(0xc79)||!run(0x37b)){std::cerr<<"timeout "<<test<<'\n';return 3;}
  for(unsigned i=0;i<pc::PartSnapshot::count;++i)if(!check("partX",get(MemArea_X,partBase-0x40+i),part.x[i],test,i)||!check("partY",get(MemArea_Y,partY-0x40+i),part.y[i],test,i))return 1;
  for(unsigned i=0;i<pc::Expanded::wordCount;++i)if(!check("expanded",get(MemArea_X,expandedBase+i),expanded.cells[i],test,i))return 1;
  for(unsigned i=0;i<7;++i)if(!check("sources",get(MemArea_Y,7+i),current[i],test,i))return 1;
  if(!check("revision",get(MemArea_X,0x55fe4),globals.revision55FE4,test,0)||!check("active",get(MemArea_X,0x481a9),globals.activeSource481A9,test,0)||!check("old",get(MemArea_X,0xb4f),globals.oldSourceXB4F,test,0)||!check("input",get(MemArea_X,5),globals.inputX5,test,0)||!check("masked",get(MemArea_Y,5),globals.maskedY5,test,0)||!check("savedX4",get(MemArea_X,4),globals.savedPartX4,test,0)||!check("savedY4",get(MemArea_Y,4),globals.savedPartY4,test,0))return 1;
  for(unsigned i=0;i<20;++i)if(!check("mark",get(MemArea_X,0x481ab+i),globals.notificationMarks[i],test,i))return 1;
  if(!check("interpolation",get(MemArea_Y,0x4847a),receiver.physical().interpolationY4847A,test,0))return 1;
  for(unsigned i=0;i<55;++i)for(unsigned j=0;j<50;++j)if(!check("physicalX",get(MemArea_X,0x50+0x32*i+j),receiver.physical().rows[i].x[j],test,i*50+j)||!check("physicalY",get(MemArea_Y,0x50+0x32*i+j),receiver.physical().rows[i].y[j],test,i*50+j))return 1;
  retainedPart=part;retainedExpanded=expanded;retainedGlobals=globals;retainedPhysical=receiver.physical();++visits;
 }
 std::cout<<"PASS matrix_visits="<<visits<<" compared_words="<<compared<<" independent_visits=16384 continued_visits=16384 live_contexts="<<live.size()<<" max_word_error=0 seed=590059\n";
}
