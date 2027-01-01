#pragma once
#include "ti2_canonical_activation.hpp"
#include "ti2_canonical_budget_primitives.hpp"

namespace virion::ti2::canonical_cache_workspace {
using Registers=canonical_registers::State;using Word=wave_cache::Word;
using I=wave_cache::I;using Space=wave_cache::Space;using Status=linked_shrink::Status;
struct MetadataResult {unsigned nextEntry=0;bool allocated=false;};
struct PrepareResult {unsigned nextEntry=0;bool selected=false,allocated=false;};
enum class AgeEntry {begin5FBD2,row5FBDE,resume5FC03};
namespace detail {
template<class Read,class Writes>struct Machine:canonical_activation::Machine<Read,Writes> {
 using Base=canonical_activation::Machine<Read,Writes>;using Base::r;using Base::status;using Base::q;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::bits;using Base::stored;using Base::step;
 Machine(const Read& read,Writes& writes,Registers& registers)noexcept:Base{read,writes,registers}{}
 bool good()const noexcept{return status==Status::applied;}
 void output(Word value)noexcept{put(r.r[2],value);step(2,1);}
 void decoded(Word value)noexcept{put(r.r[0],value);step(0,1);}
 Word packed()noexcept{const auto value=get(r.r[1]);step(1,1);return value;}
 void save()noexcept {
  r.y0=0xe00;status=canonical_allocation::process(canonical_allocation::Entry::low53B0F,r,this->original,this->writes);if(!good())return;
  sy(0x5fbaa,r.y1);r.r[2]=bits(r.y1);
  for(unsigned bank:{0x200u,0x400u,0x600u,0x800u}){
   r.r[1]=bank;
   for(unsigned i=0;i<0x200&&good();++i){
    if(bank==0x600){r.x0=get(r.r[1]);step(1,1);output(r.x0);}
    else {r.x1=get(r.r[1]);r.x0=y(r.r[1]);step(1,1);output(r.x1);output(r.x0);}
   }
  }
  r.n[0]=1;r.r[0]=0x5f886;r.r[1]=0x5f786;r.n[1]=r.n[0];r.r[2]=0x800;
  for(unsigned i=0;i<0x200&&good();++i){
   r.a=I(y(r.r[0]))*q;step(0,1);r.b=I(y(r.r[1]))*q;step(1,1);
   r.a=dsp_lab::sign_extend((std::uint64_t(r.a)<<2)&0xffffffffffffffULL,56);r.b=dsp_lab::sign_extend((std::uint64_t(r.b)<<2)&0xffffffffffffffULL,56);
   put(r.r[2],wave_cache::transfer(r.a));sy(r.r[2],wave_cache::transfer(r.b));step(2,1);
  }
 }
 void restorePrefix()noexcept {
  // P5FE2E through the tail jump to P53BDC. Resource reclamation and
  // peripheral commands belong to that next owner, after this publication.
  r.r[2]=bits(y(0x5fbaa));
  for(unsigned bank:{0x200u,0x400u,0x600u,0x800u}){
   r.r[1]=bank;
   for(unsigned i=0;i<0x200&&good();++i){
    if(bank!=0x600){r.x1=get(r.r[2]);step(2,1);}
    r.x0=get(r.r[2]);step(2,1);
    if(bank!=0x600)put(r.r[1],r.x1);else put(r.r[1],r.x0);
    if(bank!=0x600)sy(r.r[1],r.x0);step(1,1);
   }
  }
  r.y1=y(0x5fbaa);r.y0=0xe00;
 }
 void decode()noexcept {
  r.y0=y(0x5fb9e);r.a=I(y(0x5fba4))*q;
  if(!good())return;
  // The packed resource format supplies an unsigned exponent and frame count.
  // Reject a malformed/overflowing allocation before publishing any prefix.
  if(r.y0<0||r.y0>16||r.a<0){status=Status::invalidInput;return;}
  const auto count=(std::uint64_t(r.a/q)<<unsigned(r.y0))+3;
  if(count>0x7fffffu){status=Status::invalidInput;return;}
  r.a=I(count)*q;r.y0=wave_cache::transfer(r.a);sy(0x5fdb0,r.y0);
  status=canonical_allocation::process(canonical_allocation::Entry::low53B0F,r,this->original,this->writes);if(!good())return;
  r.r[1]=bits(y(0x5fba2));r.r[0]=bits(r.y1);sy(0x5fba2,r.y1);r.x0=0x2aaaaa;r.a=2*I(r.y0)*r.x0;sy(0x5fdaf,r.y1);
  const auto groups=bits(wave_cache::transfer(r.a));r.x0=y(0x5fba7);r.b=2*I(r.x0)*r.x0;r.x0=0x517cc2;r.y0=wave_cache::transfer(r.b);r.b=2*I(r.y0)*r.x0;
  r.b=dsp_lab::runtime::detail::floorShiftI64<1>(r.b);r.y1=wave_cache::transfer(r.b);r.b=I(packed())*q;
  for(unsigned i=0;i<groups&&good();++i){
   for(unsigned byte=0;byte<3&&good();++byte){
    const auto value=(std::uint64_t(r.b)>>(40-8*byte))&255u;
    r.a=I(value<<40);r.x0=Word(dsp_lab::sign_extend((std::uint64_t(r.a)>>24)&0xffffffu,24));
    r.a=2*I(r.x0)*r.x0;r.x0=wave_cache::transfer(r.a);r.a=2*I(r.x0)*r.y1;
    // P5FDF2 prefetches B before the final store, including an X alias.
    if(byte==2)r.b=I(packed())*q;decoded(wave_cache::transfer(r.a));
   }
  }
 }
 void metadata(MetadataResult& result)noexcept {
  r.a=I(y(0x5fb9e))*q;r.x0=y(0x16);if(!good())return;if(r.x0!=1){status=Status::invalidInput;return;}
  r.a=Base::wrap(r.a+I(r.x0)*q);r.x0=9;r.x1=6;if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;r.a=Base::wrap(r.a-I(r.x1)*q);r.x0=0x5fe51;if(r.a<0)r.a=0;r.a=Base::wrap(r.a+I(r.x0)*q);r.r[2]=bits(wave_cache::transfer(r.a));
  r.r[3]=bits(get(r.r[2]));r.x1=y(0x5fba4);r.x0=get(r.r[3]);if(!good())return;
  const I count=I(r.x1)*r.x0+45;if(r.x1<1||r.x0<0||count<45||count>0x7fffff){status=Status::invalidInput;return;}
  r.a=I(count)*q;sy(0x5fba0,stored(r.r[3]));sy(0x5fba1,stored(r.r[4]));r.y0=wave_cache::transfer(r.a);
  status=canonical_allocation::process(canonical_allocation::Entry::checkedHigh53B54,r,this->original,this->writes);if(!good())return;
  if(!r.a){result={0x5fbc5,false};return;}
  r.r[2]=bits(y(0x5fba3));r.r[4]=bits(r.y1);sy(0x5fba1,r.y1);sy(r.r[2],r.y1);r.r[3]=bits(y(0x5fba0));sy(0x5fba8,r.y1);
  const auto emit=[&](Word value){put(r.r[4],value);step(4,1);};
  const auto take=[&](){const auto value=get(r.r[3]);step(3,1);return value;};
  r.x0=y(0x16);emit(r.x0);emit(r.y0);r.a=I(y(0x5fba4))*q;sy(0x5fba5,wave_cache::transfer(r.a));r.a=Base::wrap(r.a-I(r.x0)*q);emit(wave_cache::transfer(r.a));
  r.x0=y(0x5fba6);emit(r.x0);r.x0=take();emit(r.x0);r.y0=take();
  if(!good())return;if(r.y0<1||r.y0>10){status=Status::invalidInput;return;}
  for(unsigned i=0;i<unsigned(r.y0)&&good();++i){
   r.a=I(take())*q;r.a=Base::wrap(r.a+I(r.y1)*q);emit(wave_cache::transfer(r.a));
   for(unsigned field=0;field<3&&good();++field){r.x0=take();emit(r.x0);}
  }
  r.a=I(y(0x5fba1))*q;r.a=Base::wrap(r.a+45*q);sy(0x5fba1,wave_cache::transfer(r.a));sy(0x5fba0,stored(r.r[3]));result={0x5fbbd,true};
 }
 void selectPending(PrepareResult& result)noexcept {
  // P5FC2A scans the actual pending table. Its final row is inclusive;
  // the matching slot uses the original R2 modifier, as do header reads.
  r.x0=0;sy(0x5fba9,r.x0);r.a=I(0x5ff2b)*q;r.x0=0x5fff3;
  for(unsigned visits=0;visits<102&&good();++visits){
   r.r[2]=bits(wave_cache::transfer(r.a));
   if(r.a>I(r.x0)*q){result={0x101,false,false};return;}
   r.b=I(get(this->at(2,1)))*q;r.a=Base::wrap(r.a+2*q);
   if(r.b!=I(0x5fb90)*q)continue;
   r.r[0]=bits(get(r.r[2]));step(2,1);sy(0x5fba3,stored(r.r[2]));sy(0x5fba9,stored(r.r[2]));
   for(unsigned target:{0x5fb9eu,0x5fba4u,0x5fba6u,0x5fba7u}){r.x0=get(r.r[0]);step(0,1);sy(target,r.x0);}
   sy(0x5fba2,stored(r.r[0]));result={0x5fc4b,true,false};return;
  }
 }
 void prepare(PrepareResult& result)noexcept {
  selectPending(result);if(!good()||!result.selected)return;
  save();if(!good())return;decode();if(!good())return;
  MetadataResult built;metadata(built);if(good())result={built.nextEntry,true,built.allocated};
 }
 void budget(bool initial,unsigned& nextEntry)noexcept {
  const auto checked=canonical_budget::process(canonical_budget::Entry::ringMeter55267,r,this->original,this->writes);
  using S=canonical_budget::Status;
  if(checked!=S::applied){status=checked==S::missingWord?Status::missingWord:checked==S::invalidAddress?Status::invalidAddress:checked==S::capacity?Status::capacity:checked==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput;return;}
  r.x0=0x700000;
  if(r.a>I(r.x0)*q){nextEntry=initial?0x101:0x5fbc2;return;}
  if(!initial){nextEntry=0x5fca2;return;}
  r.a=I(y(0x5fba9))*q;r.b=I(y(0x5fba8))*q;
  nextEntry=!r.a?0x101:!r.b?0x5fc2a:0x5fbb8;
 }
 void age(AgeEntry entry,unsigned& nextEntry)noexcept {
  if(entry==AgeEntry::begin5FBD2){
   r.a=Base::wrap(I(y(0x5fbd1))*q-q);r.x0=24;sy(0x5fbd1,wave_cache::transfer(r.a));
   if(r.a>0){nextEntry=0x101;return;}
   sy(0x5fbd1,r.x0);r.a=I(0x5ff2c)*q;nextEntry=0x5fbde;return;
  }
  if(entry==AgeEntry::resume5FC03){r.a=I(y(0x5fba3))*q;nextEntry=0x5fbde;return;}
  r.x0=0x5fff3;r.r[2]=bits(wave_cache::transfer(r.a));
  if(r.a>I(r.x0)*q){nextEntry=0x101;return;}
  r.b=I(get(r.r[2]))*q;r.a=Base::wrap(r.a+2*q);r.r[0]=bits(wave_cache::transfer(r.b));nextEntry=0x5fbde;
  if(!r.b||r.b==I(0x5fb90)*q||!good())return;
  sy(0x5fba3,wave_cache::transfer(r.a));r.a=I(get(r.r[0]))*q;
  const bool retained=(bits(wave_cache::transfer(r.a))&1u)!=0;
  r.a=I(stored(bits(wave_cache::transfer(r.a))&~1u))*q;r.x0=192;
  if(retained)r.a=Base::wrap(r.a+I(r.x0)*q);r.x0=48;
  if(!retained)r.a=Base::wrap(r.a-I(r.x0)*q);r.x0=0x15f900;
  if(r.a>I(r.x0)*q)r.a=I(r.x0)*q;
  put(r.r[0],wave_cache::transfer(r.a));const bool keep=r.a>0;r.a=I(y(0x5fba3))*q;
  if(keep||!good())return;
  r.y1=stored(r.r[0]);r.a=0;step(0,1);r.y0=get(r.r[0]);put(r.r[2],wave_cache::transfer(r.a));nextEntry=0x5fc01;
 }
};
}
// Complete P5FDFB, including actual low allocation, low-bank save, twiddle
// setup and returned R/N/M, data registers and accumulators. Caller supplies
// the executing canonical bank and original modifiers in ordinary56 mode.
template<class Read,class Writes>Status save(Registers& registers,const Read& read,Writes& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,next};machine.save();
 if(!machine.good())return machine.status;registers=next;writes=pending;return Status::applied;
}
// Complete P5FDB1 packed-spectrum decoder. Padding remains unwritten exactly
// as in the original, and its final packed-word lookahead is still required.
template<class Read,class Writes>Status decode(Registers& registers,const Read& read,Writes& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,next};machine.decode();
 if(!machine.good())return machine.status;registers=next;writes=pending;return Status::applied;
}
// Actual P5FC4F through its natural budget or checked-allocation-failure
// continuation. Success publishes the prefix, not a completed cache service.
// The caller must execute nextEntry on the same retained bank and context.
template<class Read,class Writes>Status metadata(Registers& registers,const Read& read,Writes& writes,MetadataResult& output)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;MetadataResult result;detail::Machine<Read,Writes> machine{read,pending,next};machine.metadata(result);
 if(!machine.good())return machine.status;registers=next;writes=pending;output=result;return Status::applied;
}
// P5FC2A joined to the actual save/decode/metadata bodies. The caller resumes
// nextEntry with the retained caller stack and canonical resource ownership.
// An empty table reaches the shared RTS at101; this is a continuation, not a
// fabricated completed service or an inferred DMA completion.
template<class Read,class Writes>Status prepare(Registers& registers,const Read& read,Writes& writes,PrepareResult& output)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;PrepareResult result;detail::Machine<Read,Writes> machine{read,pending,next};machine.prepare(result);
 if(!machine.good())return machine.status;registers=next;writes=pending;output=result;return Status::applied;
}
// P5FC2A pending selection through its actual save call, before any workspace
// allocation. This separate publication preserves the service's bounded stages.
template<class Read,class Writes>Status selectPending(Registers& registers,const Read& read,Writes& writes,PrepareResult& output)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;PrepareResult result;detail::Machine<Read,Writes> machine{read,pending,next};machine.selectPending(result);
 if(!machine.good())return machine.status;registers=next;writes=pending;output=result;return Status::applied;
}
// P5FE2E restores all workspace words and returns at its authentic P53BDC
// tail-call boundary. The executing resource owner must admit that release;
// this prefix neither returns from P5FE2E nor manufactures a DMA event.
template<class Read,class Writes>Status restorePrefix(Registers& registers,const Read& read,Writes& writes)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;detail::Machine<Read,Writes> machine{read,pending,next};machine.restorePrefix();
 if(!machine.good())return machine.status;registers=next;writes=pending;return Status::applied;
}
// Original entry budget P5FBAC or per-frame budget P5FBBD. Actual R7 and
// canonical ring words are required. nextEntry is a real instruction boundary
// (shared RTS, pending preparation, saved-work resume, frame, or pause restore).
template<class Read,class Writes>Status budget(bool initial,Registers& registers,const Read& read,Writes& writes,unsigned& nextEntry)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;unsigned continuation=0;detail::Machine<Read,Writes> machine{read,pending,next};machine.budget(initial,continuation);
 if(!machine.good())return machine.status;registers=next;writes=pending;nextEntry=continuation;return Status::applied;
}
// One original aging prefix, row or post-release continuation. An expired row
// reaches the authentic JSR at5FC01 with release arguments, before the caller
// supplies the actual resource/peripheral phase and resumes at5FC03. Genuine
// DMA events may be admitted between published rows, never inferred here.
template<class Read,class Writes>Status age(AgeEntry entry,Registers& registers,const Read& read,Writes& writes,unsigned& nextEntry)noexcept {
 if(entry!=AgeEntry::begin5FBD2&&entry!=AgeEntry::row5FBDE&&entry!=AgeEntry::resume5FC03)return Status::invalidInput;
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.m[i]>0xffffffu||registers.n[i]>0xffffffu)return Status::invalidInput;
 for(auto value:{registers.x0,registers.x1,registers.y0,registers.y1})if(!wave_cache::word(value))return Status::invalidInput;
 if(registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 auto next=registers;auto pending=writes;unsigned continuation=0;detail::Machine<Read,Writes> machine{read,pending,next};machine.age(entry,continuation);
 if(!machine.good())return machine.status;registers=next;writes=pending;nextEntry=continuation;return Status::applied;
}
} // namespace virion::ti2::canonical_cache_workspace
