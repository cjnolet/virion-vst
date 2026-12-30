#pragma once
#include "ti2_matrix_word_source.hpp"
#include "ti2_control_receivers.hpp"
#include "ti2_wave_cache_producer.hpp"

namespace virion::ti2::canonical_matrix_routes {
using Word=std::int32_t;using I=std::int64_t;using Space=wave_cache::Space;
namespace mw=matrix_words;
struct Selector {unsigned ordinal,slot;std::uint32_t callback;};
inline constexpr std::array<Selector,6> sources{{
 {192,0,0x51b99},{195,1,0x51b9e},{200,2,0x51ba3},{231,3,0x51ba8},{234,4,0x51bad},{237,5,0x51bb2}
}};
inline std::optional<Selector> sourceSelector(unsigned ordinal)noexcept {for(auto r:sources)if(r.ordinal==ordinal)return r;return {};}
inline std::optional<Selector> targetSelector(unsigned ordinal)noexcept {
 for(auto r:mw::depthReceivers)if(r.ordinal-1==ordinal)return Selector{ordinal,r.route,0x51cb9+5*r.route};return {};
}
// Literal Single route-edit interpreter. All reads are actual canonical words;
// Put stages into the outer visit's journal, and Apply dispatches an already
// projected callback. No old source, target owner or empty slot is inferred.
template<class Part,class Expanded,class Read,class Put,class Apply>
bool apply(unsigned ordinal,Word raw,Part& part,Expanded& expanded,mw::Globals& g,mw::SourceWords& values,
           const mw::Resources& resources,const Read& read,Put&& put,Apply& callbacks)noexcept {
 if(!resources.valid()||raw<0||!mw::word(raw))return false;
 constexpr std::array<unsigned,6> cache{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf}};
 constexpr std::array<unsigned,6> entries{{0x51b11,0x51b23,0x51b35,0x51b63,0x51b75,0x51b87}};
 const auto x=[&](unsigned at)->Word&{return part.x[0x40+at];};const auto y=[&](unsigned at)->Word&{return part.y[0x40+at];};
 // P51ADD clears matching original working records before each target replay.
 const auto retire=[&](unsigned descriptor)->bool{
  for(unsigned i=0;i<16;++i){const unsigned at=0x49951+7*i;const auto owner=read(Space::y,at+2),receiver=read(Space::y,at+3);if(!owner||!receiver)return false;
   if(std::uint32_t(*owner)==part.originalR1&&std::uint32_t(*receiver)==descriptor-1)
    for(unsigned j=0;j<7;++j)if(!put(Space::y,at+j,0))return false;
  }return true;
 };
 const auto dispatch=[&](unsigned descriptor,Word coordinate,unsigned route)->bool{
  if(!retire(descriptor))return false;
  if(descriptor==resources.sources[0].descriptor)return true;
  return mw::dispatch(mw::Publication{descriptor,coordinate,route},part,expanded,g,values,callbacks)==mw::Status::applied;
 };
 // P51BD9/C7D immediately re-evaluates every selected dynamic source. Only the
 // selected callbacks require physical/current-source/expanded coordinates.
 const auto refresh=[&](Expanded& expanded)->bool{
  g.activeSource481A9=0;if(!put(Space::x,0x481aa,0))return false;
  for(unsigned slot=0;slot<6;++slot){const auto callback=std::uint32_t(x(cache[slot]+1))&0xffffffu;if(!callback)continue;
   const auto id=resources.dynamicSource(callback);if(!id)return false;mw::Inputs input;I random=0;
   if((*id>=19&&*id<=25)||(*id>=31&&*id<=33)){const auto index=*id<=25?*id-19:*id-27;const auto value=read(Space::y,7+index);if(!value)return false;values[index]=*value;}
   if(*id==26||*id==27||*id==28||*id>=36){const auto physical=read(Space::x,2);if(!physical)return false;const unsigned at=std::uint32_t(*physical)&0xffffffu;
    if(*id==26){const auto value=read(Space::x,at+0x2f);if(!value)return false;input.velocityX2F=*value;}
    else if(*id==27){const auto value=read(Space::y,at+0x2f);if(!value)return false;input.releaseVelocityY2F=*value;}
    else {const auto value=read(Space::x,at+0x2e);if(!value)return false;input.noteX2E=*value;
     if(*id>=36){const int offset=std::array<int,4>{{0,5,-5,9}}[*id-36];if(I(*value)+offset*65536<0){input.negativeNoteWaveX48390.emplace();for(unsigned i=0;i<16;++i){const auto v=read(Space::x,0x48390+i);if(!v)return false;(*input.negativeNoteWaveX48390)[i]=*v;}}}
    }
   }
   if(*id==29){const auto expanded=read(Space::y,2);if(!expanded)return false;const auto value=read(Space::x,(std::uint32_t(*expanded)&0xffffffu)+0xe);if(!value)return false;random=*value;}
   const auto value=mw::source(*id,values,input,resources,Word(random),y(0x9a));if(!value)return false;
   g.notificationMarks.fill(0);g.inputX5=*value;g.maskedY5=mw::wrap(Word(std::uint32_t(*value)&0xfffe00u));
   g.activeSource481A9=Word(entries[slot]);g.savedPartX4=Word(part.originalR1);g.savedPartY4=Word(part.originalR1+(part.originalR1>=0x4000?0x169:0));
   if(mw::notifyCached(slot,part,expanded,g,values,callbacks)!=mw::Status::applied)return false;
  }
  // C7D tests the previous flag before 51BE5 publishes the newly observed one.
  if(y(0xb2)){const auto expanded=read(Space::y,2);if(!expanded)return false;const unsigned at=std::uint32_t(*expanded)&0xffffffu;
   for(unsigned i=0;i<7;++i){const auto value=read(Space::y,7+i);if(!value||!put(Space::x,at+0x2b+i,*value))return false;values[i]=*value;}
  }
  const auto notification=read(Space::x,0x481aa);if(!notification)return false;x(0xb2)=g.activeSource481A9;y(0xb2)=*notification;return true;
 };
 if(const auto source=sourceSelector(ordinal)){
  const auto& selected=resources.sources[std::min(unsigned(raw)>>16,39u)];const auto at=cache[source->slot];
  g.savedPartX4=Word(part.originalR1);g.savedPartY4=Word(part.originalR1+(part.originalR1>=0x4000?0x169:0));g.maskedY5=0;
  x(at)=selected.dynamic?0:Word(selected.descriptor);x(at+1)=selected.dynamic?Word(selected.callback):0;
  if(mw::notifyCached(source->slot,part,expanded,g,values,callbacks)!=mw::Status::applied)return false;
  return refresh(expanded);
 }
 const auto target=targetSelector(ordinal);if(!target)return false;const auto route=target->slot;
 const auto& depth=mw::depthReceivers[route];g.oldSourceXB4F=y(depth.cache);g.maskedY5=raw;
 g.savedPartX4=Word(part.originalR1);g.savedPartY4=Word(part.originalR1+(part.originalR1>=0x4000?0x169:0));
 if(!put(Space::y,0xb50,Word(part.originalR1+route)))return false;
 const auto offset=y(0xc1+route);if(offset<0||offset>57||offset%3)return false;
 const unsigned old=0xd5+unsigned(offset);const auto previous=x(old);
 if(previous){
  const auto remaining=I(y(old+1))-1;y(old+1)=mw::wrap(Word(remaining));Word coordinate=0;
  if(remaining<=0){const auto base=y(old);x(old)=x(old+1)=x(old+2)=y(old+1)=0;coordinate=base;
   if(!put(Space::x,unsigned(previous)-1,base))return false;
  }else{MatrixTarget accumulator;accumulator.restore(x(old+1),std::uint32_t(x(old+2)));coordinate=accumulator.replaceSource(g.oldSourceXB4F,0,x(0xc1+route));x(old+1)=accumulator.high();x(old+2)=mw::wrap(Word(accumulator.low()));}
  if(!dispatch(unsigned(previous),coordinate,route))return false;
 }
 const auto valueAddress=read(Space::y,0x48213+std::min(unsigned(raw)>>16,127u));if(!valueAddress)return false;
 const unsigned descriptor=(std::uint32_t(*valueAddress)&0xffffffu)+1;const auto base=read(Space::x,descriptor-1);if(!base)return false;
 if(!put(Space::y,0xb4f,*base))return false;
 unsigned selected=20;for(unsigned i=0;i<20;++i)if(std::uint32_t(x(0xd5+3*i))==descriptor){selected=i;break;}
 if(selected==20){for(unsigned i=0;i<20;++i)if(!x(0xd5+3*i)){selected=i;break;}if(selected==20)return false;
  const unsigned at=0xd5+3*selected;MatrixTarget accumulator(*base);y(at)=*base;x(at+1)=accumulator.high();x(at+2)=mw::wrap(Word(accumulator.low()));
 }
 const unsigned at=0xd5+3*selected;y(0xc1+route)=Word(3*selected);x(at)=Word(descriptor);y(at+1)=mw::wrap(Word(I(y(at+1))+1));
 MatrixTarget accumulator;accumulator.restore(x(at+1),std::uint32_t(x(at+2)));const auto coordinate=accumulator.attach(g.oldSourceXB4F,x(0xc1+route));x(at+1)=accumulator.high();
 if(!dispatch(descriptor,coordinate,route))return false;return refresh(expanded);
}
} // namespace virion::ti2::canonical_matrix_routes
