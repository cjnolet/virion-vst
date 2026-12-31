#pragma once
#include "ti2_canonical_voice_envelope.hpp"
#include "ti2_canonical_source_voice_init.hpp"
#include "ti2_lfo_clock_source.hpp"

namespace virion::ti2::canonical_voice_controls {
using Word=canonical_filter::Word;using I=canonical_filter::I;using Space=canonical_filter::Space;
using Registers=canonical_filter::Registers;using Journal=canonical_filter::Journal;
enum class Status {applied,unprepared,missingWord,invalidAddress,invalidInput,capacity,unsupportedSource,receiverRejected};
struct Result {std::array<Word,7> sources{};};
// One native control producer for an executing canonical part. This interface
// returns canonical memory/source words, not the firmware's volatile registers.
// The caller owns actual oscillator/quality timing, memory and graph lifetime.
class Owner final {
public:
 bool initialize(const canonical_control::Receiver& receiver,const matrix_words::Resources& matrix)noexcept {
  if(!receiver.initialized()||!matrix.valid())return false;receiver_=receiver;matrix_=matrix;ready_=true;return true;
 }
 bool initialized()const noexcept{return ready_;}
 template<class Read,class Advance>Status process(const Registers& input,const Read& read,Journal& writes,Result& result,const Advance& advance)const noexcept {
  if(!ready_)return Status::unprepared;
  return processWith(receiver_,matrix_,input,read,writes,result,advance);
 }
 // Borrow the already bound immutable source/receiver resources. No duplicate
 // receiver bank, allocation or pointer retention is needed by Engine.
 template<class Read,class Advance>static Status processWith(const canonical_control::Receiver& receiver,const matrix_words::Resources& matrix,
         const Registers& input,const Read& read,Journal& writes,Result& result,const Advance& advance)noexcept {
  if(!receiver.initialized()||!matrix.valid())return Status::unprepared;
  for(unsigned i=0;i<6;++i)if(input.m[i]!=0xffffffu)return Status::invalidInput;
  auto pending=writes;auto context=input;canonical_voice_envelope::Result next;
  const auto envelope=canonical_voice_envelope::process(canonical_voice_envelope::Entry::controls,context,read,pending,next,advance);
  if(envelope!=canonical_filter::Status::applied)return envelope==canonical_filter::Status::missingWord?Status::missingWord:envelope==canonical_filter::Status::capacity?Status::capacity:envelope==canonical_filter::Status::invalidAddress?Status::invalidAddress:Status::invalidInput;
  canonical_source_init::detail::IO<Read> io{read,pending};
  const auto issue=[&](){using S=canonical_source_init::Status;return io.status==S::missingWord?Status::missingWord:io.status==S::capacity?Status::capacity:io.status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;};
  const auto part=program_context::bits(io.get(Space::x,0)),physical=program_context::bits(io.get(Space::x,2)),expanded=program_context::bits(io.get(Space::y,2));
  const auto shift=io.get(Space::y,0x4856b);if(io.status!=canonical_source_init::Status::applied)return issue();
  if(part<0x40||part>0xbffff-0x130||physical>0x1ffff-0x32||shift<0||shift>7)return Status::invalidInput;
  const auto partY=program_context::partY(part);if(partY>0xbffff-0x130)return Status::invalidAddress;
  const auto actualY=io.get(Space::y,0);if(io.status!=canonical_source_init::Status::applied)return issue();
  if(program_context::bits(actualY)!=partY)return Status::invalidInput;
  unsigned stateAt=context.r[0];
  for(unsigned lane=0;lane<3;++lane){
   if(stateAt>0x1ffff-2)return Status::invalidAddress;
   const unsigned descriptor=part-0x27+8*lane,descriptorY=program_context::partY(descriptor);
   lfo_words::State state{io.get(Space::x,stateAt),io.get(Space::y,stateAt),io.get(Space::x,stateAt+1),io.get(Space::y,stateAt+1),io.get(Space::x,stateAt+2),io.get(Space::y,stateAt+2)};
   lfo_words::Descriptor d;d.rate=io.get(Space::x,descriptor);d.waveform=program_context::bits(io.get(Space::x,descriptor+1));d.offset=io.get(Space::y,descriptorY+2);d.contour=io.get(Space::y,descriptorY);d.flags=program_context::bits(io.get(Space::y,descriptorY+1));d.clock=io.get(Space::y,descriptorY+3);
   canonical_source_init::detail::LfoResources<canonical_source_init::detail::IO<Read>> resources{io,descriptorY};
   lfo_clock::DescriptorState clock;lfo_clock::ServiceInput service;service.executingR6=input.r[6];
   if(d.clock){clock.countdown=io.get(Space::x,descriptor+3);clock.coefficient=io.get(Space::x,descriptor+4);service.tempo1F74=io.get(Space::x,0x1f74);
    if(!clock.countdown&&input.r[6]==0xc00&&!(d.flags&0x10000u))if(!io.put(Space::x,0xe,Word(stateAt))||!io.put(Space::y,0xe,Word(stateAt)))return issue();
   }
   if(d.waveform==0x4f549||d.waveform==0x4f55c)service.source=lfo_words::SourceContext{io.get(Space::x,0x4c000)};
   if(io.status!=canonical_source_init::Status::applied)return issue();
   const auto sample=lfo_clock::serviceWith(state,d,clock,service,unsigned(shift),resources);
   if(io.status!=canonical_source_init::Status::applied)return issue();if(!sample||!sample->bipolarAccumulator)return Status::unsupportedSource;
   if(!io.put(Space::x,stateAt+1,state.phase)||!io.put(Space::y,stateAt+1,state.phaseHistory)||!io.put(Space::x,stateAt+2,state.waveHistory)||!io.put(Space::y,stateAt+2,state.randomHistory))return issue();
   I accumulator=*sample->bipolarAccumulator;
   if(lane==2){
    const auto speed=io.get(Space::x,part-0x28),prior=io.get(Space::y,physical+0x12);
    const auto fade=canonical_filter::detail::shifted(I(speed)*canonical_filter::unit,unsigned(shift))+I(prior)*canonical_filter::unit;
    const auto raw=canonical_filter::detail::transfer(fade);if(!io.put(Space::y,physical+0x12,raw))return issue();
    accumulator=2*I(canonical_filter::detail::transfer(accumulator))*std::max<Word>(0,raw);
   }
   if(!io.put(Space::y,0xb+lane,canonical_filter::detail::transfer(accumulator)))return issue();stateAt+=3;
  }
  if(io.status!=canonical_source_init::Status::applied)return issue();
  const auto current=[&](Space area,unsigned at){return io.read(area,at);};
  if(!receiver.serviceMatrix(part,expanded,matrix_words::Inputs{},matrix,current,pending,matrix_words::ServiceScope::complete,true))return io.status==canonical_source_init::Status::applied?Status::receiverRejected:issue();
  Result returned;for(unsigned i=0;i<7;++i)returned.sources[i]=io.get(Space::y,7+i);
  if(io.status!=canonical_source_init::Status::applied)return issue();writes=pending;result=returned;return Status::applied;
 }
private:
 canonical_control::Receiver receiver_{};matrix_words::Resources matrix_{};bool ready_=false;
};
} // namespace virion::ti2::canonical_voice_controls
