#include "virion/ti2_canonical_primary_source.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <map>
#include <random>
using namespace dsp56k;namespace c=virion::ti2::canonical_primary;namespace p=virion::ti2::primary_word;namespace classic_detail=virion::ti2::classic_detail;using Space=virion::ti2::wave_cache::Space;
int main(int argc,char**argv){try{
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned a,at,v;while(f>>std::hex>>a>>at>>v)memory.set(EMemArea(a),at,v);if(!f.eof())return 2;}
 const auto put=[&](EMemArea a,unsigned at,int value){if(a==MemArea_P)dsp.memWriteP(at,unsigned(value)&0xffffffu);else memory.set(a,at,unsigned(value)&0xffffffu);};
 const auto get=[&](EMemArea a,unsigned at){return int(dsp_lab::sign_extend(memory.get(a,at),24));};
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value&0xffffffu));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto read=[&](c::Area area,unsigned at)->std::optional<c::Word>{if(at>0xbffff)return {};return get(area==c::Area::x?MemArea_X:area==c::Area::y?MemArea_Y:MemArea_P,at);};
 const auto key=[](c::Area a,unsigned at){return *virion::ti2::canonical_memory::Owner::key(a,at);};
 std::mt19937 random(980430);std::uint64_t checks=0,scenarios=0,words=0,atlasPositive=0,pitchPositive=0;const auto word=[&](){return int(dsp_lab::sign_extend(random()&0xffffffu,24));};
 const std::array<unsigned,14> patchSites{{0x472,0x478,0x48c,0x4c3,0x4da,0x498,0x481,0x4cf,0x4ec,0x507,0x508,0x4f7,0x4f82c,0x4f864}};
 const auto call=[&](unsigned entry){dsp.memWriteP(0x1ef0,0xbf080);dsp.memWriteP(0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<200000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");};
 for(unsigned test=0;test<2048;++test){
  const bool split=(test&512)!=0;const bool alternate=!split&&(test&256);
  const unsigned exponent=6+test%4,frames=1u<<exponent,physical=0x50+(test%55)*0x32,wave=test%64;
  for(unsigned i=0;i<50;++i){put(MemArea_X,physical+i,word());put(MemArea_Y,physical+i,word());}
  for(unsigned i=0;i<12;++i){put(MemArea_X,0xb1c+i,word());put(MemArea_Y,0xb1c+i,word());}
  const auto center=get(MemArea_Y,0x40002+2*wave)-0x820,scale=get(MemArea_Y,0x40003+2*wave);
  put(MemArea_X,0xb20,center+0x400820);put(MemArea_Y,0xb1f,scale);
  const auto center2=get(MemArea_Y,0x40002+2*((wave+17)%64))-0x820,scale2=get(MemArea_Y,0x40003+2*((wave+17)%64));
  put(MemArea_X,0xb23,center2+0x400820);put(MemArea_Y,0xb22,scale2);
  for(unsigned i=0;i<28;++i)put(MemArea_Y,0x46a45+i,0);
  put(MemArea_Y,0x46a45,0x20000+random()%0x80000);put(MemArea_Y,0x46a46,0x20000+random()%0x80000);
  const auto modulation=word();put(MemArea_Y,0x46a47,modulation);put(MemArea_Y,0x46a48,p::Word(dsp_lab::sign_extend(unsigned(-std::int64_t(modulation))&0xffffffu,24)));
  put(MemArea_Y,0x46a49,word());put(MemArea_Y,0x46a4a,word());put(MemArea_Y,0x46a4f,test%5?0:1);put(MemArea_Y,0x46a53,word());put(MemArea_Y,0x46a54,word());put(MemArea_Y,0x46a5a,0);put(MemArea_Y,0x46a5b,word());
  const bool coupled=test%3!=0,saw=test&4,secondSpectral=test&8,sync=test&16;
  put(MemArea_Y,0x46a50,saw?0x54a:0x559);put(MemArea_Y,0x46a51,secondSpectral?0x584:0x564);put(MemArea_Y,0x46a52,coupled?1:0);put(MemArea_Y,0x46a4d,sync?1:0);
  put(MemArea_Y,0x46a5c,64);put(MemArea_Y,0x46a5d,1);put(MemArea_Y,0x46a5e,0);put(MemArea_Y,0x46a5f,word());put(MemArea_Y,0x46a60,word());
  put(MemArea_X,0xb1a,word());put(MemArea_X,0xb1b,word());put(MemArea_Y,0xb1a,word());put(MemArea_Y,0xb1b,word());put(MemArea_Y,0xe,word());put(MemArea_Y,0x55fd9,frames);put(MemArea_Y,0x55fda,exponent);put(MemArea_Y,0x16,1);put(MemArea_X,2,physical);
  if(test%11==0&&!coupled){put(MemArea_Y,physical+0x23,0);put(MemArea_X,0xb1f,0);put(MemArea_Y,0x46a53,test&1?1:-1);}
  for(unsigned i=0;i<frames;++i)put(MemArea_Y,0xc00+i,word());
  p::Visit visit{frames,exponent,0xc00,1,alternate?virion::ti2::quality_owner::OscillatorCode::alternate:virion::ti2::quality_owner::OscillatorCode::ordinary};visit.partTargetYD=test%3==0?0:test%3==1?-1:1;visit.couplingMode=std::array<int,4>{{0x685,0x6a0,0x6aa,0x6bc}}[(test/32)%4];visit.ringModulation=test&64;visit.splitSources=split;
  put(MemArea_Y,0x46a4b,test%7?0:0x10000);put(MemArea_Y,0x46a4c,visit.couplingMode==0x6bc?0x4b400:0);for(unsigned i=0;i<frames;++i)put(MemArea_X,0x4c000+i,word());
  // Actual upstream mode/shape/ring initialization establishes this P430
  // component's code epoch; it is not a native full-program bootstrap.
  wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
  wr(Reg_R4,0x70000);put(MemArea_Y,0x7000d,visit.partTargetYD);dsp.setPC(0x88c);unsigned prefix=0;while(unsigned(dsp.getPC().var)!=0x891&&prefix++<1000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x891)throw std::runtime_error("prefix");
  dsp.writeReg(Reg_A,TReg56(std::uint64_t(std::int64_t(get(MemArea_Y,0x46a4b))*0x1000000)&0xffffffffffffffu));dsp.writeReg(Reg_B,TReg56(std::uint64_t(std::int64_t(get(MemArea_Y,0x46a4d))*0x1000000)&0xffffffffffffffu));call(unsigned(visit.couplingMode));call(visit.ringModulation?0x707:0x70c);
  call(split?0x61d:alternate?0x4f8f4:0x4f90d);if(!split){dsp.memWriteP(0x471,memory.get(MemArea_P,0x62a));dsp.memWriteP(0x4a0,memory.get(MemArea_P,0x62c));}put(MemArea_X,0x48167,word());
  for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),random()&0x1ffffu);wr(EReg(Reg_N0+i),random()&0xffffu);wr(EReg(Reg_M0+i),test&128?0x12ffff:0xffffff);}
  wr(Reg_R0,physical);wr(Reg_R6,0xc00);wr(Reg_N0,0x17);wr(Reg_M6,frames-1);if(alternate)wr(Reg_N6,std::array<unsigned,5>{{0,1,2,4,0xfffffe}}[(test/64)%5]);wr(Reg_Y1,unsigned(word()));wr(Reg_Y0,unsigned(word()));wr(Reg_X0,unsigned(word()));wr(Reg_X1,unsigned(word()));
  c::Registers entry;for(unsigned i=0;i<8;++i){entry.r[i]=reg(EReg(Reg_R0+i));entry.n[i]=reg(EReg(Reg_N0+i));entry.m[i]=reg(EReg(Reg_M0+i));}entry.x0=get(MemArea_X,0);entry.x0=int(dsp_lab::sign_extend(reg(Reg_X0),24));entry.x1=int(dsp_lab::sign_extend(reg(Reg_X1),24));entry.y0=int(dsp_lab::sign_extend(reg(Reg_Y0),24));entry.y1=int(dsp_lab::sign_extend(reg(Reg_Y1),24));TReg56 wide;dsp.readReg(Reg_A,wide);entry.a=classic_detail::wrap(std::int64_t(wide.var));dsp.readReg(Reg_B,wide);entry.b=classic_detail::wrap(std::int64_t(wide.var));
  std::map<unsigned,int> expected;
  const auto observe=[&](c::Area area,unsigned at){expected[key(area,at)]=*read(area,at);};
  for(unsigned i=0;i<50;++i){observe(c::Area::x,physical+i);observe(c::Area::y,physical+i);}for(unsigned i=0;i<12;++i){observe(c::Area::x,0xb1c+i);observe(c::Area::y,0xb1c+i);}for(unsigned i=0;i<28;++i)observe(c::Area::y,0x46a45+i);for(unsigned i=0;i<frames;++i){observe(c::Area::y,0xc00+i);if(split)observe(c::Area::x,0xc00+i);}observe(c::Area::y,0xe);for(auto at:patchSites)observe(c::Area::p,at);
  std::map<unsigned,int> sampled;
  const bool atlasMutation=test&1;
  const auto traced=[&](c::Area area,unsigned at)->std::optional<c::Word>{const auto value=read(area,at);if(value&&((atlasMutation&&area==c::Area::x&&at>=0x40082&&at<0x469da)||(!atlasMutation&&area==c::Area::y&&at>=0x469e0&&at<0x46a45)))sampled[at]=*value;return value;};
  dsp_lab::runtime::FixedWriteJournal<c::Word,unsigned,65536> baseline;c::Result beforeMutation;const auto baselineStatus=c::process(visit,entry,traced,baseline,beforeMutation);if(baselineStatus!=c::Status::applied)throw std::runtime_error("mutation baseline test="+std::to_string(test)+" status="+std::to_string(unsigned(baselineStatus)));
  std::optional<std::pair<unsigned,int>> changed;
  if(!sampled.empty()){auto chosen=sampled.begin();std::advance(chosen,test%sampled.size());changed=*chosen;const auto altered=int(dsp_lab::sign_extend((unsigned(chosen->second)^0x100000u)&0xffffffu,24));put(atlasMutation?MemArea_X:MemArea_Y,chosen->first,altered);}
  dsp_lab::runtime::FixedWriteJournal<c::Word,unsigned,65536> journal;c::Result native;const auto status=c::process(visit,entry,read,journal,native);if(status!=c::Status::applied){std::cerr<<"native test="<<test<<" status="<<unsigned(status)<<" stores="<<journal.size()<<'\n';return 1;}
  dsp_lab::runtime::FixedWriteJournal<c::Word,unsigned,65536> wordJournal;c::WordResult wordResult;
  const auto wordStatus=c::processWords(visit,c::WordContext{entry.m,entry.n[6]},read,wordJournal,wordResult);
  if(wordStatus!=c::Status::applied||wordJournal.size()!=journal.size()||wordResult.frames!=native.frames||wordResult.silent!=native.silent)throw std::runtime_error("word interface status/extent");
  for(unsigned i=0;i<journal.size();++i){++checks;const auto& e=*journal.at(i);const auto& w=*wordJournal.at(i);
   if(e.address!=w.address||e.value!=w.value)throw std::runtime_error("word interface ordered-store mismatch test="+std::to_string(test));}
  bool outputChanged=false;for(unsigned i=0;i<frames;++i)if(baseline.latest(key(c::Area::y,0xc00+i))!=journal.latest(key(c::Area::y,0xc00+i)))outputChanged=true;
  if(outputChanged){if(atlasMutation)++atlasPositive;else ++pitchPositive;}
  for(std::size_t i=0;i<journal.size();++i){const auto e=*journal.at(i);expected[e.address]=e.value;}
  call(0x430);
  for(auto e:expected){const auto at=e.first&0xffffffu;const auto area=e.first>>24;const auto actual=get(area==2?MemArea_P:area==1?MemArea_Y:MemArea_X,at);++checks;if(actual!=e.second){std::cerr<<"memory test="<<test<<" at="<<std::hex<<e.first<<" native="<<e.second<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<8;++i){const std::array<unsigned,3> predicted{{native.registers.r[i],native.registers.n[i],native.registers.m[i]}};const std::array<unsigned,3> actual{{reg(EReg(Reg_R0+i)),reg(EReg(Reg_N0+i)),reg(EReg(Reg_M0+i))}};for(unsigned kind=0;kind<3;++kind){++checks;if(actual[kind]!=predicted[kind]){std::cerr<<"register test="<<test<<" kind="<<kind<<" index="<<i<<" native="<<std::hex<<predicted[kind]<<" original="<<actual[kind]<<'\n';return 1;}}}
  const std::array<int,4> small{{native.registers.x0,native.registers.x1,native.registers.y0,native.registers.y1}};const std::array<EReg,4> ids{{Reg_X0,Reg_X1,Reg_Y0,Reg_Y1}};for(unsigned i=0;i<4;++i){++checks;const auto actual=int(dsp_lab::sign_extend(reg(ids[i]),24));if(actual!=small[i]){std::cerr<<"datareg test="<<test<<" index="<<i<<" native="<<std::hex<<small[i]<<" original="<<actual<<'\n';return 1;}}
  for(unsigned i=0;i<2;++i){dsp.readReg(i?Reg_B:Reg_A,wide);const auto actual=classic_detail::wrap(std::int64_t(wide.var)),predicted=i?native.registers.b:native.registers.a;++checks;if(actual!=predicted){std::cerr<<"accumulator test="<<test<<" index="<<i<<" native="<<std::hex<<predicted<<" original="<<actual<<'\n';return 1;}}
  if(changed)put(atlasMutation?MemArea_X:MemArea_Y,changed->first,changed->second);
  ++scenarios;words+=frames;
 }
 if(!atlasPositive||!pitchPositive)throw std::runtime_error("missing live-resource positive control");
 std::cout<<"PASS canonical ordinary/alternateP430 primary source: live atlas/tables/physical/code scratch, source profiles, actual registers scenarios="<<scenarios<<" output_words="<<words<<" exact_checks="<<checks<<" live_atlas_positive="<<atlasPositive<<" live_pitch_positive="<<pitchPositive<<" max_error=0\n";
 }catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
