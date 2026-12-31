#pragma once
#include "ti2_matrix_source_receivers.hpp"
#include "ti2_noise_control_owner.hpp"
#include "ti2_wave_cache_producer.hpp"
#include "ti2_canonical_matrix_routes.hpp"
#include "ti2_canonical_control_tables.hpp"

namespace virion::ti2::canonical_control {
using Word=std::int32_t;using I=std::int64_t;using Space=wave_cache::Space;
namespace pc=part_control;namespace mw=matrix_words;namespace ms=matrix_source_receivers;
struct Resources {
 ms::Resources sources;noise_color::Resources noise;
 bool valid()const noexcept{return sources.valid()&&noise.valid();}
};
// Setup owns only immutable authenticated resources. Every visit reconstructs
// ephemeral views from the executing DSP bank. Copying this owner cannot fork
// a voice, part, interpolation scratch, source cache or notification history.
struct CallbackRegisters;
class Receiver final {
public:
 using CallbackRegisters=canonical_control::CallbackRegisters;
 static constexpr bool requiresExpanded=false;
 template<class Read,class Journal>
 bool receive(const ti2_control_receivers::ReceiverWord&,CallbackRegisters&,unsigned,const Read&,Journal&)const noexcept;
 template<class Read,class Journal>
 bool receiveDescriptor(unsigned,Word,CallbackRegisters&,unsigned,const Read&,Journal&)const noexcept;
 bool initialize(const Resources& resources,const ti2_control_receivers::Metadata& metadata)noexcept {
  if(!resources.valid()||!metadata.valid())return false;
  resources_=resources;metadata_=metadata;matrix_.reset();ready_=true;return true;
 }
 bool initialize(const Resources& resources,const ti2_control_receivers::Metadata& metadata,const mw::Resources& matrix)noexcept {
  if(!matrix.valid()||!initialize(resources,metadata))return false;matrix_=matrix;return true;
 }
 bool initialized()const noexcept{return ready_;}
 bool supports(unsigned ordinal)const noexcept {
  if(!ready_||ordinal>=512)return false;
  if(matrix_){const auto source=canonical_matrix_routes::sourceSelector(ordinal),target=canonical_matrix_routes::targetSelector(ordinal);if(source||target){const auto binding=metadata_.binding(ordinal);return binding&&binding->callback==(source?source->callback:target->callback);}}
  if(const auto* depth=mw::depthReceiver(0x47b52+2*ordinal)){const auto binding=metadata_.binding(ordinal);return binding&&binding->callback==depth->callback;}
  if(primary_receivers::receiver(ordinal)||lfo_control::receiver(ordinal)||pc::receiver(ordinal))return true;
  switch(ordinal){case 1:case 2:case 3:case 4:case 6:case 7:case 8:case 9:case 11:case 12:case 13:case 14:case 15:case 16:
   case 37:case 39:case 40:case 41:case 42:case 43:case 44:case 45:case 48:case 77:case 88:case 89:
   case 65:case 66:case 90:case 91:case 105:case 506:
   case 27:case 29:case 30:case 74:case 75:case 78:case 87:case 130:case 133:case 134:case 170:case 171:case 172:case 505:
   case 113:case 114:case 116:case 119:case 258:case 260:case 261:case 262:case 263:case 5:case 34:case 36:case 50:case 76:case 86:case 93:case 229:case 10:case 140:case 163:case 164:case 186:case 220:case 221:case 222:case 328:case 106:case 107:case 108:case 109:case 213:case 214:case 215:case 216:case 217:case 218:
   case 277:case 279:case 280:case 281:case 293:case 298:case 300:case 313:case 318:case 320:case 115:case 117:case 265:return true;default:return false;}
 }
 // Working parameter receiver (P:CB4), after Smooth has selected the dispatched
 // UNEXPANDED word. Program-buffer storage/bulk imports do not call this API.
 template<class Read,class Journal>
 bool receive(const ti2_control_receivers::ReceiverWord& incoming,unsigned partAddress,
              unsigned expandedAddress,const Read& original,Journal& output)const noexcept {
  if(!identity(incoming)||!supports(incoming.ordinal))return false;
  return receiveWorking(incoming.binding.descriptor,incoming.rawWord,partAddress,expandedAddress,original,output);
 }
 // Actual pre-512 source descriptor metadata. Neither source is assigned a
 // synthetic parameter ordinal; signed pitch and pressure keep their cells.
 std::optional<ti2_control_receivers::Binding> performanceBinding(unsigned descriptor)const noexcept {
  if(!ready_||!matrix_)return {};const unsigned index=descriptor==0x47b50?1:descriptor==0x47b4e?2:40;
  if(index==40)return {};const auto& source=matrix_->sources[index];const unsigned callback=index==1?0x4fbb7:0x519b5;
  if(source.descriptor!=descriptor||source.callback!=callback||source.dynamic)return {};
  return ti2_control_receivers::Binding{descriptor,callback,true};
 }
 template<class Read,class Journal>
 bool receiveDescriptor(unsigned descriptor,Word rawWord,unsigned partAddress,unsigned expandedAddress,const Read& original,Journal& output)const noexcept {
  if(const auto ordinal=ti2_control_receivers::Metadata::ordinal(descriptor)){const auto binding=metadata_.binding(*ordinal);return binding&&receive({*ordinal,*binding,rawWord},partAddress,expandedAddress,original,output);}
  if(!performanceBinding(descriptor)||!pc::word(rawWord)||(descriptor==0x47b4e&&rawWord<0))return false;
  return receiveWorking(descriptor,rawWord,partAddress,expandedAddress,original,output);
 }
 // An already projected matrix coordinate MUST bypass CB4's base update.
 template<class Read,class Journal>
 bool dispatch(const ti2_control_receivers::ReceiverWord& incoming,unsigned partAddress,
               unsigned expandedAddress,const Read& original,Journal& output)const noexcept {
  if(!identity(incoming)||!supports(incoming.ordinal))return false;
  return dispatchPublication({incoming.binding.descriptor,incoming.rawWord,0},partAddress,expandedAddress,original,output);
 }
 // CB4 prefix for the separately owned P535A3 sustain kernel. This does not
 // advertise support64 by itself. The concrete receiver must bind the real
 // note-owner continuation, supplying its actual executing register context.
 // Sustain(projected,actualR1,actualR4,forwardingRead,pendingJournal)->bool.
 template<class Read,class Journal,class Sustain>
 bool receiveSustain(const ti2_control_receivers::ReceiverWord& incoming,unsigned partAddress,unsigned expandedAddress,
                     const Read& original,Journal& output,Sustain&& actualSustain)const noexcept {
  if(incoming.ordinal!=64||!identity(incoming)||incoming.binding.callback!=0x535a3)return false;
  const auto finish=[&](const mw::Publication& projected,unsigned r1,unsigned,const Read& read,Journal& writes){
   const auto current=[&](Space space,unsigned address){return readWord(read,writes,space,address);};
   return actualSustain(projected,r1,partY(r1),current,writes);
  };
  return receiveWorkingWith(incoming.binding.descriptor,incoming.rawWord,partAddress,expandedAddress,original,output,finish);
 }
 template<class Read,class Journal>
 bool serviceMatrix(unsigned partAddress,unsigned expandedAddress,const mw::Inputs& input,
                    const mw::Resources& matrixResources,const Read& original,Journal& output,mw::ServiceScope scope=mw::ServiceScope::complete,bool canonicalPhysicalInputs=false)const noexcept {
  if(!ready_)return false;
  auto pending=output;const auto read=[&](Space s,unsigned a)->std::optional<Word>{return readWord(original,pending,s,a);};
  pc::PartSnapshot part;pc::Expanded expanded;mw::Globals globals;mw::SourceWords sources;
  if(!load(partAddress,expandedAddress,read,part,expanded,globals,sources))return false;
  Visit<Read,Journal> policy{this,&original,&pending};
  const auto provider=[&](unsigned id,const mw::SourceWords& values,const mw::Inputs& in,const mw::Resources& data,Word random,Word bend)->std::optional<Word>{
   auto actual=in;
   if(canonicalPhysicalInputs&&(id==26||id==27||id==28||(id>=36&&id<=39))){
    const auto pointer=read(Space::x,2);if(!pointer)return {};const unsigned physical=std::uint32_t(*pointer)&0xffffffu;
    const unsigned offset=id==26||id==27?0x2f:0x2e;if(physical>0xbffff-offset)return {};
    const auto value=read(id==27?Space::y:Space::x,physical+offset);if(!value)return {};
    if(id==26)actual.velocityX2F=*value;else if(id==27)actual.releaseVelocityY2F=*value;else actual.noteX2E=*value;
   }
   if(id<36||id>39)return mw::source(id,values,actual,data,random,bend);
   if(!actual.noteX2E)return {};const auto pitch=I(*actual.noteX2E)+std::array<int,4>{{0,5,-5,9}}[id-36]*65536;
   const auto index=(std::uint64_t(pitch)&0xf0000u)>>16;
   const auto value=read(Space::x,(pitch<0?0x48390u:0x48490u)+unsigned(index));if(!value)return {};
   return id<=37?pc::transfer(I(*value)*131072):pc::transfer((2*I(*value)*0x600000)/16);
  };
  if(mw::serviceWithSource(part,expanded,globals,sources,input,matrixResources,policy,provider,scope)!=mw::Status::applied||
     !publish(part,expandedAddress,expanded,globals,sources,original,pending))return false;
  output=pending;return true;
 }
 // Exact C79 dynamic prefix only. Physical fields are loaded lazily from
 // actual canonical X2 when selected; no P37B assigned-LFO tail is executed.
 template<class Read,class Journal>
 bool serviceDynamicMatrix(unsigned partAddress,unsigned expandedAddress,const mw::Resources& matrixResources,
                           const Read& original,Journal& output)const noexcept {
  if(!ready_||partAddress>0xbffff-0xb2)return false;
  const auto enabled=readWord(original,output,Space::x,partAddress+0xb2);if(!enabled)return false;
  if(!*enabled)return true;
  return serviceMatrix(partAddress,expandedAddress,mw::Inputs{},matrixResources,original,output,mw::ServiceScope::dynamicOnly,true);
 }
private:
 static unsigned partY(unsigned part)noexcept{return part+(part>=0x4000?0x169:0);}
 template<class Read,class Journal>
 bool dispatchPublication(const mw::Publication& publication,unsigned partAddress,unsigned expandedAddress,const Read& original,Journal& output)const noexcept {
  auto pending=output;const auto read=[&](Space s,unsigned a)->std::optional<Word>{return readWord(original,pending,s,a);};
  pc::PartSnapshot part;pc::Expanded expanded;mw::Globals globals;mw::SourceWords sources;
  if(!load(partAddress,expandedAddress,read,part,expanded,globals,sources,false))return false;
  Visit<Read,Journal> policy{this,&original,&pending};
  if(mw::dispatch(publication,part,expanded,globals,sources,policy)!=mw::Status::applied||
     !publish(part,expandedAddress,expanded,globals,sources,original,pending,false))return false;
  output=pending;return true;
 }
 template<class Read,class Journal>
 bool receiveWorking(unsigned descriptor,Word rawWord,unsigned partAddress,unsigned expandedAddress,const Read& original,Journal& output)const noexcept {
  const auto finish=[&](const mw::Publication& projected,unsigned r1,unsigned expanded,const Read& read,Journal& writes){return dispatchPublication(projected,r1,expanded,read,writes);};
  return receiveWorkingWith(descriptor,rawWord,partAddress,expandedAddress,original,output,finish);
 }
 template<class Read,class Journal,class Finish>
 bool receiveWorkingWith(unsigned descriptor,Word rawWord,unsigned partAddress,unsigned expandedAddress,const Read& original,Journal& output,Finish&& finish)const noexcept {
  auto pending=output;
  const auto read=[&](Space s,unsigned a)->std::optional<Word>{return readWord(original,pending,s,a);};
  pc::PartSnapshot part;pc::Expanded expanded;mw::Globals globals;mw::SourceWords sources;
  if(!load(partAddress,expandedAddress,read,part,expanded,globals,sources,false))return false;
  globals.notificationMarks.fill(0);globals.savedPartX4=Word(partAddress);globals.savedPartY4=Word(partY(partAddress));
  globals.inputX5=rawWord;
  globals.maskedY5=expandedWord(rawWord);
  if(!store(original,pending,Space::y,0xb4f,Word(descriptor)))return false;
  Visit<Read,Journal> policy{this,&original,&pending};
  constexpr std::array<unsigned,6> cache{{0xb3,0xb5,0xb7,0xbb,0xbd,0xbf}};
  for(unsigned slot=0;slot<6;++slot)if(std::uint32_t(part.readX(int(cache[slot])))==descriptor)
   if(mw::notifyCached(slot,part,expanded,globals,sources,policy)!=mw::Status::applied)return false;
  Word coordinate=rawWord;std::optional<Word> accumulatorWord;
  for(unsigned target=0;target<20;++target){const auto at=0xd5+3*target;
   if(std::uint32_t(part.readX(int(at)))!=descriptor)continue;
   MatrixTarget retained;retained.restore(part.readX(int(at+1)),std::uint32_t(part.readX(int(at+2))));
   const auto changed=retained.replaceBaseWords(part.readY(int(at)),globals.maskedY5);coordinate=changed.coordinate;accumulatorWord=changed.accumulatorWord;
   part.x[0x40+at+1]=retained.high();part.x[0x40+at+2]=mw::wrap(Word(retained.low()));
   part.y[0x40+at]=globals.maskedY5;break;
  }
  if(!publish(part,expandedAddress,expanded,globals,sources,original,pending,false)||
     !finish(mw::Publication{descriptor,coordinate,0,accumulatorWord},partAddress,expandedAddress,original,pending))return false;
  output=pending;return true;
 }
 template<class Read,class Journal> struct Visit {
  const Receiver* owner;const Read* original;Journal* writes;
  bool operator()(const mw::Publication& p,pc::PartSnapshot& part,pc::Expanded& ex,mw::Globals& g,mw::SourceWords& values)const noexcept {
   return owner->callback(p,part,ex,g,values,*original,*writes);
  }
 };
 static Word expandedWord(Word q)noexcept{return pc::transfer((q<0x7e0000?I(q):2*I(q)-0x7e0000)*16777216);}
 bool identity(const ti2_control_receivers::ReceiverWord& incoming)const noexcept {
  const auto b=metadata_.binding(incoming.ordinal);
  return ready_&&incoming.rawWord>=0&&incoming.rawWord<=0x7fffff&&b&&b->descriptor==incoming.binding.descriptor&&b->callback==incoming.binding.callback;
 }
 template<class Read,class Journal> static std::optional<Word> readWord(const Read& original,const Journal& writes,Space s,unsigned at)noexcept {
  if(at>0xbffff)return {};const auto staged=writes.latest(wave_cache::key(s,at));
  const auto value=staged?staged:original(s,at);return value&&pc::word(*value)?value:std::nullopt;
 }
 template<class Read,class Journal> static bool store(const Read& read,Journal& writes,Space s,unsigned at,Word value)noexcept {
  const auto before=readWord(read,writes,s,at);
  return before&&pc::word(value)&&(*before==value||writes.stage(wave_cache::key(s,at),value));
 }
 template<class Read> static bool load(unsigned address,unsigned expandedAddress,const Read& read,
      pc::PartSnapshot& part,pc::Expanded& expanded,mw::Globals& globals,mw::SourceWords& sources,bool withExpanded=true)noexcept {
  if(address<0x40||address>0xbffff-0x128||partY(address)>0xbffff-0x128||(withExpanded&&(expandedAddress<0x20000||expandedAddress>0xbffc5)))return false;
  part.originalR1=address;
  for(unsigned i=0;i<pc::PartSnapshot::count;++i){const auto x=read(Space::x,address-0x40+i),y=read(Space::y,partY(address)-0x40+i);if(!x||!y)return false;part.x[i]=*x;part.y[i]=*y;}
  if(withExpanded)for(unsigned i=0;i<expanded.wordCount;++i){const auto value=read(Space::x,expandedAddress+i);if(!value)return false;expanded.at(i)=*value;}
  constexpr std::array<unsigned,9> addresses{{0x55fe4,0x481a9,0xb4f,5,5,4,4,0xb50,0}};
  const std::array<Word*,8> pointers{{&globals.revision55FE4,&globals.activeSource481A9,&globals.oldSourceXB4F,&globals.inputX5,&globals.maskedY5,&globals.savedPartX4,&globals.savedPartY4,&globals.amountSourceXB50}};
  for(unsigned i=0;i<8;++i){const auto v=read(i==4||i==6?Space::y:Space::x,addresses[i]);if(!v)return false;*pointers[i]=*v;}
  for(unsigned i=0;i<20;++i){const auto v=read(Space::x,0x481ab+i);if(!v)return false;globals.notificationMarks[i]=*v;}
  if(withExpanded)for(unsigned i=0;i<7;++i){const auto v=read(Space::y,7+i);if(!v)return false;sources[i]=*v;}
  return part.valid()&&expanded.valid()&&globals.valid();
 }
 template<class Read,class Journal> static bool publish(const pc::PartSnapshot& part,unsigned expandedAddress,
      const pc::Expanded& expanded,const mw::Globals& globals,const mw::SourceWords& sources,const Read& read,Journal& writes,bool withExpanded=true)noexcept {
  for(unsigned i=0;i<pc::PartSnapshot::count;++i)if(!store(read,writes,Space::x,part.originalR1-0x40+i,part.x[i])||!store(read,writes,Space::y,partY(part.originalR1)-0x40+i,part.y[i]))return false;
  if(withExpanded)for(unsigned i=0;i<expanded.wordCount;++i)if(!store(read,writes,Space::x,expandedAddress+i,expanded.at(i)))return false;
  constexpr std::array<unsigned,8> addresses{{0x55fe4,0x481a9,0xb4f,5,5,4,4,0xb50}};
  const std::array<Word,8> values{{globals.revision55FE4,globals.activeSource481A9,globals.oldSourceXB4F,globals.inputX5,globals.maskedY5,globals.savedPartX4,globals.savedPartY4,globals.amountSourceXB50}};
  for(unsigned i=0;i<8;++i)if(!store(read,writes,i==4||i==6?Space::y:Space::x,addresses[i],values[i]))return false;
  for(unsigned i=0;i<20;++i)if(!store(read,writes,Space::x,0x481ab+i,globals.notificationMarks[i]))return false;
  if(withExpanded)for(unsigned i=0;i<7;++i)if(!store(read,writes,Space::y,7+i,sources[i]))return false;
  return true;
 }
 template<class Read,class Journal> bool callback(const mw::Publication& publication,pc::PartSnapshot& part,
       pc::Expanded& expanded,mw::Globals& globals,mw::SourceWords& sources,const Read& original,Journal& writes)const noexcept {
  const auto q=publication.coordinate;const I aq=publication.accumulatorWord.value_or(q);if(!pc::word(q))return false;
  const auto read=[&](Space s,unsigned a)->std::optional<Word>{return readWord(original,writes,s,a);};
  if(publication.descriptor==0x47b4e||publication.descriptor==0x47b50){
   if(!performanceBinding(publication.descriptor))return false;
   if(publication.descriptor==0x47b4e){if(q<0)return false;const auto bulk=read(Space::y,0x481a6);return bulk&&(*bulk||(store(original,writes,Space::x,0x482c6,Word(part.originalR1))&&store(original,writes,Space::x,publication.descriptor-1,q)));}
   if(!store(original,writes,Space::x,0x47b4f,q)||!store(original,writes,Space::x,0x482c6,Word(part.originalR1)))return false;
   I accumulator=I(expandedWord(q))*8388608;
   if(part.readY(0xf)){const I coordinate=I(pc::transfer(accumulator))*16;const I at=I(0x46a7a)+dsp_lab::runtime::detail::floorShiftI64<24>(coordinate);
    if(at<0||at>=0xbffff)return false;const auto a=read(Space::y,unsigned(at)),b=read(Space::y,unsigned(at)+1);if(!a||!b)return false;
    accumulator=dsp_lab::runtime::interpolateSigned24Accumulator(*a,*b,Word((std::uint64_t(coordinate)&0xffffffu)>>1));
    if(!store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1))))return false;
   }
   const auto scale=accumulator>0?part.readX(-7):part.readY(-7);part.x[0x40-0xa]=pc::transfer(2*I(pc::transfer(accumulator))*scale);return true;
  }
  const auto ordinal=ti2_control_receivers::Metadata::ordinal(publication.descriptor);if(!ordinal||!supports(*ordinal)||q<0||aq<0)return false;
  const auto binding=metadata_.binding(*ordinal);if(!binding)return false;
  const auto x=[&](int at)->Word&{return part.x[unsigned(0x40+at)];};const auto y=[&](int at)->Word&{return part.y[unsigned(0x40+at)];};
  if(matrix_&&(canonical_matrix_routes::sourceSelector(*ordinal)||canonical_matrix_routes::targetSelector(*ordinal))){
   const auto put=[&](Space s,unsigned at,Word value){return store(original,writes,s,at,value);};Visit<Read,Journal> policy{this,&original,&writes};
   return canonical_matrix_routes::apply(*ordinal,q,part,expanded,globals,sources,*matrix_,read,put,policy);
  }
  // P1BD/P1A8 interpolations use LIVE Y curve neighborhoods and restore R4.
  const auto lookup=[&](unsigned base,unsigned scale,bool expand=true)->std::optional<I>{
   const auto coordinate=I(expand?expandedWord(q):q)*scale;const auto at=base+unsigned(coordinate>>24);
   const auto a=read(Space::y,at),b=read(Space::y,at+1);if(!a||!b)return {};
   if(!store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1))))return {};
   return dsp_lab::runtime::interpolateSigned24Accumulator(*a,*b,Word((coordinate&0xffffff)>>1));
  };
  const auto curve=[&](unsigned base,I coordinate,unsigned partShift=0)->std::optional<I>{
   const auto index=dsp_lab::runtime::detail::floorShiftI64<24>(coordinate);const auto at=I(base)+index;
   if(at<0||at>=0xbffff)return {};const auto a=read(Space::y,unsigned(at)),b=read(Space::y,unsigned(at)+1);if(!a||!b)return {};
   if(!store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1)+partShift)))return {};
   return dsp_lab::runtime::interpolateSigned24Accumulator(*a,*b,Word((std::uint64_t(coordinate)&0xffffffu)>>1));
  };
  const auto volumeTables=[&](const std::array<Word,4>& controls)->std::optional<EnvelopeTables>{
   auto tables=resources_.noise.volume;
   for(auto raw:controls){if(raw<0||raw>0x7fffff)return {};
    const auto coordinate=std::uint32_t(std::min<I>(0x7fffff,I(raw)*66052/65536));const auto index=coordinate>>18;
    const auto a=read(Space::y,0x46d05+index),b=read(Space::y,0x46d06+index);if(!a||!b)return {};
    tables.sustain[index]=*a;tables.sustain[index+1]=*b;
   }return tables;
  };
  const auto volumeWord=[&](PartVolumeControls controls)->std::optional<Word>{
   const auto tables=volumeTables({{controls.channelVolumeQ16,controls.patchVolumeQ16,controls.field2aQ16,controls.field29Q16}});
   return tables?partVolumeWord(*tables,controls):std::nullopt;
  };
  const auto bipolar=[&](){return pc::transfer(2*((q<0x7e0000?I(q):2*I(q)-0x7e0000)-0x400000)*16777216);};
  const auto rate=[&](unsigned shift,unsigned partShift=0,Word selected=-1)->bool{
   const auto rawRate=selected<0?q:selected;const auto base=int(shift+partShift);x(base-0x25)=rawRate;const bool envelope=(y(base-0x26)&0x20000)!=0;
   I coordinate=I(0x7f0000-rawRate)*16777216;
   if(!envelope)coordinate=2*I(0x7f0000-rawRate)*0x780000+I(0x80000)*16777216;
   const auto shaped=pc::transfer(coordinate);
   const auto value=curve(0x4696d,I(shaped)*72,partShift+(envelope?shift:0));const auto scale=read(Space::x,0x484b5);
   if(!value||!scale)return false;const auto table=pc::transfer(*value);
   x(base-0x27)=pc::transfer(4*I(table)* *scale*(envelope?2:20));
   return envelope||store(original,writes,Space::x,0x481aa,table);
  };
  struct Sustain {Word coordinate;I value;};
  const auto sustain=[&](I accumulator,unsigned partShift=0)->std::optional<Sustain>{
   const auto raw=pc::transfer(accumulator);const auto coordinate=pc::transfer(accumulator+I(raw)*132096);
   if(coordinate<0)return {};const auto index=unsigned(coordinate)>>18;const auto fraction=Word((unsigned(coordinate)&0x3ffffu)<<5);
   if(index>=32)return {};if(!store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1)+partShift)))return {};
   const auto a=read(Space::y,0x46d05+index),b=read(Space::y,0x46d06+index);if(!a||!b)return {};
   return Sustain{coordinate,dsp_lab::runtime::interpolateSigned24Accumulator(*a,*b,fraction)};
  };
  const auto amplitude=[&]()->bool{
   const auto value=sustain(I(x(0xc))*16777216);if(!value)return false;
   I a=I(value->coordinate)*4194304+I(pc::transfer(value->value))*8388608+I(pc::transfer(value->value))*4194304;
   a=2*I(pc::transfer(a))*x(-1);if(!y(0xd))a*=4;
   a=dsp_lab::runtime::detail::floorShiftI64<1>(a)+16777216;
   const auto positive=pc::transfer(a),negative=pc::transfer(-a);y(0xc)=positive;
   const auto count=read(Space::x,0x49236);if(!count||*count<0||*count>55)return false;
   for(unsigned row=0;row<unsigned(*count);++row){const auto identity=read(Space::x,0x7c+50*row);if(!identity)return false;
    if(std::uint32_t(*identity)==part.originalR1){const auto before=read(Space::y,0x73+50*row);if(!before||!store(original,writes,Space::y,0x73+50*row,*before>=0?positive:negative))return false;}}
   globals.revision55FE4=pc::transfer((I(globals.revision55FE4)+0x201)*16777216);return true;
  };
  const auto modernContext=[&]()->std::optional<unsigned>{
   unsigned context=std::uint32_t(x(0x126))&0xffffffu;
   if(context){
    const auto active=read(Space::x,0x54133);if(!active)return {};
    if(context==0x1f38){if(!store(original,writes,Space::x,0x54132,*active))return {};}
    else {if(!store(original,writes,Space::x,0x54132,Word(context)))return {};if(context==(std::uint32_t(*active)&0xffffffu))context=0x1f38;}
    const auto v=read(Space::x,context+2);if(!v||!store(original,writes,Space::x,0x54136,*v))return {};
   }
   const auto current=read(Space::x,0x54132),active=read(Space::x,0x54133),offset=read(Space::x,context+0x27);
   if(!current||!active||!offset)return {};return *current==*active?0u:std::uint32_t(*offset)&0xffffffu;
  };
  const auto modernStore=[&](unsigned address,Word value,bool saveR1)->bool{
   if(saveR1&&!store(original,writes,Space::y,0x34,Word(part.originalR1)))return false;
   const auto offset=modernContext();return offset&&address<=0xbffff-*offset&&store(original,writes,Space::x,address+*offset,value);
  };
  switch(*ordinal){
  case 113:case 258:{if(binding->callback!=(*ordinal==113?0x50ddfu:0x50de3u))return false;
   const unsigned shift=*ordinal==113?0:0x1b;const I expanded=*ordinal==113?(q<0x7e0000?I(q):2*I(q)-0x7e0000):I(q);
   const auto word=pc::transfer(expanded*16777216);
   if(*ordinal==113&&!modernStore(0x5668f,word,true))return false;
   const auto value=sustain(expanded*16777216+I(word)*6291456,shift);if(!value)return false;
   x(int(shift)+0x63)=pc::transfer(I(value->coordinate)*4194304+I(pc::transfer(value->value))*12582912);
   y(int(shift)+0x63)=pc::transfer(4*I(0x7f0000-word)*16777216);return true;}
  case 114:case 263:{if(binding->callback!=(*ordinal==114?0x50e66u:0x50e6au))return false;
   const unsigned shift=*ordinal==114?0:0x1b;
   if(*ordinal==114){const auto scale=read(Space::y,0x45);if(!scale)return false;const auto v=pc::transfer(2*I(q)*0x22220);
    const auto accumulator=std::min<I>(2*I(v)* *scale,I(0x7fc0)*16777216);
    if(!modernStore(0x56690,pc::transfer(accumulator*128),true))return false;}
   const auto rate=read(Space::x,0x484b6);if(!rate)return false;I accumulator=8*I(q)* *rate;
   x(int(shift)+0x65)=pc::transfer(accumulator);if(x(int(shift)+0x6a))return true;
   accumulator=std::min<I>(accumulator,I(y(int(shift)+0x65))*16777216);x(int(shift)+0x66)=pc::transfer(accumulator);
   const auto marker=read(Space::x,0x46d94);if(!marker)return false;
   if(I(y(int(shift)+0x6f))+*marker)y(int(shift)+0x66)=pc::transfer(accumulator);
   const auto coefficient=pc::transfer(2*I(x(int(shift)+0x69))*0x19999a);
   y(int(shift)+0x69)=pc::transfer(2*I(x(int(shift)+0x66))*coefficient);return true;}
  case 116:case 260:{if(binding->callback!=(*ordinal==116?0x50ea9u:0x50ea7u))return false;const unsigned shift=*ordinal==116?0:0x1b;
   x(int(shift)+0x71)=q;const auto base=std::uint32_t(y(int(shift)+0x70))&0xffffffu;
   const auto value=curve(base,I(expandedWord(q))*16,shift);if(!value)return false;const auto word=pc::transfer(*value);
   x(int(shift)+0x70)=pc::transfer(2*I(word)*word);return rate(0x87,shift,expandedWord(q));}
  case 261:{if(binding->callback!=0x50eaf)return false;constexpr unsigned shift=0x1b;y(0x72+shift)=q;
   const I input=I(0x800000)-aq;const auto expanded=pc::transfer((input<0x7e0000?input:2*input-0x7e0000)*16777216);
   const auto first=curve(0x48481,I(expanded)*8,shift);if(!first)return false;
   const auto second=curve(std::uint32_t(y(0x70+shift))&0xffffffu,I(pc::transfer(*first))*16,shift);if(!second)return false;
   x(0x72+shift)=pc::transfer(2*I(pc::transfer(*second))*0x7f0000+I(0x40000)*16777216);
   const auto shape=q>0x50000?0x10000:q;const auto wave=read(Space::y,0x46992+(unsigned(shape)>>16));if(!wave)return false;
   x(0x61+shift)=*wave;return true;}
  case 119:case 262:{if(binding->callback!=(*ordinal==119?0x50ec9u:0x50ebeu))return false;const unsigned shift=*ordinal==119?0:0x1b;
   if(*ordinal==119&&!modernStore(0x56695,q,true))return false;
   I accumulator=4*I(q)*0x600000-I(0x600000)*16777216;const bool highpass=accumulator>0;
   if(!highpass)accumulator+=I(0x800000)*16777216;if(shift)accumulator+=I(0xc0000)*16777216;
   const auto rate=read(Space::x,0x484b7);if(!rate)return false;const auto control=pc::transfer(std::max<I>(0,accumulator+I(*rate)*16777216));
   const auto position=dsp_lab::runtime::detail::floorShiftI64<8>(2*I(control)*0x1f00);
   const unsigned at=0x46cc1+2*unsigned(position>>24);std::array<Word,4> table{};
   for(unsigned i=0;i<4;++i){const auto value=read(Space::y,at+i);if(!value)return false;table[i]=*value;}
   const auto fraction=Word((std::uint64_t(position)&0xffffffu)>>1);
   const I first=I(table[0])*16777216+2*I(fraction)*pc::transfer((I(table[2])-table[0])*16777216);
   const I second=I(table[1])*16777216+2*I(fraction)*pc::transfer((I(table[3])-table[1])*16777216);
   y(int(shift)+0x6e)=pc::transfer(2*(highpass?first:second));
   y(int(shift)+0x6d)=pc::transfer(2*(highpass?-first:second));y(int(shift)+0x6c)=pc::transfer(2*(first-second));return true;}
  case 5:{if(binding->callback!=0x4fbb0)return false;const auto value=lookup(0x46a88,16,false);if(!value)return false;x(-0xc)=pc::transfer(*value);return true;}
  case 76:case 86:if(binding->callback!=(*ordinal==76?0x4fc65u:0x4fc56u))return false;x(*ordinal==76?7:2)=bipolar();return true;
  case 229:if(binding->callback!=0x50766||!modernStore(0x566a0,q,true))return false;y(0x34)=pc::transfer(I(q)*8388608+I(0x400000)*16777216);return true;
  case 93:{if(binding->callback!=0x4fbd1)return false;x(-9)=pc::transfer(2*(aq-0x400000)*16777216);x(-8)=pc::transfer((I(x(-9))+y(-9))*16777216);
   const auto count=read(Space::x,0x49236);if(!count||*count<0||*count>55)return false;
   for(unsigned lane=0;lane<2;++lane){const auto raw=lane?y(0x17):x(0x17);const I e=raw<0x7e0000?I(raw):2*I(raw)-0x7e0000;
    const auto centered=pc::transfer((e-0x400000)*16777216);const auto coefficient=pc::transfer(4*I(centered)*0x44a000);
    const auto offset=pc::transfer(I(y(0x22))*16777216-I(x(-8))*8388608);
    globals.revision55FE4=pc::transfer((I(globals.revision55FE4)+0x201)*16777216);
    for(unsigned row=0;row<2*unsigned(*count);++row){const auto identity=read(Space::x,0x7c+50*row);if(!identity)return false;
     if(std::uint32_t(*identity)==part.originalR1){const auto note=read(Space::x,0x7e +50*row);if(!note)return false;const auto distance=pc::transfer((I(*note)-offset)*16777216);
      if(!store(original,writes,Space::y,0x45c80+0x3b*row+(lane?0x12:0x14),pc::transfer(4*I(coefficient)*distance)))return false;}}
    y(lane?0x15:0x14)=coefficient;
   }return true;}
  case 34:if(binding->callback!=0x4fcc1)return false;x(0xc)=q;return amplitude();
  case 36:{if(binding->callback!=0x4fc9a)return false;const auto value=sustain(2*I(q)*16777216);if(!value)return false;
   x(-1)=dsp_lab::runtime::floorShiftClampI64x2<26,24>({dsp_lab::runtime::detail::floorShiftI64<1>(value->value)+I(value->coordinate)*8388608,0})[0];
   y(0x26)=q;
   if(x(0x25)){const auto coordinate=std::max<I>(0,2*I(q-0x400000));const auto a=curve(0x4541c,coordinate*16),b=curve(unsigned(y(0x24))&0xffffffu,coordinate*16);if(!a||!b)return false;x(0x26)=pc::transfer(*a);x(0x27)=pc::transfer(*b);}
   else x(0x26)=x(0x27)=0x7fffff;
   const auto amount=y(-1);const unsigned selector=amount<0?1:2;
   const auto ax=read(Space::x,0xb2a),by=read(Space::y,0xb2a),sx=read(Space::x,0xb2a+selector),sy=read(Space::y,0xb2a+selector);
   if(!ax||!by||!sx||!sy)return false;
   const auto a=I(*ax)*16777216+2*I(*sx)*amount;
   const auto b=I(*by)*16777216+2*I(*sy)*amount;
   x(0)=pc::transfer(2*I(x(-1))*pc::transfer(a));y(0)=pc::transfer(2*I(x(-1))*pc::transfer(b));return amplitude();}
  case 50:{if(binding->callback!=0x4fced)return false;const auto value=sustain(I(q)*16777216);if(!value)return false;
   const auto coefficientAccumulator=I(value->coordinate)*4194304+I(pc::transfer(value->value))*12582912;auto coefficient=pc::transfer(coefficientAccumulator);
   if(!coefficientAccumulator){const auto bulk=read(Space::y,0x481a6);if(!bulk)return false;if(!*bulk&&x(0x118))coefficient=-1;}
   const auto old=x(0xd);x(0xd)=coefficient;if(old)return true;
   const auto paused=read(Space::y,0x545fd);if(!paused)return false;if(*paused)return true;
   const auto count=read(Space::x,0x49236);if(!count||*count<0||*count>55)return false;
   for(unsigned row=0;row<unsigned(*count);++row){const unsigned at=0x50+50*row;const auto marker=read(Space::x,at+0x26),initial=read(Space::x,at+0x18);if(!marker||!initial)return false;
    if(!store(original,writes,Space::x,at+0x26,mw::wrap(Word(std::uint32_t(*marker)|0x400000u))))return false;
    for(unsigned offset:{0x15u,0x16u})if(!store(original,writes,Space::x,at+offset,*initial)||!store(original,writes,Space::y,at+offset,*initial))return false;
    if(!store(original,writes,Space::x,at+0x23,*initial))return false;
   }return true;}
  case 10:{if(binding->callback!=0x504ed)return false;
   if(y(0x2b)&1){const auto bulk=read(Space::y,0x481a6);if(!bulk)return false;if(*bulk)return true;}
   y(0x2b)=Word(std::uint32_t(bipolar())&0xfffffeu);y(0x2b)=mw::wrap(y(0x2b));return true;}
  case 163:if(binding->callback!=0x4fd72)return false;x(0xf)=q;return true;
  case 37:{if(binding->callback!=0x4fe8d)return false;
   const auto shaped=pc::transfer(aq*16777216+I(q)*132096);const auto value=curve(0x46d05,64*I(shaped));if(!value)return false;
   const auto term=I(pc::transfer(*value))*16777216;
   const auto a=I(shaped)*4194304+dsp_lab::runtime::detail::floorShiftI64<1>(term)+dsp_lab::runtime::detail::floorShiftI64<2>(term);
   x(0x13)=dsp_lab::runtime::floorShiftClampI64x2<27,24>({a,0})[0];return true;}
  case 39:if(binding->callback!=0x4fe92)return false;y(0x13)=q;return true;
  case 164:{if(binding->callback!=0x4fde7)return false;const auto tables=volumeTables({{q,q,q,q}});if(!tables)return false;
   const auto value=channelVolumeAccumulator(*tables,q);if(!value)return false;
   const auto shaped=pc::transfer(I(q)*66052*256);x(0x12)=dsp_lab::runtime::floorShiftClampI64x2<25,24>({*value+I(shaped)*16777216,0})[0];
   return store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1)));}
  case 140:{if(binding->callback!=0x4fd42)return false;x(0xe)=q;const auto mode=y(0xe);
   x(-5)=y(-5)=x(8)=y(8)=y(0x10)=0;
   if(mode==0x40000){y(0x10)=q;return true;}
   if(mode>0){if(mode<=0x20000)x(8)=q;if(mode>=0x20000)y(8)=q;return true;}
   I a=I(q)*8388608+I(0x400000)*16777216;if(a>=I(0x7e0000)*16777216)a=2*a-I(0x7e0000)*16777216;
   const auto value=curve(0x46a91,I(pc::transfer(a))*32);if(!value)return false;
   const auto coefficient=dsp_lab::runtime::floorShiftClampI64x2<26,24>({*value,0})[0];
   if(mode<=-65536)x(-5)=coefficient;if(mode>=-65536)y(-5)=coefficient;return true;}
  case 186:case 213:{if(binding->callback!=(*ordinal==186?0x505abu:0x50b64u))return false;const auto amount=bipolar();const unsigned base=*ordinal==186?0xb43:0xb4b;
   const auto ax=read(Space::x,base),by=read(Space::y,base),sx=read(Space::x,base+(amount<0?1:2)),sy=read(Space::y,base+(amount<0?1:2));
   if(!ax||!by||!sx||!sy)return false;const auto a=I(*ax)*16777216+2*I(*sx)*amount,b=I(*by)*16777216+2*I(*sy)*amount;
   if(*ordinal==186){x(0x30)=pc::transfer(a);x(0x31)=pc::transfer(b);}else{x(0x4d)=dsp_lab::runtime::floorShiftClampI64x2<26,24>({a,0})[0];y(0x4d)=pc::transfer(b);}return true;}
  case 220:if(binding->callback!=0x5097f)return false;y(0x3d)=expandedWord(q);return true;
  case 221:if(binding->callback!=0x50978)return false;x(0x3e)=q;return true;
  case 222:if(binding->callback!=0x5097a)return false;y(0x3e)=pc::transfer(2*I(q)*0x500000);return true;
  case 328:return binding->callback==0x56c90&&modernStore(0x566a1,expandedWord(q),false);
  case 106:return binding->callback==0x50c7a&&modernStore(0x566ab,q,true)&&rate(0x7b);
  case 214:return binding->callback==0x50b9c&&rate(0x6d);
  case 107:case 108:{if(binding->callback!=(*ordinal==107?0x50c4du:0x50c43u))return false;
   const auto depth=*ordinal==107?q:y(0x5b);
   if(*ordinal==108){if(!modernStore(0x566ae,q,true))return false;x(0x5a)=pc::transfer(I(0x800000-q)*16777216);}
   if(!modernStore(0x566ac,depth,true))return false;const auto coefficient=pc::transfer(I(0x7fffff-x(0x5a))*16777216);
   y(0x5b)=depth;x(0x5b)=pc::transfer(2*I(depth)*coefficient);return true;}
  case 109:{if(binding->callback!=0x50c5c||!modernStore(0x566af,q,true))return false;const auto amount=pc::transfer(2*I(q-0x400000)*16777216);
   y(0x5a)=pc::transfer(2*I(amount)*0x7d0000);return true;}
  case 215:case 216:{if(binding->callback!=(*ordinal==215?0x50b7eu:0x50b79u))return false;
   const auto depth=*ordinal==215?q:y(0x4c);if(*ordinal==216)x(0x4b)=q;
   const auto coefficient=pc::transfer(I(0x7fffff-x(0x4b))*16777216);y(0x4c)=depth;x(0x4c)=pc::transfer(2*I(depth)*coefficient);return true;}
  case 217:{if(binding->callback!=0x50b8b)return false;const auto amount=pc::transfer(2*(aq-0x400000)*16777216);
   x(0x4e)=y(0x4e)=pc::transfer(2*I(amount)*0x780000);return true;}
  case 218:if(binding->callback!=0x50b95)return false;y(0x4b)=pc::transfer(2*I(0x800000-q)*0x500000);return true;
  case 293:case 313:case 298:case 318:case 300:case 320:{
   const unsigned address=*ordinal==293?0x56685:*ordinal==313?0x5668a:*ordinal==298?0x56686:*ordinal==318?0x5668b:*ordinal==300?0x56688:0x5668d;
   const unsigned callback=*ordinal==293?0x5665c:*ordinal==313?0x56661:*ordinal==298?0x56666:*ordinal==318?0x5666b:*ordinal==300?0x5667a:0x5667f;
   return binding->callback==callback&&modernStore(address,q,false);}
  case 277:case 279:case 280:case 281:{
   const unsigned address=*ordinal==277?0x5669a:*ordinal==279?0x5669c:*ordinal==280?0x5669d:0x5669e;
   const unsigned callback=*ordinal==277?0x57702:*ordinal==279?0x5770c:*ordinal==280?0x57717:0x57722;
   return binding->callback==callback&&modernStore(address,*ordinal==279||*ordinal==280?expandedWord(q):q,false);}
  case 115:if(binding->callback!=0x50ea2||!modernStore(0x56694,q,true))return false;y(0x6a)=q;return true;
  case 117:{if(binding->callback!=0x50e9a||!modernStore(0x56697,q,true))return false;x(0x69)=q;
   const auto coefficient=pc::transfer(2*I(q)*0x19999a);y(0x69)=pc::transfer(2*I(x(0x66))*coefficient);return true;}
  case 265:if(binding->callback!=0x50e9f)return false;y(0x85)=q;return true;
  case 27:{if(binding->callback!=0x4fc86)return false;const auto a=lookup(0x46ab7,8);if(!a)return false;y(-0xc)=expandedWord(q);x(0xa)=pc::transfer(*a);return true;}
  case 29:case 74:case 75:{const unsigned callback=*ordinal==29?0x4fc3a:*ordinal==74?0x4fc3d:0x4fc40;
   if(binding->callback!=callback)return false;const auto a=lookup(0x46a91,32);if(!a)return false;
   (*ordinal==29?y(2):*ordinal==74?x(-6):y(-6))=pc::transfer(*a);return true;}
  case 30:case 87:{if(binding->callback!=(*ordinal==30?0x4fc8eu:0x4fc91u))return false;const auto a=lookup(0x4847d,16);if(!a)return false;
   (*ordinal==30?y(0xa):x(0xb))=pc::transfer(*a);return true;}
  case 78:{if(binding->callback!=0x50291)return false;const auto a=lookup(0x46c98,16,false);if(!a)return false;x(0x23)=pc::transfer(*a);return true;}
  case 170:if(binding->callback!=0x4fad5)return false;y(-0xf)=pc::transfer(2*I(q)*0x65a1cb);return true;
  case 171:{if(binding->callback!=0x4fadb)return false;I value=std::clamp<I>(q,0x100000,0x700000)-0x400000,octave=0;
   while(value>=0xc0000){value-=0xc0000;octave+=0xc0000;}while(value<0){value+=0xc0000;octave-=0xc0000;}
   const auto index=unsigned(value)>>16;const auto fraction=Word((unsigned(value)&0xffffu)<<7);
   const auto first=read(Space::y,0x59280+index),second=read(Space::y,0x59281+index);if(!first||!second)return false;
   const auto a=dsp_lab::runtime::interpolateSigned24Accumulator(*first,*second,fraction)+octave*16777216;
   x(-0xe)=pc::transfer(2*a);return true;}
  case 172:case 505:{if(binding->callback!=(*ordinal==172?0x4fafcu:0x4fba4u))return false;const auto a=lookup(0x46a7f,16,false);if(!a)return false;
   y(*ordinal==172?-0xe:-8)=*ordinal==172?pc::transfer(*a):dsp_lab::runtime::floorShiftClampI64x2<25,24>({*a,0})[0];return true;}
  case 130:{if(binding->callback!=0x51834)return false;I value=aq<0x1000000?(aq&0xff0000):aq;if(!value)value=2;x(0x9f)=pc::transfer((value|1)*16777216);return true;}
  case 133:if(binding->callback!=0x51840)return false;x(0x9f)|=1;y(0x9f)=q;return true;
  case 134:if(binding->callback!=0x51849)return false;x(0xa0)=pc::transfer(aq*4194304+I(0x400000)*16777216);x(0x9f)|=1;y(0xa0)=pc::transfer(I(0x400000)*16777216-aq*4194304);return true;
  case 1:case 2:case 3:case 4:case 6:case 8:case 9:case 12:case 13:case 14:case 15:case 16:case 65:case 66:{
   if(binding->callback!=(*ordinal==65||*ordinal==66?0x519b4u:0x519b5u))return false;const auto bulk=read(Space::y,0x481a6);if(!bulk)return false;
   return *bulk||(store(original,writes,Space::x,0x482c6,Word(part.originalR1))&&store(original,writes,Space::x,publication.descriptor-1,q));}
  case 7:case 11:{
   if(binding->callback!=(*ordinal==7?0x5049au:0x504a5u))return false;
   const auto bulk=read(Space::y,0x481a6);if(!bulk)return false;if(*ordinal==7&&*bulk)return true;
   if(!store(original,writes,Space::x,0x482c6,Word(part.originalR1)))return false;
   if(!y(0x2a))return true;const auto enabled=read(Space::x,0x48101);if(!enabled)return false;if(!*enabled)return true;
   x(*ordinal==7?0x28:0x29)=*ordinal==11&&*bulk?0x7f0000:q;
   const auto value=volumeWord({x(0x28),y(0x28),x(0x2a),x(0x29),(std::uint32_t(x(0x2e))&0x400000u)!=0});
   if(!value)return false;y(0x29)=*value;x(0x2b)=0x200000;x(0x34)=0x200000;return store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1)));}
  case 40:case 41:{if(binding->callback!=(*ordinal==40?0x4fec3u:0x4fec6u))return false;
   if(*ordinal==40)x(0x14)=q;else x(0x16)=q;
   I result=I(x(0x16))*16777216;if(y(0x16)){
    if(!store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1))))return false;
    // The lookup coordinate is Xpart16, including when entry40 supplied X14.
    const auto coordinate=I(expandedWord(x(0x16)))*16;const auto at=0x4847d+unsigned(coordinate>>24);
    const auto a=read(Space::y,at),b=read(Space::y,at+1);if(!a||!b)return false;
    result=dsp_lab::runtime::interpolateSigned24Accumulator(*a,*b,Word((coordinate&0xffffff)>>1))+I(x(0x14))*16777216;}
   x(0x15)=pc::transfer(result);return true;}
  case 42:if(binding->callback!=0x4ff0b)return false;x(0x1b)=q;return true;
  case 43:if(binding->callback!=0x4ff0d)return false;y(0x1b)=q;return true;
  case 44:case 45:{if(binding->callback!=(*ordinal==44?0x4fee7u:0x4fef7u))return false;
   const auto a=lookup(0x4848a,8);if(!a)return false;auto result=*a+16777216;
   auto& value=*ordinal==44?x(0x18):y(0x18);if(value<0)result=-result;value=pc::transfer(result);return true;}
  case 48:case 77:case 88:case 89:case 90:{
   const auto expected=*ordinal==48?0x4ff18u:*ordinal==77?0x4ff15u:*ordinal==88?0x4ff05u:*ordinal==89?0x4ff08u:0x504fdu;
   if(binding->callback!=expected)return false;const auto a=lookup(*ordinal==48?0x48486:0x4847d,16);if(!a)return false;
   auto& value=*ordinal==48?x(0x1e):*ordinal==77?x(0x1d):*ordinal==88?x(0x1a):*ordinal==89?y(0x1a):x(0x2d);value=pc::transfer(*a);return true;}
  case 506:if(binding->callback!=0x50500)return false;y(0x2d)=pc::transfer(I(q)*66052*256);return true;
  case 91:{if(binding->callback!=0x504b3)return false;y(0x28)=q;
   const auto value=volumeWord({x(0x28),y(0x28),x(0x2a),x(0x29),(std::uint32_t(x(0x2e))&0x400000u)!=0});
   if(!value)return false;y(0x29)=*value;x(0x2b)=0x200000;x(0x34)=0x200000;return store(original,writes,Space::y,0x4847a,Word(partY(part.originalR1)));}
  case 105:{if(binding->callback!=0x50c66)return false;const auto amount=pc::transfer(2*((q<0x7e0000?I(q):2*I(q)-0x7e0000)-0x400000)*16777216);
   const auto ax=read(Space::x,0xb4b),by=read(Space::y,0xb4b),sx=read(Space::x,amount<0?0xb4c:0xb4d),sy=read(Space::y,amount<0?0xb4c:0xb4d);
   if(!ax||!by||!sx||!sy)return false;x(0x5c)=pc::transfer(I(*ax)*16777216+2*I(*sx)*amount);y(0x5c)=pc::transfer(I(*by)*16777216+2*I(*sy)*amount);return true;}
  default:break;
  }
  // CB4 keeps A's extension through a sustain-slope callback. Its opposing
  // distance can be negative, so lookup the actual preceding Y neighborhood;
  // a saturated normalized endpoint would select a different coefficient.
  if(publication.accumulatorWord&&aq!=q){const auto* envelope=pc::receiver(*ordinal);
   if(envelope&&envelope->stage==3){if(binding->callback!=envelope->callback)return false;const auto bank=envelope->bank;
    Word coefficient=0;
    if(aq!=0x400000){const bool low=aq<0x400000;const auto distance=pc::transfer(2*(low?aq:I(0x800000)-aq)*16777216);
     const auto value=curve(0x4696d,I(distance)*72,6*bank);const auto scale=read(Space::x,0x484b5);if(!value||!scale)return false;
     coefficient=pc::transfer(I(pc::transfer(*value))* *scale*(low?-2:1));part.y[6*bank+2]=low?0x100:0x7f0000;
    }
    part.x[6*bank+2]=coefficient;if(*ordinal==57)x(0x94)=q;
    if(!store(original,writes,Space::x,0x481aa,0x400000))return false;
    const auto bulk=read(Space::y,0x481a6);if(!bulk)return false;if(*bulk)return true;
    return store(original,writes,Space::x,0xb18,coefficient)&&store(original,writes,Space::y,0xb18,part.y[6*bank+2])&&
     store(original,writes,Space::x,0xb16,coefficient>0?-0x1000:0x800)&&store(original,writes,Space::y,0xb16,part.y[6*bank+1]);
   }
  }
  // Existing qualified primary/LFO/envelope receivers use ephemeral views of
  // ALL canonical physical rows; only their resulting changes are journaled.
  matrix_primary::Physical physical;ms::Globals receiverGlobals;
  const auto count=read(Space::x,0x49236),scratch=read(Space::y,0x4847a);
  if(!count||*count<1||*count>55||!scratch)return false;physical.count=unsigned(*count);physical.interpolationY4847A=*scratch;
  for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i){const auto a=read(Space::x,0x50+50*row+i),b=read(Space::y,0x50+50*row+i);if(!a||!b)return false;physical.rows[row].x[i]=*a;physical.rows[row].y[i]=*b;}
  constexpr std::array<unsigned,5> a{{0x484b5,0x481aa,0x4923a,0x53eb7,0x53eb8}};
  std::array<Word*,5> v{{&receiverGlobals.rate484B5,&receiverGlobals.notification481AA,&receiverGlobals.key4923A,&receiverGlobals.tempoHi53EB7,&receiverGlobals.tempoLo53EB8}};
  for(unsigned i=0;i<5;++i){const auto value=read(Space::x,a[i]);if(!value)return false;*v[i]=*value;}
  for(unsigned i=0;i<8;++i){const auto a0=read(Space::x,0xb12+i),b=read(Space::y,0xb12+i);if(!a0||!b)return false;receiverGlobals.shared[i]={*a0,*b};}
  ms::Receiver owner;if(!owner.initialize(resources_.sources,metadata_,physical,receiverGlobals)||!owner.applyWith(publication,part,expanded,globals,sources,
       canonical_control_tables::Primary<decltype(read)>{{&read}},canonical_control_tables::Lfo<decltype(read)>{{&read}},canonical_control_tables::Envelope<decltype(read)>{{&read}}))return false;
  if(!store(original,writes,Space::y,0x4847a,owner.physical().interpolationY4847A)||!store(original,writes,Space::x,0x481aa,owner.globals().notification481AA))return false;
  for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i)if(!store(original,writes,Space::x,0x50+50*row+i,owner.physical().rows[row].x[i])||!store(original,writes,Space::y,0x50+50*row+i,owner.physical().rows[row].y[i]))return false;
  for(unsigned i=0;i<8;++i)if(!store(original,writes,Space::x,0xb12+i,owner.globals().shared[i].coefficient)||!store(original,writes,Space::y,0xb12+i,owner.globals().shared[i].target))return false;
  return true;
 }
 Resources resources_{};ti2_control_receivers::Metadata metadata_{};std::optional<mw::Resources> matrix_{};bool ready_=false;
};
// Value-owned source-initializer C79 provider. The qualified destination
// catalog leaves R3/R6 and M0/M1/M5/M6 unchanged; this boundary does not promise
// callback R2/R5/accumulators. Source initialization restores its own X/Y0/2/L3.
// The policy is copied with the outer transaction and retains no bank reader.
class DynamicMatrixOwner final {
public:
 bool initialize(const Receiver& receiver,const mw::Resources& matrix)noexcept {
  if(!receiver.initialized()||!matrix.valid())return false;receiver_=receiver;matrix_=matrix;ready_=true;return true;
 }
 // Immutable resources borrowed only for one executing control visit. The
 // canonical voice producer shares this binding with source initialization.
 const Receiver* receiver()const noexcept{return ready_?&receiver_:nullptr;}
 const mw::Resources* resources()const noexcept{return ready_?&matrix_:nullptr;}
 template<class Read,class Journal,class Context>
 bool operator()(unsigned part,unsigned actualPartY,unsigned physical,unsigned expanded,
                 const Read& read,Journal& writes,Context&)const noexcept {
  if(!ready_||actualPartY!=part+(part>=0x4000?0x169:0)||physical>0xbffff)return false;
  return receiver_.serviceDynamicMatrix(part,expanded,matrix_,read,writes);
 }
private:
 Receiver receiver_{};mw::Resources matrix_{};bool ready_=false;
};
} // namespace virion::ti2::canonical_control
