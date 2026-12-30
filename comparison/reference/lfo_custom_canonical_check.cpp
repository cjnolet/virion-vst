#include "virion/ti2_canonical_source_voice_init.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace c=virion::ti2::canonical_source_init;
namespace l=virion::ti2::lfo_words;
int main(int argc,char** argv) {
 if(argc!=2)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,address,value;
 while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 if(!seed.eof())return 2;
 const auto put=[&](EMemArea a,unsigned at,int v){memory.set(a,at,unsigned(v)&0xffffffu);};
 const auto read=[&](c::Space space,unsigned at)->std::optional<c::Word>{
  if(at>0xbffff)return {};
  return l::wrap(memory.get(space==c::Space::x?MemArea_X:MemArea_Y,at));
 };
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
 const auto accumulator=[&](EReg r){TReg56 v;dsp.readReg(r,v);return dsp_lab::sign_extend(v.var,56);};
 std::mt19937 random(980123);const auto word=[&](){return l::wrap(int(random()&0xffffffu));};
 unsigned beyondRecords=0,beyondAtlas=0;std::uint64_t checks=0;
 for(unsigned test=0;test<16384;++test) {
  const unsigned wave=std::array<unsigned,8>{{0,1,63,64,127,0x55aa,0x8000,0xffff}}[test%8];
  const int phase=word(),contour=test%7?int(random()&0x7fffffu):0,history=word();
  const auto target=std::array<unsigned,4>{{0x22000,0x42080,0x70000,0xbfe00}}[(test/8)%4];
  // Literal current descriptor words; fractional offsets and signed widths.
  const std::array<int,2> record{{int((std::int64_t(target)-0x40000)*16)+int(test%16),int(random()%4096)-2048}};
  if(!virion::ti2::wave_cache::word(record[0]))continue;
  put(MemArea_Y,0x40002+2*wave,record[0]);put(MemArea_Y,0x40003+2*wave,record[1]);
  constexpr std::int64_t unit=std::int64_t{1}<<24;
  const auto factor=contour?l::transfer(2*std::int64_t(contour)*unit):0x10000;
  const auto u=l::transfer(dsp_lab::runtime::detail::floorShiftI64<1>(std::int64_t(phase)*unit)+0x400000*unit);
  const auto warped=l::transfer(2*(2*std::int64_t(u)*factor-0x400000*unit));
  const auto coordinate=l::customCoordinate(record,warped);
  const auto at=dsp_lab::runtime::detail::floorShiftI64<24>(coordinate);
  if(at<0||at>=0xbffff)return 3;
  put(MemArea_X,unsigned(at),word());put(MemArea_X,unsigned(at)+1,word());
  // Pending writes must win over the original bank without mutating it.
  c::Journal writes;c::detail::IO<decltype(read)> io{read,writes};
  c::detail::LfoResources<decltype(io)> resources(io,0x71169);
  l::State state;state.phase=phase;l::Descriptor descriptor;descriptor.waveform=0x4f579;
  descriptor.contour=contour;descriptor.flags=wave;
  const auto result=l::dispatchWith(state,descriptor,phase,0,history,&resources);
  if(!result||!result->bipolarAccumulator||io.status!=c::Status::applied){
   std::cerr<<"native reject test="<<test<<" wave="<<wave<<" status="<<int(io.status)<<" sample="<<at<<" phase="<<phase<<" contour="<<contour<<'\n';return 4;
  }
  put(MemArea_Y,0x7116a,int(wave));put(MemArea_Y,0x60,word());
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);
  for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R0,0x70000);wr(Reg_R4,0x71169);wr(Reg_R5,0x60);wr(Reg_X1,unsigned(history)&0xffffffu);
  dsp.writeReg(Reg_A,TReg56(std::uint64_t(std::int64_t(phase)*unit)&0xffffffffffffffu));
  dsp.writeReg(Reg_B,TReg56(std::uint64_t(std::int64_t(contour)*unit)&0xffffffffffffffu));
  dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,0x4f579);dsp.setPC(0x1ef0);
  unsigned instructions=0;while(dsp.getPC().var!=0x1ef2&&instructions++<128)dsp.execInterpreter();
  const auto a=accumulator(Reg_A),b=accumulator(Reg_B);
  checks+=5;
  if(dsp.getPC().var!=0x1ef2||a!=*result->bipolarAccumulator||l::transfer(a)!=result->bipolar||
     l::transfer(b)!=result->unipolar||*read(c::Space::y,0x60)!=state.phaseHistory){
   std::cerr<<"mismatch test="<<test<<" wave="<<wave<<" native="<<*result->bipolarAccumulator<<" original="<<a<<'\n';return 1;
  }
  beyondRecords+=wave>=64;beyondAtlas+=at<0x40000||at+1>=0x453be;
 }
 std::cout<<"PASS canonical custom LFO exact_checks="<<checks<<" beyond_64_records="<<beyondRecords<<" outside_loader_atlas="<<beyondAtlas<<" max_error=0\n";
}
