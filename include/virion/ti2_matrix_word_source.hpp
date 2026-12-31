#pragma once
#include "ti2_matrix_target.hpp"
#include <dsp_lab/words.hpp>
#include <array>
#include <optional>
#include <cstdint>

namespace virion::ti2::matrix_words {
using Word=std::int32_t;
using SourceWords=std::array<Word,7>;
inline bool word(Word value)noexcept{return value>=-8388608&&value<=8388607;}
inline Word transfer(std::int64_t value)noexcept {
 return dsp_lab::runtime::floorShiftClampI64x2<24,24>({value,0})[0];
}
inline Word wrap(Word value)noexcept{return Word(dsp_lab::sign_extend(std::uint32_t(value)&0xffffffu,24));}
// Private loader-state source descriptors and note-indexed source waveform.
// This is the actual40-source table, not a normalized native source enum.
struct Resources {
 struct Source {std::uint32_t descriptor=0,callback=0;bool dynamic=false;};
 std::array<Source,40> sources{};
 std::array<Word,16> noteWave{};
 static constexpr std::size_t byteSize=32+40*12+16*3;
 bool valid()const noexcept {
  for(const auto& s:sources)if(!s.descriptor||s.descriptor>0xffffff||!s.callback||s.callback>0xfffff)return false;
  if(sources[0].descriptor!=0x481c0||sources[0].callback!=0x51dc0||sources[0].dynamic)return false;
  for(auto value:noteWave)if(!word(value))return false;return true;
 }
 static std::optional<Resources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};
  constexpr dsp_lab::WordFormat format{4,32,dsp_lab::ByteOrder::little};
  constexpr std::array<unsigned,8> header{{0x53574d56,1,40,16,0x481eb,0x48490,20,8}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,size,i,format)!=header[i])return {};
  Resources r;
  for(unsigned i=0;i<40;++i){auto& s=r.sources[i];s.descriptor=std::uint32_t(dsp_lab::read_unsigned_word(bytes,size,8+3*i,format));
   s.callback=std::uint32_t(dsp_lab::read_unsigned_word(bytes,size,9+3*i,format));
   const auto dynamic=dsp_lab::read_unsigned_word(bytes,size,10+3*i,format);if(dynamic>1)return {};s.dynamic=dynamic!=0;}
  for(unsigned i=0;i<16;++i)r.noteWave[i]=Word(dsp_lab::sign_extend(dsp_lab::read_unsigned_word(bytes+512,48,i,{3,24,dsp_lab::ByteOrder::little}),24));
  if(!r.valid())return {};return r;
 }
 std::optional<unsigned> dynamicSource(std::uint32_t callback)const noexcept {
  bool found=false;for(const auto& s:sources)if(s.dynamic&&s.callback==callback)found=true;
  if(!found)return {};
  constexpr std::array<unsigned,21> bodies{{0x51e0a,0x51e0d,0x51e10,0x51e13,0x51e16,0x51e19,0x51e1c,0x51e1f,0x51e27,0x51e2f,0x51e3b,0x51e45,0x51e4d,0x51e54,0x51e5b,0x51e62,0x51e66,0x51e6a,0x51e80,0x51e96,0x51ead}};
  for(unsigned i=0;i<bodies.size();++i)if(bodies[i]==callback)return 19+i;return {};
 }
};
// Only actual physical/expanded/part words are accepted. A source not selected
// by this visit does not require an unrelated physical context or a fake zero.
struct Inputs {
 std::optional<Word> velocityX2F,releaseVelocityY2F,noteX2E;
 // The original AND retains accumulator extension. Negative note/offset sums
 // address X48390..9F instead of the ordinary X48490..9F note table. These are
 // live executing-DSP cells; a frozen loader table cannot supply them.
 std::optional<std::array<Word,16>> negativeNoteWaveX48390;
 bool valid()const noexcept {
  for(auto p:{&velocityX2F,&releaseVelocityY2F,&noteX2E})if(*p&&!word(**p))return false;
  if(negativeNoteWaveX48390)for(auto value:*negativeNoteWaveX48390)if(!word(value))return false;return true;
 }
};
struct Globals {
 std::array<Word,20> notificationMarks{}; // X481AB..BE, shared executing DSP
 Word revision55FE4=0,activeSource481A9=0,oldSourceXB4F=0,inputX5=0,maskedY5=0,savedPartX4=0,savedPartY4=0;
 Word amountSourceXB50=0;
 bool valid()const noexcept {
  for(auto value:notificationMarks)if(!word(value))return false;
  for(auto value:{revision55FE4,activeSource481A9,oldSourceXB4F,inputX5,maskedY5,savedPartX4,savedPartY4,amountSourceXB50})if(!word(value))return false;return true;
 }
};
struct Publication {
 std::uint32_t descriptor=0;
 Word coordinate=0;
 unsigned route=0; // Actual N1, including assigned LFO routes9/10
 // CB4 owned-base dispatch retains A after ASL3 while publishing saturated Y0.
 // Matrix P21B explicitly transfers Y0 back to A and leaves this absent.
 std::optional<Word> accumulatorWord{};
};
// restoredDynamic is the C4E -> C7D entry: the caller has tested Ypart+B2
// and restored the seven expanded source words. C7D bypasses Xpart+B2 and
// returns before the separate P37B assigned-LFO service.
enum class ServiceScope {complete,dynamicOnly,restoredDynamic};
enum class Status {applied,invalidInput,missingSource,unsupportedSource,unsupportedReceiver};
struct DepthReceiver {unsigned ordinal,route,cache;std::uint32_t callback;};
// P51BE8..51C80. The two assigned-LFO amounts occupy routes9/10.
inline constexpr std::array<DepthReceiver,20> depthReceivers{{
 {194,0,0xb3,0x51be8},{347,1,0xb3,0x51bf0},{349,2,0xb3,0x51bf8},
 {197,3,0xb5,0x51c00},{199,4,0xb5,0x51c08},{351,5,0xb5,0x51c10},
 {202,6,0xb7,0x51c18},{204,7,0xb7,0x51c20},{206,8,0xb7,0x51c28},
 {208,9,0xb9,0x51c30},{210,10,0xba,0x51c38},{233,11,0xbb,0x51c40},
 {353,12,0xbb,0x51c48},{355,13,0xbb,0x51c50},{236,14,0xbd,0x51c58},
 {357,15,0xbd,0x51c60},{359,16,0xbd,0x51c68},{239,17,0xbf,0x51c70},
 {361,18,0xbf,0x51c78},{363,19,0xbf,0x51c80}
}};
inline const DepthReceiver* depthReceiver(std::uint32_t descriptor)noexcept {
 for(const auto& r:depthReceivers)if(descriptor==0x47b52+2*r.ordinal)return &r;return nullptr;
}
// P51C88..51CB8. Feedback guards are executing-DSP words, shared across
// the complete notification fanout. Store the callback BEFORE testing its old
// mark: a cycle returns without replacing its amount a second time.
template<class Part,class Expanded,class Receiver>
Status dispatch(const Publication& publication,Part& part,Expanded& ex,Globals& g,
                SourceWords& values,Receiver& apply)noexcept {
 const auto* r=depthReceiver(publication.descriptor);
 if(!r)return apply(publication,part,ex,g,values)?Status::applied:Status::unsupportedReceiver;
 if(publication.coordinate<0||!word(publication.coordinate))return Status::invalidInput;
 const auto x=[&](unsigned n)->Word&{return part.x[n+0x40];};
 const auto y=[&](unsigned n)->Word&{return part.y[n+0x40];};
 const auto previousMark=g.notificationMarks[r->route];
 g.notificationMarks[r->route]=Word(r->callback);g.amountSourceXB50=y(r->cache);
 if(previousMark)return Status::applied;
 g.revision55FE4=transfer((std::int64_t(g.revision55FE4)+0x201)*16777216);
 g.savedPartX4=wrap(Word(part.originalR1));
 g.savedPartY4=wrap(Word(part.originalR1+(part.originalR1<0x4000?0:0x169)));
 const auto offset=y(0xc1+r->route);
 if(offset<0||offset>57||offset%3)return Status::invalidInput;
 const auto q=publication.coordinate;
 const auto expanded=q<0x7e0000?std::int64_t(q):2*std::int64_t(q)-0x7e0000;
 const auto amount=transfer(2*(expanded-0x400000)*16777216);
 const auto oldAmount=x(0xc1+r->route);x(0xc1+r->route)=amount;
 const auto at=0xd5+unsigned(offset);const auto descriptor=x(at);
 // The zero-destination branch precedes retained high/low stores.
 if(!descriptor)return Status::applied;
 if(descriptor<0||descriptor>0xffffff)return Status::invalidInput;
 MatrixTarget target;target.restore(x(at+1),std::uint32_t(x(at+2)));
 const auto coordinate=target.replaceAmount(g.amountSourceXB50,oldAmount,amount);
 x(at+1)=target.high();x(at+2)=wrap(Word(target.low()));
 if(descriptor==0x481c0)return Status::applied;
 return dispatch(Publication{std::uint32_t(descriptor),coordinate,r->route},part,ex,g,values,apply);
}
inline std::optional<Word> source(unsigned id,const SourceWords& current,
                                  const Inputs& in,const Resources& resources,Word randomXE,Word partY9A)noexcept {
 if(id>=19&&id<=25)return current[id-19];
 if(id==26)return in.velocityX2F;
 if(id==27)return in.releaseVelocityY2F;
 if(id==28){if(!in.noteX2E)return {};return transfer(2*(std::int64_t(*in.noteX2E)-0x3c0000)*16777216);}
 if(id==29)return transfer(std::int64_t(randomXE)*8388608);
 if(id==30)return transfer((std::int64_t(partY9A)-0x400000)*16777216);
 if(id>=31&&id<=33)return transfer((std::int64_t(current[id-27])+0x400000)*16777216);
 if(id==34)return 0x147ae;
 if(id==35)return 0xccccd;
 if(id>=36&&id<=39){
  if(!in.noteX2E)return {};
  const auto offset=std::array<int,4>{{0,5,-5,9}}[id-36];
  const auto index=((std::uint32_t(*in.noteX2E)+std::uint32_t(offset*65536))&0xf0000u)>>16;
  const bool negative=std::int64_t(*in.noteX2E)+offset*65536<0;
  if(negative&&!in.negativeNoteWaveX48390)return {};
  const auto value=negative?(*in.negativeNoteWaveX48390)[index]:resources.noteWave[index];
  if(id<=37)return transfer(std::int64_t(value)*131072);
  return transfer((2*std::int64_t(value)*0x600000)/16);
 }
 return {};
}
// The receiver policy is the actual destination callback implementation. It
// receives the same staged canonical part/expanded/global/source owners, and
// may own further VALUE state copied by this transaction. It must not mutate
// an external pointee, allocate, or produce side effects outside these owners.
// A missing callback is unavailable; no floating/native receiver is selected.
struct RejectReceiver {
 template<class Part,class Expanded> bool operator()(const Publication&,Part&,Expanded&,Globals&,SourceWords&)noexcept{return false;}
};
// P51B11..51B98 after the caller has established X/Y5, X/Y4 and guards.
// Dynamic sources enter through P1E7 (a fresh notification); CB4 enters these
// same bodies directly and shares guards across all matching subscriptions.
template<class Part,class Expanded,class Receiver>
Status notifyCached(unsigned slot,Part& part,Expanded& ex,Globals& g,
                    SourceWords& values,Receiver& apply)noexcept {
 if(slot>=8)return Status::invalidInput;
 const auto x=[&](unsigned n)->Word&{return part.x[n+0x40];};
 const auto y=[&](unsigned n)->Word&{return part.y[n+0x40];};
 constexpr std::array<unsigned,8> cache{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf,0xb9,0xba}};
 constexpr std::array<unsigned,8> first{{0,3,6,11,14,17,9,10}};
 constexpr std::array<unsigned,8> count{{3,3,3,3,3,3,1,1}};
 const auto old=y(cache[slot]);g.oldSourceXB4F=old;y(cache[slot])=g.maskedY5;
 for(unsigned n=0;n<count[slot];++n){const auto route=first[slot]+n;
  const auto offset=y(0xc1+route);if(offset<0||offset>57||offset%3)return Status::invalidInput;
  const auto at=0xd5+unsigned(offset);const auto descriptor=x(at);
  if(descriptor<=0||descriptor>0xffffff)return Status::invalidInput;
  g.revision55FE4=transfer((std::int64_t(g.revision55FE4)+0x201)*16777216);
  MatrixTarget target;target.restore(x(at+1),std::uint32_t(x(at+2)));
  const auto coordinate=target.replaceSource(old,g.maskedY5,x(0xc1+route));
  x(at+1)=target.high();x(at+2)=wrap(Word(target.low()));
  if(descriptor!=0x481c0){const auto status=dispatch(Publication{std::uint32_t(descriptor),coordinate,route},part,ex,g,values,apply);if(status!=Status::applied)return status;}
 }
 return Status::applied;
}
template<class Part,class Expanded,class Receiver,class SourceProvider>
Status serviceWithSource(Part& actual,Expanded& expanded,Globals& globals,SourceWords& current,
               const Inputs& input,const Resources& resources,Receiver& receiver,const SourceProvider& sourceProvider,
               ServiceScope scope=ServiceScope::complete)noexcept {
 if(scope!=ServiceScope::complete&&scope!=ServiceScope::dynamicOnly&&scope!=ServiceScope::restoredDynamic)return Status::invalidInput;
 if(!actual.valid()||!expanded.valid()||!globals.valid()||!input.valid()||!resources.valid())return Status::invalidInput;
 for(auto value:current)if(!word(value))return Status::invalidInput;
 auto part=actual;auto ex=expanded;auto g=globals;auto values=current;auto apply=receiver;
 const auto x=[&](int offset)->Word&{return part.x[unsigned(offset+0x40)];};
 const auto y=[&](int offset)->Word&{return part.y[unsigned(offset+0x40)];};
 constexpr std::array<unsigned,8> cache{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf,0xb9,0xba}};
 constexpr std::array<unsigned,8> entry{{0x51b11,0x51b23,0x51b35,0x51b63,0x51b75,0x51b87,0x51b47,0x51b55}};
 const auto notify=[&](unsigned slot,Word raw)->Status {
  if(!word(raw)||!word(y(int(cache[slot]))))return Status::invalidInput;
  const Word masked=wrap(Word(std::uint32_t(raw)&0xfffe00u));
  g.notificationMarks.fill(0);g.inputX5=raw;g.maskedY5=masked;
  g.savedPartX4=wrap(Word(part.originalR1));
  g.savedPartY4=wrap(Word(part.originalR1+(part.originalR1<0x4000?0:0x169)));
  return notifyCached(slot,part,ex,g,values,apply);
 };
 if(x(0xb2)||scope==ServiceScope::restoredDynamic){
  for(unsigned slot=0;slot<6;++slot){const auto callback=std::uint32_t(x(int(cache[slot])+1))&0xffffffu;
   if(!callback)continue;
   const auto id=resources.dynamicSource(callback);if(!id)return Status::unsupportedSource;
   const auto value=sourceProvider(*id,values,input,resources,ex.at(0xe),y(0x9a));if(!value)return Status::missingSource;
   g.activeSource481A9=Word(entry[slot]);const auto status=notify(slot,*value);if(status!=Status::applied)return status;
  }
  if(y(0xb2))for(unsigned i=0;i<7;++i)ex.at(0x2b+i)=values[i];
 }
 if(scope==ServiceScope::complete)for(unsigned i=0;i<2;++i)if(x(0xca+int(i))){const auto status=notify(6+i,values[4+i]);if(status!=Status::applied)return status;}
 if(!part.valid()||!ex.valid()||!g.valid())return Status::invalidInput;
 for(auto value:values)if(!word(value))return Status::invalidInput;
 actual=part;expanded=ex;globals=g;current=values;receiver=apply;return Status::applied;
}

template<class Part,class Expanded,class Receiver>
Status service(Part& actual,Expanded& expanded,Globals& globals,SourceWords& current,
               const Inputs& input,const Resources& resources,Receiver& receiver,ServiceScope scope=ServiceScope::complete)noexcept {
 const auto provider=[](unsigned id,const SourceWords& values,const Inputs& in,const Resources& data,Word random,Word bend){
  return source(id,values,in,data,random,bend);
 };
 return serviceWithSource(actual,expanded,globals,current,input,resources,receiver,provider,scope);
}

} // namespace virion::ti2::matrix_words
