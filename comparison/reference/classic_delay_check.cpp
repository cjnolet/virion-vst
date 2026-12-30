#include "virion/ti2_classic_delay.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;namespace c=virion::ti2::classic_delay;
int main(int argc,char** argv){
 if(argc!=4)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,at,v;while(seed>>std::hex>>area>>at>>v)memory.set(EMemArea(area),at,v);if(!seed.eof())return 2;
 const auto put=[&](EMemArea area,unsigned at,c::I v){memory.set(area,at,unsigned(v)&0xffffffu);};const auto get=[&](EMemArea area,unsigned at){return c::raw(memory.get(area,at));};const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v&0xffffffu));};
 const auto run=[&](unsigned entry,unsigned stop=0){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);memory.set(MemArea_P,0x20000,0x0bf080);memory.set(MemArea_P,0x20001,entry);dsp.setPC(0x20000);unsigned steps=0;while(dsp.getPC().var!=0x20002&&(!stop||unsigned(dsp.getPC().var)!=stop)&&steps++<10000)dsp.execInterpreter();return dsp.getPC().var==0x20002||(stop&&unsigned(dsp.getPC().var)==stop);};

 unsigned addressing=0;std::mt19937 addressRng(680069);
 for(unsigned test=0;test<131072;++test){
  const auto length=std::array<unsigned,6>{{2,3,7,16382,32766,32768}}[test%6];unsigned mask=1;while(mask+1<length)mask=(mask<<1)|1;
  const unsigned address=test%17?addressRng()&0xffffffu:std::array<unsigned,6>{{0,1,0x7ffd,0x7ffe,0xfffffe,0xffffff}}[(test/17)%6];
  const int displacement=test%11?c::raw(addressRng()):std::array<int,9>{{0,1,-1,32766,-32766,32768,-32768,8388607,-8388608}}[(test/11)%9];
  for(unsigned add=0;add<2;++add){
   wr(Reg_R5,address);wr(Reg_N5,unsigned(displacement));put(MemArea_P,0x1ff20,0x05f425);put(MemArea_P,0x1ff21,length-1);put(MemArea_P,0x1ff22,add?0x204d00:0x204500);put(MemArea_P,0x1ff23,0xc);
   const auto expected=dsp_lab::runtime::advanceCircularAddress24(address,displacement,{length,mask},add?dsp_lab::runtime::AddressDirection::add:dsp_lab::runtime::AddressDirection::subtract);if(!expected||!run(0x1ff20))return 2;
   TReg24 actual;dsp.readReg(Reg_R5,actual);if(unsigned(actual.var)!=*expected){std::cerr<<"AGU "<<test<<" address="<<address<<" n="<<displacement<<" length="<<length<<" expected="<<*expected<<" actual="<<actual.var<<'\n';return 1;}++addressing;
  }
 }
 std::mt19937 rng(680068);auto word=[&](){return c::raw(rng());};auto ring=std::make_unique<c::Ring>();unsigned compared=0;

 unsigned rampWords=0;std::mt19937 rampRng(680070);const auto rampWord=[&](){return c::raw(rampRng());};
 for(unsigned test=0;test<65536;++test){
  c::ChannelHistory h{rampWord(),rampRng()&0xffffffu,0,0};const auto time=c::wrap((c::I(rampWord())*c::unit+int(rampRng()&0xffffffu))*127);const auto phase=rampWord(),depth=rampWord(),clock=rampWord();const bool initialize=test%3==0;
  put(MemArea_Y,0x106f,initialize);put(MemArea_Y,0xb48,clock);wr(Reg_R4,0x1000);wr(Reg_R2,0xb48);wr(Reg_X1,unsigned(h.delayHigh));wr(Reg_X0,h.delayLow);wr(Reg_Y1,unsigned(phase));wr(Reg_Y0,unsigned(depth));wr(Reg_A1,unsigned(c::raw(c::rt::detail::floorShiftI64<24>(time))));wr(Reg_A0,unsigned(time)&0xffffffu);dsp.writeReg(Reg_A2,TReg8(unsigned(std::uint64_t(time)>>48)&0xffu));
  const auto expected=c::ramp(h,time,phase,depth,clock,initialize);if(!run(0x50d9f,0x50db2))return 2;
  TReg24 hi,lo;TReg8 ext;dsp.readReg(Reg_B1,hi);dsp.readReg(Reg_B0,lo);dsp.readReg(Reg_B2,ext);const auto actual=dsp_lab::sign_extend((std::uint64_t(ext.var&0xffu)<<48)|(std::uint64_t(unsigned(hi.var))<<24)|unsigned(lo.var),56);
  if(actual!=expected.phase||get(MemArea_X,0xb48)!=expected.step){std::cerr<<"ramp B2 "<<test<<" actual="<<actual<<" expected="<<expected.phase<<" actualStep="<<get(MemArea_X,0xb48)<<" expectedStep="<<expected.step<<" time="<<time<<" phase="<<phase<<" depth="<<depth<<" clock="<<clock<<'\n';return 1;}rampWords+=2;
 }
 for(unsigned n=0;n<1024;++n){
  ring->cursor=rng()%c::Ring::count;for(unsigned i=0;i<c::Ring::count;++i){ring->words[i]=word();put(MemArea_Y,0x80000+i,ring->words[i]);}
  const int time=int(rng()&0x7fffff),phase=int(rng()&0x7fffff),depth=int(rng()%unsigned(std::max(1,time/5))),clock=1024,feedback=word();const bool initialize=n%3==0;
  c::ChannelHistory h{int(1000+rng()%30000),rng()&0xffffffu,word(),word()};const c::Coefficients coeff{word(),word(),word()};std::array<int,64> mono{},dest{};
  put(MemArea_X,0x1f01,0x74000);put(MemArea_X,1,0x1000);put(MemArea_Y,1,0x1000);put(MemArea_Y,0x1064,0x80000+ring->cursor);put(MemArea_Y,0x106f,initialize);
  put(MemArea_Y,0xb48,clock);put(MemArea_Y,0xb49,feedback);put(MemArea_Y,0xb30,coeff.b0);put(MemArea_Y,0xb31,coeff.b1);put(MemArea_Y,0xb32,coeff.feedback);put(MemArea_X,0x10,h.input);put(MemArea_X,0x11,h.output);
  for(unsigned i=0;i<64;++i){mono[i]=word();dest[i]=word();put(MemArea_X,0xc00+i,mono[i]);put(MemArea_X,0x74000+i,dest[i]);}
  wr(Reg_R1,0x10);wr(Reg_R2,0xb48);wr(Reg_R4,0x1000);wr(Reg_R6,0x74000);wr(Reg_X1,unsigned(h.delayHigh));wr(Reg_X0,h.delayLow);wr(Reg_Y0,unsigned(depth));wr(Reg_Y1,unsigned(phase));wr(Reg_A1,unsigned(time));wr(Reg_A0,0);dsp.writeReg(Reg_A2,TReg8(time<0?0xff:0));wr(Reg_M5,0x7ffd);
  // run() resets modifiers; set M5 after the reset by an original setup shim.
  memory.set(MemArea_P,0x1ff00,0x05f425);memory.set(MemArea_P,0x1ff01,0x7ffd);memory.set(MemArea_P,0x1ff02,0x0af080);memory.set(MemArea_P,0x1ff03,0x50d9f);
  if(!c::channel(*ring,h,c::I(time)*c::unit,phase,depth,clock,feedback,coeff,initialize,mono,dest)||!run(0x1ff00)){std::cerr<<"channel rejected n="<<n<<" time="<<time<<" phase="<<phase<<" depth="<<depth<<"\n";return 2;}
  for(unsigned i=0;i<64;++i)if(get(MemArea_X,0x74000+i)!=dest[i]){std::cerr<<"audio n="<<n<<" i="<<i<<" actual="<<get(MemArea_X,0x74000+i)<<" expected="<<dest[i]<<'\n';return 1;}
  for(unsigned i=0;i<c::Ring::count;++i)if(get(MemArea_Y,0x80000+i)!=ring->words[i]){std::cerr<<"ring n="<<n<<" i="<<i<<'\n';return 1;}
  TReg24 hi,lo;dsp.readReg(Reg_B1,hi);dsp.readReg(Reg_B0,lo);if(c::raw(hi.var)!=h.delayHigh||unsigned(lo.var)!=h.delayLow||get(MemArea_X,0x10)!=h.input||get(MemArea_X,0x11)!=h.output){std::cerr<<"history "<<n<<'\n';return 1;}compared+=c::Ring::count+68;
 }

 virion::ti2::lfo_words::Resources resources;std::ifstream lf(argv[2]);if(!virion::ti2::lfo_words::loadResources(lf,resources))return 2;
 auto graph=std::make_unique<c::Graph>(),scratch=std::make_unique<c::Graph>();c::State state;unsigned graphWords=0,missingMemoryControls=0,firstMissingVector=0,firstMissingAddress=0,neighborReads=0,replayedStores=0;std::vector<int> aperture(0x10000),replay(0x10000);
 const auto loadState=[&](const c::State& s){
  for(auto p:std::array<std::pair<unsigned,int>,16>{{{0x63,s.wetX63},{0x64,s.modeX64},{0x65,s.timeX65},{0x66,s.targetX66},{0x67,s.history[0].delayHigh},{0x68,s.history[1].delayHigh},{0x69,s.depthX69},{0x6a,s.syncX6A},{0x6b,s.leftX6B},{0x6c,s.history[0].input},{0x6d,s.history[0].output},{0x6e,s.history[1].input},{0x6f,s.history[1].output},{0x60,s.oscillator.rate},{0x61,int(s.oscillator.waveform)},{0x5d,s.phase.rateBasis}}})put(MemArea_X,0x1000+p.first,p.second);
  for(auto p:std::array<std::pair<unsigned,int>,15>{{{0x63,s.dryY63},{0x65,s.maximumY65},{0x66,s.currentY66},{0x67,int(s.history[0].delayLow)},{0x68,int(s.history[1].delayLow)},{0x69,s.depthY69},{0x6a,s.feedbackY6A},{0x6b,s.rightY6B},{0x6c,s.filter.b0},{0x6d,s.filter.b1},{0x6e,s.filter.feedback},{0x6f,s.stampY6F},{0x60,s.oscillator.contour},{0x61,int(s.oscillator.flags)},{0x62,s.oscillator.offset}}})put(MemArea_Y,0x1000+p.first,p.second);
  put(MemArea_Y,0x105d,s.phase.unusedY0);put(MemArea_X,0x105e,s.phase.phase);put(MemArea_Y,0x105e,s.phase.phaseHistory);put(MemArea_X,0x105f,s.phase.waveHistory);put(MemArea_Y,0x105f,s.phase.randomHistory);
 };


 std::ifstream cr(argv[3],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(cr)),{});const auto control=c::Resources::parse(bytes.data(),bytes.size());if(!control)return 2;
 unsigned controlWords=0;
 const auto setA=[&](int q){wr(Reg_A1,unsigned(q));wr(Reg_A0,0);dsp.writeReg(Reg_A2,TReg8(q<0?0xff:0));};
 for(unsigned test=0;test<98303;++test){
  const int q=test<128?int(test*65536):test>=32768?int(0x7f0001+test-32768):int(rng()&0x7fffff);state={};state.modeX64=0x10000;state.timeX65=0x400000;state.maximumY65=0x7f0000;state.targetX66=0x400000;state.currentY66=0x400000;state.stampY6F=0;
  c::Context context{1,0x400000,0,0,0,1024,0,4,{}};
  for(unsigned op=0;op<5;++op){
   loadState(state);wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);wr(Reg_Y0,unsigned(q));setA(q);unsigned entry=0;
   if(op==0){if(!c::mix(state,*control,q))return 2;put(MemArea_P,0x1ff10,0x0d01bd);put(MemArea_P,0x1ff11,0x0af080);put(MemArea_P,0x1ff12,0x50de5);entry=0x1ff10;}
   if(op==1){if(!c::feedback(state,q))return 2;entry=0x50ea4;}
   if(op==2){if(!c::depth(state,q))return 2;entry=0x50e9c;}
   if(op==3){const auto rate=word()/8;put(MemArea_X,0x484b7,rate);if(!c::color(state,*control,q,rate))return 2;entry=0x50ecb;}
   if(op==4){put(MemArea_X,0x484b6,0x200000);put(MemArea_X,0x1f75,0);put(MemArea_X,0x46d93,0);put(MemArea_X,0x46d94,0);if(!c::time(state,q,0x200000,context))return 2;entry=0x50e6c;}
   if(!run(entry))return 2;
   const std::array<int,10> expected{{state.wetX63,state.dryY63,state.timeX65,state.targetX66,state.currentY66,state.depthX69,state.depthY69,state.feedbackY6A,state.filter.b0,state.filter.b1}};
   const std::array<int,10> actual{{get(MemArea_X,0x1063),get(MemArea_Y,0x1063),get(MemArea_X,0x1065),get(MemArea_X,0x1066),get(MemArea_Y,0x1066),get(MemArea_X,0x1069),get(MemArea_Y,0x1069),get(MemArea_Y,0x106a),get(MemArea_Y,0x106c),get(MemArea_Y,0x106d)}};
   for(unsigned i=0;i<expected.size();++i){if(expected[i]!=actual[i]){std::cerr<<"control test="<<test<<" op="<<op<<" field="<<i<<" expected="<<expected[i]<<" actual="<<actual[i]<<'\n';return 1;}++controlWords;}
   if(state.filter.feedback!=get(MemArea_Y,0x106e))return 1;++controlWords;
  }
 }


 unsigned timeWords=0;
 for(unsigned test=0;test<32768;++test){
  state={};state.timeX65=word();state.maximumY65=int(rng()&0x7fffff);state.currentY66=word();state.depthX69=int(rng()&0x7fffff);state.leftX6B=test%3?word()/32:0;state.syncX6A=word()/32;state.stampY6F=test%2?0:0x1000;
  c::Context context{1,0x400000,word(),word(),word(),1024,0,4,{}};loadState(state);put(MemArea_X,0x1f75,context.tempo1F75);put(MemArea_X,0x46d93,context.initial46D93);put(MemArea_X,0x46d94,context.event46D94);wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);
  if(!c::updateTime(state,context)||!run(0x50e47))return 2;
  if(state.targetX66!=get(MemArea_X,0x1066)||state.currentY66!=get(MemArea_Y,0x1066)||state.depthY69!=get(MemArea_Y,0x1069)||state.stampY6F!=get(MemArea_Y,0x106f)){std::cerr<<"sync time "<<test<<'\n';return 1;}timeWords+=4;
  const auto actualClock=word();if(!c::clock(state,actualClock,0x1000))return 2;setA(actualClock);wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);if(!run(0x50e42)||state.syncX6A!=get(MemArea_X,0x106a)||state.stampY6F!=get(MemArea_Y,0x106f))return 1;timeWords+=2;
 }
 unsigned modeWords=0,lfoControlWords=0;std::array<int,6> waves{};for(unsigned i=0;i<6;++i)waves[i]=get(MemArea_Y,0x46992+i);
 for(unsigned test=0;test<32768;++test){
  const int q=test<128?int(test*65536):int(rng()&0x7fffff);state={};state.modeX64=test%2?0:0x10000;state.maximumY65=0x7f0000;state.rightY6B=word();state.leftX6B=word();loadState(state);put(MemArea_Y,0xb4e,0);wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);setA(q);int release=0;
  const auto status=c::mode(state,*control,q,release);if(!run(0x50e06,0x50e2e))return 2;
  if(status==c::Status::unsupportedReverb){if(dsp.getPC().var!=0x50e2e)return 1;}
  else{if(status!=c::Status::applied||state.modeX64!=get(MemArea_X,0x1064)||state.leftX6B!=get(MemArea_X,0x106b)||state.rightY6B!=get(MemArea_Y,0x106b)||state.maximumY65!=get(MemArea_Y,0x1065)||release!=get(MemArea_Y,0xb4e)){std::cerr<<"mode "<<test<<'\n';return 1;}modeWords+=5;}
  state={};state.oscillator.flags=0;loadState(state);int notification=0;const auto rate=0x400000;put(MemArea_X,0x484b5,rate);put(MemArea_X,0x481aa,notification);wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);wr(Reg_N1,0x87);wr(Reg_N4,0x87);wr(Reg_Y0,unsigned(q));
  if(!c::lfoRateFromY0(state,resources,q,rate,notification)||!run(0x4f669))return 2;
  if(state.oscillator.rate!=get(MemArea_X,0x1060)||state.rateRawX62!=get(MemArea_X,0x1062)||notification!=get(MemArea_X,0x481aa)){std::cerr<<"lfo rate "<<test<<'\n';return 1;}lfoControlWords+=3;
  state.oscillator.flags=unsigned(test%8)<<16;loadState(state);wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);wr(Reg_N1,0x87);wr(Reg_N4,0x87);wr(Reg_Y0,unsigned(q));
  if(!c::lfoWaveFromY0(state,q,waves)||!run(0x4f687))return 2;
  if(state.oscillator.waveform!=unsigned(get(MemArea_X,0x1061))||state.oscillator.flags!=unsigned(get(MemArea_Y,0x1061))){std::cerr<<"lfo wave "<<test<<'\n';return 1;}lfoControlWords+=2;
 }
 unsigned lfoWords=0;
 for(unsigned n=0;n<65536;++n){
  state={};state.oscillator={int(rng()%0x40000),std::array<unsigned,7>{{0x334,0x4f525,0x4f4eb,0x4f51a,0x4f549,0x4f55c,0x4f579}}[n%7],word(),int(rng()&0x7fffff),0,0};if(state.oscillator.waveform==0x4f579)state.oscillator.flags=n%64;state.oscillator.flags|=((n/7)%8)<<16;
  if(n%9==0)state.oscillator.contour=std::array<int,5>{{0,1,0x400000,0x400001,0x7fffff}}[(n/9)%5];
  state.phase={word(),0,word(),word(),word(),word()};loadState(state);virion::ti2::lfo_words::SourceContext noise{word()};put(MemArea_X,0x4c000,noise.noise4C000);put(MemArea_Y,0x4856b,n%8);
  wr(Reg_R1,0x1060);wr(Reg_R4,0x1060);wr(Reg_R0,0x105d);wr(Reg_R5,0x105d);
  auto expected=virion::ti2::lfo_words::service(state.phase,state.oscillator,n%8,&resources,&noise);if(!expected||!run(0x312))return 2;
  TReg24 high,low;TReg8 extension;dsp.readReg(Reg_A1,high);dsp.readReg(Reg_A0,low);dsp.readReg(Reg_A2,extension);const auto full=dsp_lab::sign_extend((std::uint64_t(extension.var&0xffu)<<48)|(std::uint64_t(unsigned(high.var))<<24)|unsigned(low.var),56);
  if(!expected->bipolarAccumulator||full!=*expected->bipolarAccumulator){std::cerr<<"full LFO n="<<n<<" wave="<<std::hex<<state.oscillator.waveform<<std::dec<<" actual="<<full<<" expected="<<(expected->bipolarAccumulator?*expected->bipolarAccumulator:0)<<'\n';return 1;}++lfoWords;
 }
 for(unsigned n=0;n<2048;++n){
  if(n%64==0){
   for(unsigned i=0;i<aperture.size();++i){aperture[i]=word();put(MemArea_Y,0x78000+i,aperture[i]);}
   ring->cursor=rng()%c::Ring::count;for(unsigned i=0;i<c::Ring::count;++i){ring->words[i]=word();put(MemArea_Y,0x80000+i,ring->words[i]);}
   state={};state.wetX63=word();state.dryY63=n%128?0x7fffff:0x400001;state.modeX64=1;state.timeX65=int(0x100000+rng()%0x600000);state.maximumY65=0x7f0000;state.depthX69=0x3f0000;state.rightY6B=word();state.feedbackY6A=word();state.filter={word()/2,word()/2,word()/2};state.stampY6F=1;
   state.oscillator={int(rng()%0x40000),std::array<unsigned,7>{{0x334,0x4f525,0x4f4eb,0x4f51a,0x4f549,0x4f55c,0x4f579}}[(n/64)%7],word(),int(rng()&0x7fffff),0,0};if(state.oscillator.waveform==0x4f579)state.oscillator.flags=n/64%64;
   for(unsigned i=0;i<c::Ring::count;++i)aperture[0x8000+i]=ring->words[i];
   state.phase={0x80000,0,word(),0,word(),word()};loadState(state);if(!graph->restore(*ring,0x80000,state))return 2;
  }
  c::Context context{1,0x400000,0,0,0,1024,0,4,virion::ti2::lfo_words::SourceContext{word()}};
  context.memory=c::Memory{aperture.data(),0x78000,aperture.size()};
  put(MemArea_X,0x46d91,context.enabled46D91);put(MemArea_X,0x484b5,context.rate484B5);put(MemArea_X,0x1f75,context.tempo1F75);put(MemArea_X,0x46d93,context.initial46D93);put(MemArea_X,0x46d94,context.event46D94);put(MemArea_X,0x1f48,context.activity1F48);put(MemArea_Y,0xb48,context.rampYB48);put(MemArea_Y,0x4856b,context.lfoShift4856B);put(MemArea_X,0x4c000,context.noise->noise4C000);
  put(MemArea_X,0x1f00,0x72000);put(MemArea_X,0x1f01,0x74000);put(MemArea_Y,0x1064,0x80000+graph->ring().cursor);
  c::Stereo audio{};for(unsigned i=0;i<64;++i)for(unsigned ch=0;ch<2;++ch){audio[ch][i]=word();put(MemArea_X,0x72000+ch*0x2000+i,audio[ch][i]);}
  wr(Reg_R1,0x1000);wr(Reg_R4,0x1000);
  replay=aperture;
  auto nullMemory=context;nullMemory.memory.reset();auto negative=audio;
  const auto withoutMemory=graph->process(*scratch,resources,nullMemory,negative);if(withoutMemory==c::Status::missingMemory){if(!missingMemoryControls){firstMissingVector=n;firstMissingAddress=scratch->neighborWrites().missingAddress.value_or(0);}++missingMemoryControls;}
  const auto status=graph->process(*scratch,resources,context,audio);if(status!=c::Status::applied||!run(0x50c93)){std::cerr<<"graph rejected "<<n<<" status="<<int(status)<<'\n';return 1;}
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<64;++i)if(audio[ch][i]!=get(MemArea_X,0x72000+ch*0x2000+i)){std::cerr<<"graph audio n="<<n<<" ch="<<ch<<" i="<<i<<" expected="<<audio[ch][i]<<" actual="<<get(MemArea_X,0x72000+ch*0x2000+i)<<'\n';return 1;}
  const auto& stores=scratch->allWrites();if(stores.size()!=128)return 1;
  for(std::size_t i=0;i<stores.size();++i){const auto* e=stores.at(i);if(e->address<0x78000||e->address>=0x88000)return 1;replay[e->address-0x78000]=e->value;++replayedStores;}
  neighborReads+=scratch->neighborWrites().reads;scratch->commitMemory();if(replay!=aperture){std::cerr<<"all-store replay "<<n<<'\n';return 1;}
  for(unsigned i=0;i<aperture.size();++i)if(aperture[i]!=get(MemArea_Y,0x78000+i)){std::cerr<<"aperture "<<n<<" i="<<i<<'\n';return 1;}
  for(unsigned i=0;i<c::Ring::count;++i)if(scratch->ring().words[i]!=get(MemArea_Y,0x80000+i)){std::cerr<<"graph ring n="<<n<<" i="<<i<<'\n';return 1;}
  const auto& s=scratch->state();
  const std::array<int,12> expected{{s.targetX66,s.currentY66,s.depthY69,s.stampY6F,s.history[0].delayHigh,int(s.history[0].delayLow),s.history[1].delayHigh,int(s.history[1].delayLow),s.history[0].input,s.history[0].output,s.history[1].input,s.history[1].output}};
  const std::array<int,12> actual{{get(MemArea_X,0x1066),get(MemArea_Y,0x1066),get(MemArea_Y,0x1069),get(MemArea_Y,0x106f),get(MemArea_X,0x1067),int(memory.get(MemArea_Y,0x1067)),get(MemArea_X,0x1068),int(memory.get(MemArea_Y,0x1068)),get(MemArea_X,0x106c),get(MemArea_X,0x106d),get(MemArea_X,0x106e),get(MemArea_X,0x106f)}};
  for(unsigned i=0;i<expected.size();++i)if(expected[i]!=actual[i]){std::cerr<<"graph state n="<<n<<" i="<<i<<" expected="<<expected[i]<<" actual="<<actual[i]<<'\n';return 1;}
  if(0x80000+scratch->ring().cursor!=unsigned(memory.get(MemArea_Y,0x1064))||context.activity1F48!=get(MemArea_X,0x1f48))return 1;
  graph.swap(scratch);graphWords+=c::Ring::count+141;
 }
 std::cout<<"PASS channel words="<<compared<<" graphWords="<<graphWords<<" lfoAccumulators="<<lfoWords<<" addressing="<<addressing<<" namedMissingMemoryControls="<<missingMemoryControls<<" controlWords="<<controlWords<<" firstMissingVector="<<firstMissingVector<<" firstMissingAddress="<<firstMissingAddress<<" neighborReads="<<neighborReads<<" modeWords="<<modeWords<<" lfoControlWords="<<lfoControlWords<<" timeWords="<<timeWords<<" replayedStores="<<replayedStores<<" rampWords="<<rampWords<<" maxError=0\n";
}
