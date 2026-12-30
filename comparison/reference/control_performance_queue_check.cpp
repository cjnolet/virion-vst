#include "virion/ti2_control_smooth.hpp"
#include "virion/ti2_live_controls.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;namespace s=virion::ti2_control_smooth;
// Transport-boundary observer only: original callback transfer laws and matrix
// consumers have their own coherent canonical-bank oracle. This observer tests
// the actual public byte-ingress methods without replacing production DSP.
struct TransportObserver {
 static constexpr bool requiresExpanded=false;
 std::array<virion::ti2_control_receivers::Binding,2> bindings{};
 bool supports(unsigned)const noexcept{return false;}
 std::optional<virion::ti2_control_receivers::Binding> performanceBinding(unsigned descriptor)const noexcept {
  for(const auto& binding:bindings)if(binding.descriptor==descriptor)return binding;return {};
 }
 template<class Read,class Journal>bool receive(virion::ti2_control_receivers::ReceiverWord,unsigned,unsigned,const Read&,Journal&)const noexcept{return false;}
 template<class Read,class Journal>bool receiveDescriptor(unsigned descriptor,int value,unsigned,unsigned,const Read&,Journal& writes)const noexcept {
  return performanceBinding(descriptor)&&writes.stage(0x60020,value)&&writes.stage(0x60021,int(descriptor));
 }
};
int main(int argc,char**argv){
 if(argc!=2)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,address,value;while(f>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);if(!f.eof())return 2;}
 const auto put=[&](EMemArea area,unsigned at,std::int64_t value){memory.set(area,at,unsigned(value)&0xffffff);};
 const auto get=[&](EMemArea area,unsigned at){return std::int32_t(dsp_lab::sign_extend(memory.get(area,at),24));};
 const auto wr=[&](EReg r,unsigned value){dsp.writeReg(r,TReg24(value));};
 const auto reg=[&](EReg r){TReg24 value;dsp.readReg(r,value);return unsigned(value.var);};
 constexpr unsigned part=0x72040,partY=part+0x169;
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,part);wr(Reg_R4,partY);};
 const auto run=[&](unsigned entry,bool callback){if(callback)dsp.setPC(entry);else{put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);}
  for(unsigned steps=0;steps<200000;++steps){if(callback&&dsp.getPC().var==0xcb4)return true;if(!callback&&dsp.getPC().var==0x20002)return true;dsp.execInterpreter();}return false;};
 std::mt19937 rng(930093);std::uint64_t checks=0;unsigned receives=0,cancelled=0;
 const auto compare=[&](const s::Controller& model,unsigned scenario){
  for(unsigned index=0;index<16;++index){const auto& r=model.records()[index];const std::array<std::int32_t,7> words{{r.active,r.sequence,r.owner,r.receiver,r.current,r.target,r.increment}};
   for(unsigned field=0;field<7;++field){++checks;const auto actual=get(MemArea_X,0x49951+7*index+field);if(actual!=words[field]){std::cerr<<"FAIL record scenario="<<scenario<<" index="<<index<<" field="<<field<<" actual="<<actual<<" expected="<<words[field]<<'\n';return false;}}}
  return true;
 };
 for(unsigned mode=0;mode<=20;++mode){s::Controller model(part);model.setMode(mode);for(unsigned i=0;i<112;++i)put(MemArea_X,0x49951+i,0);
  put(MemArea_Y,0x481a1,0);put(MemArea_Y,0x481a5,0x10000);put(MemArea_X,part+0xb1,model.modeWord());put(MemArea_Y,partY+0xb1,0);put(MemArea_Y,partY-2,0);
  for(unsigned visit=0;visit<1024;++visit){const unsigned descriptor=visit&1?0x47b50:0x47b4e;
   auto target=std::int32_t(rng()&0xffffffu)-8388608;if(descriptor==0x47b4e)target=std::int32_t(rng()&0x7fffffu);
   if(visit%16==1)target=-8388608;if(visit%16==3)target=8388607;
   reset();wr(Reg_R2,descriptor-1);wr(Reg_Y0,unsigned(target));
   const auto expected=model.receivePerformanceDescriptor(descriptor,target,true);if(!expected)return 2;
   if(!run(0x51a10,true))return 3;
   ++checks;if(reg(Reg_R2)!=descriptor||std::int32_t(dsp_lab::sign_extend(reg(Reg_Y0),24))!=expected->value){std::cerr<<"FAIL dispatch mode="<<mode<<" visit="<<visit<<'\n';return 1;}
   if(!compare(model,mode*1024+visit))return 1;++receives;
  }
 }
 // Genuine P51ADD nested in the first callback must cancel later primary
 // records before P0C1C reaches them. The wrapper only supplies its arguments.
 for(unsigned scenario=0;scenario<256;++scenario){s::Controller model(part);model.setMode(1);put(MemArea_X,part+0xb1,model.modeWord());
  for(unsigned i=0;i<112;++i){model.adoptQueueStore(0x49951+i,0);put(MemArea_X,0x49951+i,0);}
  for(unsigned index=0;index<3;++index){const std::array<int,7> words{{0x49951+int(7*index),int(index+1),int(part),int(0x60000+2*index),0x100000,0x200000,0x10000}};
   for(unsigned j=0;j<7;++j){model.adoptQueueStore(0x49951+7*index+j,words[j]);put(MemArea_X,0x49951+7*index+j,words[j]);}}
  const unsigned target=scenario%3,clearOwner=scenario&4?part+0x3000:part;
  put(MemArea_X,0x60000,0x20040);put(MemArea_X,0x60002,0x20060);put(MemArea_X,0x60004,0x20060);
  // MOVE #owner,R1; MOVE #receiver,R2; JSR P51ADD; RTS.
  put(MemArea_P,0x20040,0x61f400);put(MemArea_P,0x20041,clearOwner);put(MemArea_P,0x20042,0x62f400);put(MemArea_P,0x20043,0x60000+2*target);
  put(MemArea_P,0x20044,0x0bf080);put(MemArea_P,0x20045,0x51add);put(MemArea_P,0x20046,0x00000c);put(MemArea_P,0x20060,0x00000c);
  put(MemArea_Y,0x481a3,0);put(MemArea_Y,0x4856b,scenario%9);
  unsigned calls=0;model.ordinaryTickOwned(scenario%9,0,[&](unsigned owner)->std::optional<int>{return owner==part?std::optional<int>{0x10000}:std::nullopt;},[&](unsigned,unsigned receiver,int){++calls;
   if(receiver==0x60000)for(unsigned index=0;index<16;++index){const auto record=model.records()[index];if(unsigned(record.owner)==clearOwner&&unsigned(record.receiver)==0x60000+2*target)
    for(unsigned j=0;j<7;++j)model.adoptQueueStore(0x49951+7*index+j,0);}});
  reset();wr(Reg_R5,0x49951);wr(Reg_N5,2);if(!run(0xc1c,false))return 3;
  if(!compare(model,scenario))return 1;if(calls<3)++cancelled;
 }
 // Exhaust the actual P519D9 MIDI pitch bytes and P519D6 pressure bytes.
 namespace cr=virion::ti2_control_receivers;namespace live=virion::ti2::live_controls;
 std::array<std::uint8_t,cr::Metadata::byteSize> metadataBytes{};
 const auto encoded=[&](unsigned n,unsigned value){for(unsigned i=0;i<4;++i)metadataBytes[4*n+i]=std::uint8_t(value>>(8*i));};
 for(unsigned i=0;i<8;++i)encoded(i,cr::Metadata::header[i]);
 for(unsigned ordinal=0;ordinal<512;++ordinal){const auto callback=memory.get(MemArea_X,0x47b52+2*ordinal);encoded(8+2*ordinal,callback);encoded(9+2*ordinal,memory.get(MemArea_P,callback)!=0);}
 const auto metadata=cr::Metadata::parse(metadataBytes.data(),metadataBytes.size());if(!metadata)return 2;
 TransportObserver observer;observer.bindings={cr::Binding{0x47b4e,memory.get(MemArea_X,0x47b4e),true},cr::Binding{0x47b50,memory.get(MemArea_X,0x47b50),true}};
 virion::VirusSingle carrier;carrier.parameters[153]=0;live::Owner<TransportObserver> transport;
 if(!transport.initialize(observer,*metadata,part,0,carrier))return 2;
 for(unsigned i=0;i<112;++i)put(MemArea_X,0x49951+i,0);put(MemArea_X,part+0xb1,0);put(MemArea_Y,partY+0xb1,0);put(MemArea_Y,0x481a1,0);
 const auto read=[&](virion::ti2::wave_cache::Space space,unsigned address)->std::optional<int>{return get(space==virion::ti2::wave_cache::Space::x?MemArea_X:MemArea_Y,address);};
 unsigned midiBend=0,midiPressure=0;live::Journal journal;
 for(unsigned msb=0;msb<128;++msb)for(unsigned lsb=0;lsb<128;++lsb){journal.clear();if(!transport.midiPitchBendBytes(lsb,msb,read,journal))return 2;
  const auto expected=journal.latest(0x60020);reset();dsp.writeReg(Reg_A,TReg56(std::uint64_t(msb)<<40));wr(Reg_Y1,lsb<<16);
  if(!run(0x519d9,true))return 3;++checks;if(!expected||std::int32_t(dsp_lab::sign_extend(reg(Reg_Y0),24))!=*expected||reg(Reg_R2)!=0x47b50){std::cerr<<"FAIL MIDI bend bytes="<<lsb<<','<<msb<<'\n';return 1;}++midiBend;
 }
 for(unsigned byte=0;byte<128;++byte){journal.clear();if(!transport.midiChannelPressureByte(byte,read,journal))return 2;
  const auto expected=journal.latest(0x60020);reset();wr(Reg_Y0,byte<<16);if(!run(0x519d6,true))return 3;
  ++checks;if(!expected||std::int32_t(dsp_lab::sign_extend(reg(Reg_Y0),24))!=*expected||reg(Reg_R2)!=0x47b4e)return 1;++midiPressure;
 }
 std::cout<<"PASS actual_MIDI_pitch_pairs="<<midiBend<<" pressure_bytes="<<midiPressure<<" no_ordinal_alias=1\n";
 std::cout<<"PASS signed_descriptor_receives="<<receives<<" nested_retirement_cases=256 future_cancellation_cases="<<cancelled<<" checks="<<checks<<" max_word_error=0 seed=930093\n";
}
