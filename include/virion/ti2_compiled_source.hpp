#pragma once
#include "ti2_descriptor_compiler.hpp"
#include "ti2_canonical_wave_source.hpp"
#include "ti2_grain_word_source.hpp"
#include "ti2_character_graph.hpp"
#include "ti2_hypersaw_word_source.hpp"

namespace virion::ti2::compiled_source {
namespace h=hypersaw_word;namespace d=descriptor_compiler;namespace s=canonical_wave;namespace w=wavetable_word;namespace rt=dsp_lab::runtime;
using Word=s::Word;using I=s::I;using Space=s::Space;using Journal=s::Journal;
enum class Status {applied,invalidInput,missingWord,capacity,unsupportedNode,ownerMismatch};
inline Status status(s::Status value)noexcept{return value==s::Status::applied?Status::applied:value==s::Status::missingWord?Status::missingWord:value==s::Status::capacity?Status::capacity:Status::invalidInput;}
struct Result {unsigned model=0,source=0,output=0,frames=0,offset=0,nodes=0;};
// Execute a compiled source invocation using its real constructor records.
// Control ports, persistent state, scratch vectors, phase prefetches and shared
// RNG all remain in the canonical banks. The manifest carries provenance and
// source ownership; it does not supply captured state or fabricated buffers.
template<class Read> Status process(const d::Emission& emission,unsigned source,const Read& read,Journal& writes,Result& result)noexcept {
 if(source>=emission.sourceCount||emission.nodeCount>emission.nodes.size()||emission.sourceCount>emission.sources.size())return Status::invalidInput;
 const auto& invocation=emission.sources[source];
 if(!invocation.completed||invocation.firstNode>emission.nodeCount||invocation.nodeCount>emission.nodeCount-invocation.firstNode)return Status::invalidInput;
 if(invocation.model>7)return Status::invalidInput;
 auto pending=writes;s::Access<Read> a{read,pending};
 const auto frames=a.read(Space::y,0x22),offset=a.read(Space::y,0x27),one=a.read(Space::y,0x16);
 if(!frames||!offset||!one)return status(a.status);
 if(*frames<2||*frames>512||(unsigned(*frames)&(unsigned(*frames)-1))||*offset<0||*one!=1)return Status::invalidInput;
 Result out{invocation.model,source,0,unsigned(*frames),unsigned(*offset),0};
 const auto canonical=[&](Space bank,unsigned at)noexcept{return a.read(bank,at);};
 h::Resources hyper;
 if(invocation.model==1){
  const auto load=[&](auto& row,unsigned base){for(unsigned i=0;i<row.size();++i){const auto value=a.read(Space::y,base+i);if(!value)return false;row[i]=*value;}return true;};
  if(!load(hyper.exponential,0x5ba8a)||!load(hyper.distribution,0x59377)||!load(hyper.density,0x59372)||!load(hyper.spread,0x5bc41)||!load(hyper.subMix,0x5bbfd)||!load(hyper.pairedGain,0x5bb36)||!load(hyper.pitchWarp,0x59280)||!load(hyper.impulse,0x583d4-127))return status(a.status);
  const auto scale=a.read(Space::x,0x5ccaa);if(!scale)return status(a.status);hyper.spreadScaleX5CCAA=*scale;
 }
 const auto geometry=[&]()->std::optional<h::Geometry>{const auto pairs=a.read(Space::y,0x1a),head=a.read(Space::y,0x1b),quarter=a.read(Space::y,0x1e),duration=a.read(Space::y,0x23);if(!pairs||!head||!quarter||!duration)return {};h::Geometry value{out.frames,out.offset,unsigned(*pairs),*head,*quarter};if(!value.valid()||*duration!=Word(out.frames*128u))return {};return value;};
 const auto loadAudio=[&](unsigned base,h::Buffer& buffer){for(unsigned i=0;i<buffer.size();++i){const auto value=a.read(Space::x,base+i);if(!value)return false;buffer[i]=*value;}return true;};

 for(unsigned index=invocation.firstNode;index<invocation.firstNode+invocation.nodeCount;++index){
  const auto& node=emission.nodes[index];if(node.source!=source||node.stop||!node.hasRuntime)return Status::unsupportedNode;
  const auto recipe=d::constructor(node.constructor);if((!recipe&&node.constructor!=0x54dfe)||(recipe&&recipe->count!=node.count)||node.count>40||node.arguments!=node.record+1||node.arguments+node.count>0xbffff)return Status::invalidInput;
  const auto runtime=a.read(Space::x,node.record);if(!runtime)return status(a.status);if(*runtime!=node.runtime)return Status::invalidInput;
  std::array<Word,40> args{};for(unsigned i=0;i<node.count;++i){const auto value=a.read(Space::x,node.arguments+i);if(!value)return status(a.status);args[i]=*value;}
  const auto pointer=[&](unsigned i){return unsigned(args[i])&0xffffffu;};
  const auto control=[&](unsigned i)noexcept{return a.read(Space::x,pointer(i));};
  switch(node.constructor){
  case 0x5678c:{
   if(invocation.model!=0)return Status::invalidInput;
   const auto half=a.read(Space::y,0x25);if(!half)return status(a.status);if(*half!=*frames/2)return Status::invalidInput;
   // P56798 prefetches two Y words and reads two final words even after
   // writing the last pair. X:C00 is the compiler binding stack, not audio.
   unsigned input=pointer(0)+out.offset,output=pointer(1)+out.offset;
   auto first=a.read(Space::y,input++),second=a.read(Space::y,input++);if(!first||!second)return status(a.status);
   for(unsigned i=0;i<out.frames/2;++i){const auto nextFirst=a.read(Space::y,input++);if(!nextFirst||!a.put(Space::x,output++,*first))return status(a.status);const auto nextSecond=a.read(Space::y,input++);if(!nextSecond||!a.put(Space::x,output++,*second))return status(a.status);first=nextFirst;second=nextSecond;}
   out.output=pointer(1);break;
  }
  case 0x59228:case 0x59254:{
   const auto pitch=control(0),rate=a.read(Space::y,0x43),unity=a.read(Space::y,0x17);if(!pitch||!rate||!unity)return status(a.status);
   std::array<Word,65> exponential{};for(unsigned i=0;i<exponential.size();++i){const auto value=a.read(Space::y,0x5ba8a+i);if(!value)return status(a.status);exponential[i]=*value;}
   const auto increment=advanced_control::pitchFromExponential(exponential,*pitch,*rate,*unity,node.constructor==0x59254);if(!increment)return Status::invalidInput;
   if(!a.put(Space::x,pointer(1),*increment))return status(a.status);break;
  }
  case 0x5ba3e:{
   const auto input=control(0),scale=a.read(Space::y,pointer(1));if(!input||!scale)return status(a.status);
   const auto coordinate=std::max<I>(0,2*I(*input)**scale);const auto integer=rt::detail::floorShiftI64<24>(coordinate);
   if(integer<0||std::uint64_t(pointer(1))+1+std::uint64_t(integer)+1>0xbffff)return Status::invalidInput;
   const unsigned at=pointer(1)+1+unsigned(integer);const auto x=a.read(Space::y,at),y=a.read(Space::y,at+1);if(!x||!y)return status(a.status);
   const auto fraction=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
   if(!a.put(Space::x,pointer(2),w::transfer(rt::interpolateSigned24Accumulator(*x,*y,fraction))))return status(a.status);break;
  }
  case 0x58f42:{
   const auto phaseControl=control(1),amount=control(2),increment=control(3),mode=control(4);if(!phaseControl||!amount||!increment||!mode)return status(a.status);
   WavetablePhase phase;phase.needsInitialization=args[0]!=0;phase.phase=args[7];phase.previousAmount=args[8];
   OscillatorRandom random;const auto random0=a.read(Space::y,0x4a),random1=a.read(Space::y,0x4b);if(!random0||!random1)return status(a.status);random.first=*random0;random.second=*random1;
   const I normalized=*mode<65536?I(*mode)*65536:*mode;const unsigned branch=!*amount||normalized<65536?0u:normalized==65536?1u:2u;
   std::array<Word,513> input{};unsigned loaded=0;
   const auto prefetch=[&](unsigned through){while(loaded<=through){const auto value=a.read(Space::x,pointer(5)+out.offset+loaded);if(!value)return false;input[loaded++]=*value;}return true;};
   for(unsigned i=0;i<out.frames;++i){if(branch&&!prefetch(std::min(i+(branch==1?2u:1u),out.frames-(branch==1?0u:1u))))return status(a.status);const auto value=phase.sample(input[i],*increment,*amount,*mode,*phaseControl,random,out.frames);if(!a.put(Space::x,pointer(6)+out.offset+i,value))return status(a.status);}
   if(!a.put(Space::x,node.arguments,Word(phase.needsInitialization))||!a.put(Space::x,node.arguments+7,phase.phase)||!a.put(Space::x,node.arguments+8,phase.previousAmount)||!a.put(Space::y,0x4a,random.first)||!a.put(Space::y,0x4b,random.second)||!a.put(Space::y,0x58ee9,*amount))return status(a.status);break;
  }
  case 0x590c3:{
   const auto identity=control(0),position=control(1),increment=control(2),sharp=control(3);if(!identity||!position||!increment||!sharp)return status(a.status);
   s::Selection selection;const auto applied=s::select(canonical,pending,*identity,*position,*increment,*sharp,selection);if(applied!=s::Status::applied)return status(applied);break;
  }
  case 0x59115:{
   const auto applied=s::render(canonical,pending,pointer(0),pointer(1));if(applied!=s::Status::applied)return status(applied);out.output=pointer(1);break;
  }
  case 0x5b89f:{const auto value=control(0);if(!value)return status(a.status);if(!a.put(Space::x,pointer(1),*value))return status(a.status);break;}
  case 0x5b900:{const auto value=control(0);if(!value)return status(a.status);if(args[1]<-24||args[1]>24)return Status::invalidInput;const auto shifted=args[1]<0?(I(*value)*w::unit)/(I{1}<<unsigned(-args[1])):h::shift(I(*value)*w::unit,unsigned(args[1]));if(!a.put(Space::x,pointer(2),w::transfer(shifted)))return status(a.status);break;}
  case 0x5b91e:{const auto value=control(0);if(!value)return status(a.status);if(!a.put(Space::x,pointer(1),w::transfer((2*I(args[2])-*value)*w::unit)))return status(a.status);break;}
  case 0x5b936:case 0x5b967:case 0x5b980:case 0x5b9b1:{const auto x=control(0),y=control(1);if(!x||!y)return status(a.status);Word value=0;unsigned target=2;
   if(node.constructor==0x5b936)value=w::transfer((I(*x)+*y)*w::unit);
   else if(node.constructor==0x5b967)value=w::transfer((I(*y)-*x)*w::unit);
   else if(node.constructor==0x5b980)value=waveRound(2*I(*x)**y);
   else {const auto z=control(2);if(!z)return status(a.status);value=waveRound(I(*z)*w::unit+2*I(*x)**y);target=3;}
   if(!a.put(Space::x,pointer(target),value))return status(a.status);break;}
  case 0x5928e:{const auto center=control(0),pitch=control(1);if(!center||!pitch)return status(a.status);
   const I coordinate=w::wrap(2*I(*center)*args[4]-I(args[3])*w::unit),octave=I(0xc0000)*w::unit;const auto coarse=filterFloor(coordinate,octave),residual=coordinate-coarse*octave;const auto tableCoordinate=rt::detail::floorShiftI64<16>(residual);const unsigned i=unsigned(tableCoordinate/w::unit);if(i>=12)return Status::invalidInput;
   const auto x=a.read(Space::y,0x59280+i),y=a.read(Space::y,0x59281+i);if(!x||!y)return status(a.status);const auto fraction=Word((std::uint64_t(tableCoordinate)&0xffffffu)>>1);const auto value=w::transfer(w::wrap((I(*pitch)+coarse*0xc0000)*w::unit+rt::interpolateSigned24Accumulator(*x,*y,fraction)));if(!a.put(Space::x,pointer(2),value))return status(a.status);break;}
  case 0x592c0:{const auto center=control(0),increment=control(1);if(!center||!increment)return status(a.status);if(args[3]!=7)return Status::invalidInput;std::array<Word,65> exponential{};for(unsigned i=0;i<65;++i){const auto value=a.read(Space::y,0x5ba8a+i);if(!value)return status(a.status);exponential[i]=*value;}const auto values=grain_word::ratio(exponential,*center,*increment);if(!values)return Status::invalidInput;if(!a.put(Space::x,pointer(2),(*values)[0])||!a.put(Space::x,pointer(4),(*values)[1]))return status(a.status);break;}
  case 0x59047:{const auto detune=control(0),increment=control(1),token=a.read(Space::x,0x54146),scale=a.read(Space::x,0x5ccaa);if(!detune||!increment||!token||!scale)return status(a.status);if(*scale!=32768)return Status::invalidInput;
   OscillatorTables tables;for(unsigned i=0;i<65;++i){const auto value=a.read(Space::y,0x5ba8a+i);if(!value)return status(a.status);tables.exponential[i]=*value;}const auto x=a.read(Space::y,0x4a),y=a.read(Space::y,0x4b);if(!x||!y)return status(a.status);OscillatorRandom random;random.first=*x;random.second=*y;WavePWMDrift drift;drift.initialized=args[3]==*token;drift.phase=args[4];const auto value=drift.advance(tables,*detune,*increment,random,out.frames);
   if(!a.put(Space::x,node.arguments+3,*token)||!a.put(Space::x,node.arguments+4,drift.phase)||!a.put(Space::x,pointer(2),value)||!a.put(Space::y,0x4a,random.first)||!a.put(Space::y,0x4b,random.second))return status(a.status);break;}
  case 0x59086:{const auto width=control(0),drift=control(1);if(!width||!drift)return status(a.status);if(!a.put(Space::x,pointer(2),wavePWMWidth(*width,*drift)))return status(a.status);break;}
  case 0x59019:case 0x5afb2:{const auto target=control(0);if(!target)return status(a.status);if(node.constructor==0x5afb2&&args[4]!=7)return Status::invalidInput;
   WavePWMShift shift;shift.previous=args[3];shift.begin(*target,out.frames);GrainScale scale;scale.previous=args[3];scale.begin(*target,out.frames);
   auto current=a.read(Space::x,pointer(1)+out.offset);if(!current)return status(a.status);
   for(unsigned i=0;i<out.frames;++i){std::optional<Word> next;if(node.constructor==0x59019||i+1<out.frames){next=a.read(Space::x,pointer(1)+out.offset+i+1);if(!next)return status(a.status);}const auto value=node.constructor==0x59019?shift.sample(*current):scale.sample(*current);if(!a.put(Space::x,pointer(2)+out.offset+i,value))return status(a.status);if(next)current=next;}
   if(!a.put(Space::x,node.arguments+3,*target))return status(a.status);break;}
  case 0x58fe0:{const auto increment=control(0),offsetValue=control(1),amount=a.read(Space::y,0x58ee9);if(!increment||!offsetValue||!amount)return status(a.status);GrainHalfPhase half;half.begin();auto current=a.read(Space::x,pointer(2)+out.offset);if(!current)return status(a.status);for(unsigned i=0;i<out.frames;++i){std::optional<Word> next;if(*amount>=0&&i+1<out.frames){next=a.read(Space::x,pointer(2)+out.offset+i+1);if(!next)return status(a.status);}const auto value=half.sample(*current,*increment,*offsetValue,*amount);if(!a.put(Space::x,pointer(3)+out.offset+i,value))return status(a.status);if(next)current=next;}break;}
  case 0x5aef4:{for(unsigned i=0;i<out.frames;++i)if(!a.put(Space::x,pointer(1)+out.offset+i,args[0]))return status(a.status);break;}
  case 0x591dc:{std::array<Word,129> table{};for(unsigned i=0;i<table.size();++i){const auto value=a.read(Space::y,0x58e68+i);if(!value)return status(a.status);table[i]=*value;}auto phase=a.read(Space::x,pointer(0)+out.offset);if(!phase)return status(a.status);for(unsigned i=0;i<out.frames;++i){std::optional<Word> next;if(i+1<out.frames){next=a.read(Space::x,pointer(0)+out.offset+i+1);if(!next)return status(a.status);}const auto first=a.read(Space::x,pointer(1)+out.offset+i),second=a.read(Space::x,pointer(2)+out.offset+i);if(!first||!second)return status(a.status);if(!a.put(Space::x,pointer(3)+out.offset+i,grain_word::window(table,*phase,*first,*second)))return status(a.status);if(next)phase=next;}out.output=pointer(3);break;}
  case 0x5af4f:case 0x5afe0:{const auto target=control(0),exponent=a.read(Space::y,0x20);if(!target||!exponent)return status(a.status);const bool add=node.constructor==0x5afe0;const unsigned targetIndex=add?3:2,historyIndex=add?4:3;character::GainHistory history{args[historyIndex]};character::GainVector gain;if(!gain.begin(*target,history,out.frames,unsigned(*exponent),pointer(1)==pointer(targetIndex)))return Status::invalidInput;
   auto input=a.read(Space::x,pointer(1)+out.offset);std::optional<Word> dry=Word{0};if(add)dry=a.read(Space::x,pointer(2)+out.offset);if(!input||!dry)return status(a.status);
   for(unsigned i=0;i<out.frames;++i){std::optional<Word> nextInput,nextDry=Word{0};if(i+1<out.frames){nextInput=a.read(Space::x,pointer(1)+out.offset+i+1);if(add)nextDry=a.read(Space::x,pointer(2)+out.offset+i+1);if(!nextInput||!nextDry)return status(a.status);}const auto value=add?gain.stepAdd(*input,*dry):gain.step(*input);if(!value)return Status::invalidInput;if(!a.put(Space::x,pointer(targetIndex)+out.offset+i,*value))return status(a.status);if(nextInput)input=nextInput;dry=nextDry;}
   if(add&&(*target||args[historyIndex])&&!a.read(Space::x,pointer(2)+out.offset+out.frames))return status(a.status);if(!a.put(Space::x,node.arguments+historyIndex,history.previousTarget))return status(a.status);out.output=pointer(targetIndex);break;}
  case 0x593f7:{const auto pitch=control(0),requested=control(1);if(!pitch||!requested)return status(a.status);const auto value=h::limitDensity(*pitch,*requested);if(!value)return Status::invalidInput;if(!a.put(Space::x,pointer(2),*value))return status(a.status);break;}
  case 0x59417:{const auto target=control(0),shift=a.read(Space::y,0x20);if(!target||!shift)return status(a.status);const auto value=h::slewDensity(*target,args[2],unsigned(*shift));if(!value)return Status::invalidInput;if(!a.put(Space::x,node.arguments+2,*value)||!a.put(Space::x,pointer(1),*value))return status(a.status);break;}
  case 0x5bb58:{const auto mix=control(0),amplitude=control(1);if(!mix||!amplitude)return status(a.status);const auto values=h::pairedAmplitude(hyper,*mix,*amplitude);if(!values)return Status::invalidInput;if(!a.put(Space::x,pointer(2),(*values)[0])||!a.put(Space::x,pointer(3),(*values)[1]))return status(a.status);break;}
  case 0x59394:{const auto density=control(0),spread=control(1),pitch=control(2),amplitude=control(3),increment=control(4);if(!density||!spread||!pitch||!amplitude||!increment)return status(a.status);const auto values=h::distribute(hyper,*density,*spread,*pitch,*amplitude,*increment);if(!values)return Status::invalidInput;for(unsigned i=0;i<9;++i)if(!a.put(Space::x,pointer(5+2*i),values->pitches[i])||!a.put(Space::x,pointer(6+2*i),values->gains[i]))return status(a.status);if(!a.put(Space::x,pointer(4),values->dc))return status(a.status);break;}
  case 0x54dfe:{if(node.count!=3)return Status::invalidInput;const auto gain=control(0);if(!gain)return status(a.status);if(!a.put(Space::x,node.arguments+1,*gain))return status(a.status);if(I(args[1])+*gain==0){const auto target=std::uint64_t(node.arguments)+2+pointer(2);bool found=false;for(unsigned next=index+1;next<invocation.firstNode+invocation.nodeCount;++next)if(emission.nodes[next].record==target){index=next-1;found=true;break;}if(!found)return Status::invalidInput;}break;}
  case 0x57f11:{const auto g=geometry();const auto dc=control(1);if(!g||!dc)return a.status==s::Status::applied?Status::invalidInput:status(a.status);h::PrepareState state;state.initialized=args[0];state.history=args[3];for(unsigned i=0;i<32;++i)state.pending[i]=args[4+i];h::Buffer audio;if(!loadAudio(pointer(2),audio))return status(a.status);const auto before=audio;if(!h::prepare(state,audio,*g,*dc))return Status::invalidInput;for(unsigned i=0;i<audio.size();++i)if(audio[i]!=before[i]&&!a.put(Space::x,pointer(2)+i,audio[i]))return status(a.status);if(!a.put(Space::x,node.arguments,state.initialized)||!a.put(Space::y,0x57f0f,Word(node.arguments+3)))return status(a.status);break;}
  case 0x57ffb:{const auto g=geometry();const auto period=control(2),sync=control(3),amplitude=control(4),sub=control(5),stamp=a.read(Space::x,0x54146),random0=a.read(Space::y,0x4a),random1=a.read(Space::y,0x4b),y34=a.read(Space::y,0x34),y35=a.read(Space::y,0x35);if(!g||!period||!sync||!amplitude||!sub||!stamp||!random0||!random1||!y34||!y35)return a.status==s::Status::applied?Status::invalidInput:status(a.status);
   h::EventState state{args[0],args[6],args[7],args[8],args[9],args[10]};fx_global::Context shared{*stamp,*random0,*random1};h::EventShared scratch{*y34,*y35};h::Buffer audio;if(!loadAudio(pointer(1),audio))return status(a.status);const auto before=audio;if(!h::event(hyper,state,shared,scratch,audio,*g,*period,*sync,*amplitude,*sub))return Status::invalidInput;
   for(unsigned i=0;i<audio.size();++i)if(audio[i]!=before[i]&&!a.put(Space::x,pointer(1)+i,audio[i]))return status(a.status);const std::array<unsigned,6> locations{{0,6,7,8,9,10}};const std::array<Word,6> values{{state.stamp,state.signedSub,state.nextSub,state.time,state.syncTime,state.previousPeriod}};for(unsigned i=0;i<6;++i)if(!a.put(Space::x,node.arguments+locations[i],values[i]))return status(a.status);if(!a.put(Space::y,0x4a,shared.randomY4A)||!a.put(Space::y,0x4b,shared.randomY4B)||!a.put(Space::y,0x34,scratch.y34)||!a.put(Space::y,0x35,scratch.y35))return status(a.status);break;}
  case 0x57f61:{const auto g=geometry();const auto increment=control(0),preparePointer=a.read(Space::y,0x57f0f);if(!g||!increment||!preparePointer)return a.status==s::Status::applied?Status::invalidInput:status(a.status);const unsigned at=unsigned(*preparePointer)&0xffffffu;h::PrepareState state;const auto history=a.read(Space::x,at);if(!history)return status(a.status);state.history=*history;for(unsigned i=0;i<32;++i){const auto value=a.read(Space::x,at+1+i);if(!value)return status(a.status);state.pending[i]=*value;}h::IntegrateState integrate{args[4]};h::Buffer input,output;if(!loadAudio(pointer(1),input)||!loadAudio(pointer(2),output)||!a.read(Space::y,pointer(1)+out.offset+out.frames+1))return status(a.status);
   const bool same=pointer(1)==pointer(2);if(same){if(!h::integrate(state,integrate,input,*g,*increment,args[3]))return Status::invalidInput;output=input;}else if(!h::integrate(state,integrate,input,output,*g,*increment,args[3]))return Status::invalidInput;
   for(unsigned i=0;i<out.frames;++i)if(!a.put(Space::x,pointer(2)+out.offset+i,output[out.offset+i]))return status(a.status);if(!a.put(Space::x,at,state.history)||!a.put(Space::x,node.arguments+4,integrate.previous))return status(a.status);for(unsigned i=0;i<16+g->impulsePairs;++i)if(!a.put(Space::x,at+1+i,state.pending[i]))return status(a.status);out.output=pointer(2);break;}
  default:return Status::unsupportedNode;
  }
  ++out.nodes;
 }
 if(!out.nodes||!out.output)return Status::invalidInput;writes=pending;result=out;return Status::applied;
}
// Value-owned compiler manifest. Copies retain their own provenance; canonical
// memory remains with the original graph owner. Bind only after transactional
// compiler publication, and invalidate before that owner releases its records.
// Engine identity prevents a copied Engine from borrowing another Engine's
// binding even when its copied voice serial happens to match.
class Owner final {
public:
 bool bind(const d::Emission& emission,unsigned source,std::uintptr_t engine,unsigned voice,std::uint64_t generation,std::uint64_t epoch=0)noexcept {
  if(!engine||!generation||source>=emission.sourceCount||emission.sourceCount>emission.sources.size()||emission.nodeCount>emission.nodes.size())return false;
  const auto& invocation=emission.sources[source];if(invocation.model>7||!invocation.completed||!invocation.nodeCount||invocation.firstNode>emission.nodeCount||invocation.nodeCount>emission.nodeCount-invocation.firstNode)return false;
  manifest_=emission;source_=source;engine_=engine;voice_=voice;generation_=generation;epoch_=epoch;ready_=true;return true;
 }
 void invalidate()noexcept{ready_=false;}
 bool matches(std::uintptr_t engine,unsigned voice,std::uint64_t generation,std::uint64_t epoch=0)const noexcept{return ready_&&engine==engine_&&voice==voice_&&generation==generation_&&epoch==epoch_;}
 template<class Read> Status process(std::uintptr_t engine,unsigned voice,std::uint64_t generation,const Read& read,Journal& writes,Result& result,std::uint64_t epoch=0)const noexcept {
  if(!matches(engine,voice,generation,epoch))return Status::ownerMismatch;
  return compiled_source::process(manifest_,source_,read,writes,result);
 }
private:
 d::Emission manifest_{};unsigned source_=0,voice_=0;std::uintptr_t engine_=0;std::uint64_t generation_=0,epoch_=0;bool ready_=false;
};
} // namespace virion::ti2::compiled_source
