#pragma once
#include "ti2_part_control_owner.hpp"
namespace virion::ti2::lfo_control {
using Word=std::int32_t;
namespace pc=part_control;namespace rt=dsp_lab::runtime;
struct Receiver{unsigned ordinal,lane,law;std::uint32_t callback;};
// law: rate,wave,contour,phase,envelope,shared,keyfollow,clock,fade,unison.
inline constexpr std::array<Receiver,23> receivers{{
 {67,0,0,0x4f731},{68,0,1,0x4f735},{69,0,4,0x4f748},{70,0,5,0x4f759},{71,0,2,0x4f741},{72,0,6,0x4f75d},{73,0,3,0x4f744},{146,0,7,0x4f761},
 {79,1,0,0x4f766},{80,1,1,0x4f76a},{81,1,4,0x4f77e},{82,1,5,0x4f790},{83,1,2,0x4f776},{84,1,6,0x4f795},{85,1,3,0x4f779},{147,1,7,0x4f799},
 {135,2,0,0x4f79e},{136,2,1,0x4f7a2},{137,2,5,0x4f7ae},{138,2,6,0x4f7b3},{141,2,8,0x4f7bc},{149,2,7,0x4f7b7},{507,0,9,0x4f6d3}}};
inline const Receiver* receiver(unsigned ordinal)noexcept{for(const auto& r:receivers)if(r.ordinal==ordinal)return &r;return nullptr;}
struct ClockRow{Word divisor=0,hi=0,lo=0;};
struct Resources{
 std::array<Word,111> exponential{};std::array<Word,6> waves{};std::array<Word,22> clocks{};std::array<ClockRow,22> ratios{};
 bool valid()const noexcept{for(auto v:exponential)if(!pc::word(v))return false;for(auto v:waves)if(v<=0||v>0xfffff)return false;for(auto v:clocks)if(v<0||v>0x7fffff)return false;for(auto r:ratios)if(!pc::word(r.divisor)||!pc::word(r.hi)||!pc::word(r.lo))return false;return true;}
 static constexpr unsigned count=111+6+22+66,byteSize=32+3*count;
 static std::optional<Resources> parse(const std::uint8_t* b,std::size_t size)noexcept{
  if(!b||size!=byteSize)return {};constexpr dsp_lab::WordFormat h{4,32,dsp_lab::ByteOrder::little},w{3,24,dsp_lab::ByteOrder::little};
  constexpr std::array<unsigned,8> head{{0x4c435056,1,111,6,22,22,3,0}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(b,32,i,h)!=head[i])return {};
  unsigned i=0;const auto get=[&](){return Word(dsp_lab::sign_extend(dsp_lab::read_unsigned_word(b+32,size-32,i++,w),24));};
  Resources r;for(auto& v:r.exponential)v=get();for(auto& v:r.waves)v=get();for(auto& v:r.clocks)v=get();for(auto& row:r.ratios){row.divisor=get();row.hi=get();row.lo=get();}if(!r.valid())return {};return r;
 }
};
struct ResourceView {
 const Resources* resources=nullptr;
 std::optional<std::int64_t> lookup(std::int64_t coordinate)const noexcept {
  if(!resources)return {};const auto index=rt::detail::floorShiftI64<24>(coordinate);if(index< -1||index>=109)return {};
  return rt::interpolateSigned24Accumulator(resources->exponential[unsigned(index+1)],resources->exponential[unsigned(index+2)],Word((std::uint64_t(coordinate)&0xffffffu)>>1));
 }
 std::optional<Word> wave(unsigned index)const noexcept {if(!resources||index>=6)return {};return resources->waves[index];}
 std::optional<Word> clock(unsigned index)const noexcept {if(!resources||index>=22)return {};return resources->clocks[index];}
 std::optional<ClockRow> ratio(Word divisor)const noexcept {
  if(!resources)return {};for(const auto& row:resources->ratios)if(row.divisor==divisor)return row;return {};
 }
};
struct Globals{Word rate484B5=0,notification481AA=0,key4923A=0,tempoHi53EB7=0,tempoLo53EB8=0;unsigned physicalCount=55;};
enum class Status{applied,unsupportedReceiver,invalidInput,missingMetadata,receiverMismatch,missingVoiceState,missingResource};
// Mutates the caller's canonical part snapshot, never a shadow descriptor bank.
// The caller publishes its literal original Xpart and Ytarget segments at the
// same owner boundary as the envelope owner. Physical state pointers are stable.
class Owner final{
public:
 bool initialize(const Resources& r)noexcept{if(!r.valid())return false;resources_=r;ready_=true;return true;}
 Status receive(unsigned ordinal,Word q,const ti2_control_receivers::Metadata& metadata,pc::PartSnapshot& part,Globals& global,pc::Voices& voices,std::optional<Word> accumulatorWord={})const noexcept{
  return receiveWith(ordinal,q,metadata,part,global,voices,ResourceView{&resources_},accumulatorWord);
 }
 template<class View> Status receiveWith(unsigned ordinal,Word q,const ti2_control_receivers::Metadata& metadata,pc::PartSnapshot& part,Globals& global,pc::Voices& voices,const View& resourceView,std::optional<Word> accumulatorWord={})const noexcept{
  const auto* r=receiver(ordinal);if(!r)return Status::unsupportedReceiver;if(!ready_)return Status::missingResource;
  if(!metadata.valid())return Status::missingMetadata;const auto binding=metadata.binding(ordinal);if(!binding||binding->callback!=r->callback)return Status::receiverMismatch;
  if(!part.valid()||q<0||q>0x7fffff||(!global.physicalCount||global.physicalCount>55)||global.rate484B5<0||!pc::word(global.rate484B5)||!pc::word(global.notification481AA)||!pc::word(global.key4923A)||!pc::word(global.tempoHi53EB7)||!pc::word(global.tempoLo53EB8))return Status::invalidInput;
  const bool clearWave=r->law==1,clearRate=r->law==4&&q==0&&(part.readY(-0x26+int(8*r->lane))&0x20000);
  if(clearWave||clearRate)for(unsigned i=0;i<global.physicalCount;++i)if((clearWave||voices.part[i]==part.originalR1)&&!voices.state[i])return Status::missingVoiceState;
  const auto aq=accumulatorWord.value_or(q);if(aq<0)return Status::invalidInput;auto p=part;auto g=global;const int base=-0x27+int(8*r->lane);
  const auto x=[&](int offset)->Word&{return p.x[unsigned(offset+0x40)];};const auto y=[&](int offset)->Word&{return p.y[unsigned(offset+0x40)];};
  const auto lookup=[&](std::int64_t coordinate){return resourceView.lookup(coordinate);};
  const auto rate=[&]()->bool{
   // P4F676/P4F680 transfers A to Y0 before either lookup path.
   Word value=pc::transfer((std::int64_t(0x7f0000)-x(base+2))*0x1000000);const bool envelope=(y(base+1)&0x20000)!=0;
   if(!envelope)value=pc::transfer(2*std::int64_t(value)*0x780000+std::int64_t(0x80000)*0x1000000);
   const auto expanded=value;
   const auto interpolated=lookup(std::int64_t(expanded)*72);if(!interpolated)return false;
   const auto table=pc::transfer(*interpolated);const auto coefficient=4*std::int64_t(table)*g.rate484B5;
   x(base)=pc::transfer(coefficient*(envelope?2:20));if(!envelope)g.notification481AA=table;return true;
  };
  const auto sharedBasis=[&]()->bool{
   Word basis=0x80000;const unsigned flags=unsigned(y(base+1))&0xffffffu;
   if(!y(base+3)&&!(flags&0x20000)&&!(flags&0x40000)){
    const auto slope=y(base+4);const auto combined=2*std::int64_t(slope)*x(-8);
    const auto coordinate=std::int64_t(0x43)*0x1000000+rt::detail::floorShiftI64<18>(combined);
    const auto value=lookup(coordinate);if(!value)return false;auto a=*value;
    if(!(flags&0x10000))a+=std::int64_t(g.key4923A)*32768;
    basis=pc::transfer(a);
   }else if(!y(base+3)&&(flags&0x20000))basis=0x7fffff;
   x(base+5)=basis;return true;
  };
  switch(r->law){
  case 0:x(base+2)=q;if(!rate())return Status::invalidInput;break;
  case 1:{
   if(q<0x60000){const auto wave=resourceView.wave(unsigned(q)>>16);if(!wave)return Status::missingResource;x(base+1)=*wave;}
   else if(q-0x40000<=0x400000){y(base+1)=Word(dsp_lab::sign_extend((unsigned(y(base+1))&0xff0000u)+(unsigned(q-0x40000)>>16),24));x(base+1)=0x4f579;}
   break;}
  case 2:y(base)=q>=0x7e0000?pc::transfer((2*std::int64_t(q)-0x7e0000)*0x1000000):q;g.notification481AA=Word(part.originalR1+(part.originalR1>=0x4000?0x169:0)+8*r->lane);break;
  case 3:{Word b=q;Word enabled=q;
   if(aq>=0x10000)b=Word(dsp_lab::sign_extend(std::uint64_t(2*(std::int64_t(aq)-0x10000))&0xffffffu,24));
   else{const auto old=std::abs(std::int64_t(y(base+2)));enabled=old>q?0:old<q?0x10000:q;b=q;}
   y(base+2)=b;y(base+1)=Word((unsigned(y(base+1))&~0x10000u)|(enabled?0x10000u:0));if(!rate()||(r->lane==0&&!sharedBasis()))return Status::invalidInput;break;}
  case 4:y(base+1)=Word((unsigned(y(base+1))&~0x20000u)|(q?0x20000u:0));if(!rate()||(r->lane==0&&!sharedBasis()))return Status::invalidInput;break;
  case 5:x(base+3)=1;y(base+1)=Word((unsigned(y(base+1))&~0x40000u)|(q?0x40000u:0));if(!rate())return Status::invalidInput;break;
  case 6:y(base+4)=pc::transfer(2*std::int64_t(q)*0x2aaaaa);break;
  case 7:{const auto selected=resourceView.clock(std::min(unsigned(q)>>16,21u));if(!selected)return Status::missingResource;
   const auto divisor=*selected;if(divisor<0)return Status::invalidInput;y(base+3)=divisor;
   // P4F6EF twenty-four DIV iterations; zero divisor preserves the original
   // positive all-one quotient. P56127 then binds the genuine authored tempo words.
   x(base+4)=divisor?Word(0x800000u/unsigned(divisor)):0x7fffff;
   if(divisor){const auto row=resourceView.ratio(divisor);if(!row)return Status::missingResource;
    const auto u=[](Word w){return std::int64_t(unsigned(w)&0xffffffu);};
    auto a=2*u(row->lo)*u(g.tempoLo53EB8);
    a=rt::detail::floorShiftI64<24>(a)+2*std::int64_t(row->hi)*u(g.tempoLo53EB8);
    a+=2*std::int64_t(g.tempoHi53EB7)*u(row->lo);
    a=rt::detail::floorShiftI64<24>(a)+2*std::int64_t(row->hi)*g.tempoHi53EB7;
    const auto low=unsigned(a)&0xffffffu;
    x(base+6)=Word(low)-0x800000;
    x(base+3)=pc::transfer(std::int64_t(divisor)*0x1000000-2*std::int64_t(divisor)*(low>>1));
   }break;}
  case 8:{const auto expanded=q;const auto v=lookup(std::int64_t(expanded)*64);if(!v)return Status::invalidInput;x(-0x28)=pc::transfer(4*std::int64_t(pc::transfer(*v))*g.rate484B5/4);break;}
  case 9:y(-0x28)=pc::transfer((2*std::int64_t(aq)-0x800000)*0x1000000);break;
  default:return Status::unsupportedReceiver;
  }
  for(auto& v:p.x)if(!pc::word(v))return Status::invalidInput;for(auto& v:p.y)if(!pc::word(v))return Status::invalidInput;
  part=p;global=g;
  if(clearWave)for(unsigned i=0;i<global.physicalCount;++i)if(voices.state[i])voices.state[i]->lfos[r->lane].phaseHistory=0;
  if(clearRate)for(unsigned i=0;i<global.physicalCount;++i)if(voices.part[i]==part.originalR1)voices.state[i]->lfos[r->lane].rateBasis=0;
  return Status::applied;
 }
private:Resources resources_{};bool ready_=false;
};
} // namespace virion::ti2::lfo_control
