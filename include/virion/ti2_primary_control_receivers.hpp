#pragma once
#include "ti2_part_control_owner.hpp"
#include <algorithm>

namespace virion::ti2::primary_receivers {
using Word=std::int32_t;using I=std::int64_t;
namespace pc=part_control;namespace rt=dsp_lab::runtime;
struct Receiver {unsigned ordinal,law,lane;std::uint32_t callback;};
inline constexpr std::array<Receiver,12> receivers{{
 {17,0,0,0x4fc50},{18,0,1,0x4fc5f},{19,1,0,0x4fd06},{20,2,0,0x4fbea},{21,3,0,0x4fc2c},
 {22,0,2,0x4fc53},{23,0,3,0x4fc62},{24,1,1,0x4fd21},{25,2,1,0x4fc0b},{26,4,0,0x4fb9b},{31,3,1,0x4fc33},{33,5,0,0x4fca2}
}};
inline const Receiver* receiver(unsigned ordinal)noexcept {for(const auto& r:receivers)if(r.ordinal==ordinal)return &r;return nullptr;}
// Authenticated private descriptor/curve data, not executable firmware. The
// final wave record is the literal boundary neighborhood read by the original.
struct Resources {
 std::array<std::array<Word,2>,65> waves{};
 std::array<Word,13> pitch{};std::array<Word,9> fine{};std::array<Word,33> amplitude{};
 std::array<Word,3> mixX{},mixY{};
 bool valid()const noexcept {
  for(const auto& row:waves)for(auto v:row)if(!pc::word(v))return false;
  for(auto v:pitch)if(!pc::word(v))return false;for(auto v:fine)if(!pc::word(v))return false;
  for(auto v:amplitude)if(!pc::word(v))return false;for(auto v:mixX)if(!pc::word(v))return false;for(auto v:mixY)if(!pc::word(v))return false;return true;
 }
 static constexpr unsigned count=130+13+9+33+6,byteSize=32+3*count;
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};constexpr dsp_lab::WordFormat h{4,32,dsp_lab::ByteOrder::little},w{3,24,dsp_lab::ByteOrder::little};
  constexpr std::array<unsigned,8> header{{0x52504356,1,65,13,9,33,3,0}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,h)!=header[i])return {};
  unsigned index=0;const auto get=[&](){return Word(dsp_lab::sign_extend(dsp_lab::read_unsigned_word(bytes+32,size-32,index++,w),24));};
  Resources r;for(auto& row:r.waves)for(auto& v:row)v=get();for(auto& v:r.pitch)v=get();for(auto& v:r.fine)v=get();for(auto& v:r.amplitude)v=get();for(auto& v:r.mixX)v=get();for(auto& v:r.mixY)v=get();return r;
 }
};
struct ResourceView {
 const Resources* resources=nullptr;
 std::optional<std::array<Word,2>> wave(unsigned index)const noexcept {
  if(!resources||index>=resources->waves.size())return {};return resources->waves[index];
 }
 std::optional<I> lookup(unsigned kind,I coordinate)const noexcept {
  if(!resources)return {};const auto index=rt::detail::floorShiftI64<24>(coordinate);
  const auto interpolate=[&](const auto& curve)->std::optional<I>{
   if(index<0||std::uint64_t(index)+1>=curve.size())return {};
   return rt::interpolateSigned24Accumulator(curve[unsigned(index)],curve[unsigned(index)+1],Word((std::uint64_t(coordinate)&0xffffffu)>>1));
  };
  if(kind==0)return interpolate(resources->pitch);if(kind==1)return interpolate(resources->fine);
  if(kind==2)return interpolate(resources->amplitude);return {};
 }
 std::optional<std::array<Word,4>> mix(unsigned selector)const noexcept {
  if(!resources||selector>=3)return {};return std::array<Word,4>{{resources->mixX[0],resources->mixY[0],resources->mixX[selector],resources->mixY[selector]}};
 }
};
// Executing-DSP scratch publication and physical scan count. These are actual
// original words; the receiver does not synthesize startup or graph clocks.
struct Globals {Word interpolationY4847A=0,revision55FE4=0;unsigned physicalCount=55;};
struct Voices {std::array<pc::PhysicalWorkingCopy*,55> physical{};std::array<std::uint32_t,55> part{};};
enum class Status {applied,missingResource,missingMetadata,receiverMismatch,unsupportedReceiver,invalidInput,missingVoiceState};
// Allocation-free dispatched receiver owner. q is the actual ordinary-SR0
// positive signed24 Q16 coordinate, not an authored byte or queued Smooth
// target. Setup accepts explicit private resources; visits atomically update
// the caller's canonical part and only the matching physical mix histories.
// No sample clock, constructor defaults, MIDI-to-Hz or gain law is inferred.
class Owner final {
public:
 bool initialize(const Resources& r)noexcept {if(!r.valid())return false;resources_=r;ready_=true;return true;}
 Status receive(unsigned ordinal,Word q,const ti2_control_receivers::Metadata& metadata,
                pc::PartSnapshot& part,Globals& global,Voices& voices,std::optional<Word> accumulatorWord={})const noexcept {
  return receiveWith(ordinal,q,metadata,part,global,voices,ResourceView{&resources_},accumulatorWord);
 }
 template<class View> Status receiveWith(unsigned ordinal,Word q,const ti2_control_receivers::Metadata& metadata,
                pc::PartSnapshot& part,Globals& global,Voices& voices,const View& resourceView,std::optional<Word> accumulatorWord={})const noexcept {
  const auto* r=receiver(ordinal);if(!r)return Status::unsupportedReceiver;if(!ready_)return Status::missingResource;
  if(!metadata.valid())return Status::missingMetadata;const auto binding=metadata.binding(ordinal);if(!binding||binding->callback!=r->callback)return Status::receiverMismatch;
  if(q<0||q>0x7fffff||!part.valid()||!pc::word(global.interpolationY4847A)||!pc::word(global.revision55FE4)||global.physicalCount<1||global.physicalCount>55)return Status::invalidInput;
  if(r->law==5)for(unsigned i=0;i<global.physicalCount;++i) {
   if(voices.part[i]>0xffffff)return Status::invalidInput;
   if(voices.part[i]==part.originalR1) {
    if(!voices.physical[i])return Status::missingVoiceState;
    if(!pc::word(voices.physical[i]->y[0x23]))return Status::invalidInput;
   }
  }
  auto p=part;auto g=global;constexpr I Q=I{1}<<24;const auto aq=accumulatorWord.value_or(q);if(aq<0)return Status::invalidInput;
  const auto x=[&](int n)->Word&{return p.x[unsigned(n+0x40)];};const auto y=[&](int n)->Word&{return p.y[unsigned(n+0x40)];};
  const auto transfer=[](I a){return pc::transfer(a);};
  const auto expanded=[](Word raw)->I{return raw<0x7e0000?raw:2*I(raw)-0x7e0000;};
  const auto shape=[&](Word raw){return transfer(I(raw)*66052*256);};
  const auto lookup=[&](unsigned kind,I coordinate)->std::optional<I> {
   const auto value=resourceView.lookup(kind,coordinate);if(!value)return {};
   g.interpolationY4847A=Word(dsp_lab::sign_extend((part.originalR1+(part.originalR1>=0x4000?0x169:0))&0xffffffu,24));
   return value;
  };
  Word positive=0,negative=0;
  switch(r->law) {
  case 0:if(r->lane<2)x(r->lane?6:1)=shape(q);else y(r->lane==2?1:6)=shape(q);break;
  case 1:{
   Word& retained=r->lane?y(0x11):x(0x11);if(!(unsigned(aq)&0xffffu))retained=pc::transfer(I(aq)*Q);
// P4FD14 compares before its parallel X0 reload. The later TGT uses
   // BASE40002, while the compare retains all accumulator fractions.
   const auto authored=unsigned(q)>>16;const auto index=authored>64||(authored==64&&(unsigned(q)&0x7fffu))?0:authored;const auto wave=resourceView.wave(index);if(!wave)return Status::missingResource;
   if(r->lane){y(4)=transfer((I((*wave)[0])+0x400000)*Q);y(5)=(*wave)[1];}
   else{x(4)=transfer((I((*wave)[0])+0x400000)*Q);x(5)=(*wave)[1];}break;
  }
  case 2:{
   I value=std::clamp<I>(q,0x100000,0x700000)-0x400000,octave=0;
   while(value>=0xc0000){value-=0xc0000;octave+=0xc0000;}
   while(value<0){value+=0xc0000;octave-=0xc0000;}
   const auto curve=resourceView.lookup(0,value*256);if(!curve)return Status::missingResource;
   const auto a=*curve+octave*Q;
   x(r->lane?-3:-4)=transfer(2*a);break;
  }
  case 3:y(r->lane?-3:-4)=transfer(rt::detail::floorShiftI64<3>((2*(expanded(aq)-0x400000)-0x400000)*Q));break;
  case 4:{x(0x10)=transfer(2*(I(aq)-0x400000)*Q);const auto a=lookup(1,I(q)*16);if(!a)return Status::invalidInput;y(-0xa)=transfer(*a);break;}
  case 5:{
   y(-1)=transfer(2*(expanded(q)-0x400000)*Q);
   const unsigned selector=y(-1)<0?1:2;
   const auto mix=resourceView.mix(selector);if(!mix)return Status::missingResource;
   const auto a=I((*mix)[0])*Q+2*I((*mix)[2])*y(-1);
   const auto b=I((*mix)[1])*Q+2*I((*mix)[3])*y(-1);
   x(0)=transfer(2*I(x(-1))*transfer(a));y(0)=transfer(2*I(x(-1))*transfer(b));
   const auto raw=shape(x(0xc));const auto curve=lookup(2,I(raw)*64);if(!curve)return Status::invalidInput;
   auto term=I(transfer(*curve))*Q;I amplitude=rt::detail::floorShiftI64<2>(I(raw)*Q);
   term=rt::detail::floorShiftI64<1>(term);amplitude+=term;term=rt::detail::floorShiftI64<1>(term);amplitude+=term;
   amplitude=2*I(transfer(amplitude))*x(-1);if(!y(0xd))amplitude*=4;
   amplitude=rt::detail::floorShiftI64<1>(amplitude)+Q;
   positive=transfer(amplitude);negative=transfer(-amplitude);y(0xc)=positive;
   g.revision55FE4=transfer((I(g.revision55FE4)+0x201)*Q);break;
  }
  default:return Status::unsupportedReceiver;
  }
  if(!p.valid())return Status::invalidInput;
  part=p;global=g;
  if(r->law==5)for(unsigned i=0;i<g.physicalCount;++i)if(voices.part[i]==part.originalR1) {
   auto& value=voices.physical[i]->y[0x23];value=value>=0?positive:negative;
  }
  return Status::applied;
 }
private:Resources resources_{};bool ready_=false;
};
} // namespace virion::ti2::primary_receivers
