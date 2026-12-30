#include "virion/ti2_canonical_control_receivers.hpp"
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
 constexpr unsigned partBase=0xc40,partY=partBase,physical=0x50,expandedBase=0x45c80;
 std::uint64_t compared=0;unsigned visits=0;
 const auto run=[&](unsigned entry){put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);
  unsigned steps=0;while(dsp.getPC().var!=0x20002&&steps++<200000)dsp.execInterpreter();return dsp.getPC().var==0x20002;};
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R1,partBase);wr(Reg_R4,partY);put(MemArea_X,0,partBase);put(MemArea_Y,0,partY);put(MemArea_X,2,physical);put(MemArea_Y,2,expandedBase);};
 const auto check=[&](const char* what,int actual,int expected,unsigned test,unsigned index){++compared;if(actual==expected)return true;
  std::cerr<<"FAIL "<<what<<" test="<<test<<" index="<<index<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
 for(unsigned test=0;test<64;++test){
  constexpr unsigned actualPart=0x72040,actualPartY=actualPart+0x169;
  const unsigned count=test&1?55:29;
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,actualPart-0x40+i,0);put(MemArea_Y,actualPartY-0x40+i,0);}
  for(unsigned i=0;i<111;++i)put(MemArea_Y,0x4696c+i,lfo->exponential[i]);
  for(unsigned row=0;row<110;++row){put(MemArea_X,0x7c+50*row,row==56||row==57?actualPart:0x75040);put(MemArea_X,0x7e +50*row,0x500000+int(test)*31);}
  put(MemArea_X,0x49236,count);put(MemArea_X,0x484b5,0x3e8000);put(MemArea_X,0x4923a,0);
  put(MemArea_X,actualPart+0x17,0x600000);put(MemArea_Y,actualPartY+0x17,0x200000);
  put(MemArea_Y,actualPartY-9,0x400000);put(MemArea_Y,actualPartY+0x22,0);
  put(MemArea_X,actualPart-0x25,0x300000);put(MemArea_Y,actualPartY-0x26,0);put(MemArea_Y,actualPartY-0x25,0);
  put(MemArea_Y,actualPartY-0x24,0);put(MemArea_Y,actualPartY-0x23,0x280000);
  put(MemArea_X,0x55fe4,0);put(MemArea_Y,0x4847a,0);
  const int firstWord=std::array<int,4>{{0,0x400000,0x7f0000,0x7fffff}}[(test/2)%4];
  const unsigned nextOrdinal=test&8?73:67;
  const int nextWord=nextOrdinal==73?0:std::array<int,4>{{75,79,83,87}}[(test/16)%4]*65536;
  using Space=virion::ti2::wave_cache::Space;
  std::map<unsigned,int> before;
  const auto read=[&](Space area,unsigned address)->std::optional<int>{const auto key=virion::ti2::wave_cache::key(area,address);const auto found=before.find(key);if(found!=before.end())return found->second;const auto value=get(area==Space::x?MemArea_X:MemArea_Y,address);before.emplace(key,value);return value;};
  dsp_lab::runtime::FixedWriteJournal<int,unsigned,8192> writes;
  if(!canonical.dispatch({93,*metadata->binding(93),firstWord},actualPart,0,read,writes)||
     !canonical.dispatch({nextOrdinal,*metadata->binding(nextOrdinal),nextWord},actualPart,0,read,writes)){std::cerr<<"joined native reject "<<test<<'\n';return 2;}
  const auto call=[&](unsigned ordinal,int q){
   reset();wr(Reg_R1,actualPart);wr(Reg_R4,actualPartY);const auto binding=*metadata->binding(ordinal);
   wr(Reg_R0,binding.callback);wr(Reg_R2,binding.descriptor-1);wr(Reg_Y0,unsigned(q));dsp.writeReg(Reg_A,TReg56(std::uint64_t(unsigned(q))<<24));return run(binding.callback);
  };
  if(!call(93,firstWord)||!call(nextOrdinal,nextWord))return 3;
  for(const auto& entry:before){const auto key=entry.first;const auto staged=writes.latest(key);if(!check("case93-then-live-control",get(key&0x1000000?MemArea_Y:MemArea_X,key&0xffffff),staged?*staged:entry.second,test,key))return 1;}
  if(firstWord==0x400000&&nextOrdinal==73){
   if(get(MemArea_Y,0x469b5)==lfo->exponential[0x469b5-0x4696c]||get(MemArea_X,actualPart-0x22)!=get(MemArea_Y,0x469b5)){std::cerr<<"missing discriminating mutable basis "<<test<<'\n';return 1;}
  }
  ++visits;
 }
 std::cout<<"PASS case93_then_live_lookup_visits="<<visits<<" supported_callbacks="<<destinationCount<<" original_catalog_entries=128 compared_words="<<compared<<" max_word_error=0 seed=610061\n";
}
