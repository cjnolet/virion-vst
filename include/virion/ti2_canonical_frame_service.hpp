#pragma once
#include "ti2_canonical_clock.hpp"
#include "ti2_canonical_resource_release.hpp"
#include "ti2_canonical_frontpanel.hpp"
#include "ti2_canonical_held_note.hpp"
#include "ti2_canonical_single_upgrade.hpp"

namespace virion::ti2::canonical_frame_service {
using Word=canonical_clock::Word;using I=canonical_clock::I;using Space=canonical_clock::Space;using Registers=canonical_registers::State;using Status=canonical_clock::Status;using RejectCalls=canonical_clock::RejectCalls;
using ReturnStack=canonical_registers::ReturnStack;
namespace detail {
using canonical_clock::detail::unit;using canonical_clock::detail::wrap;using canonical_clock::detail::raw;using canonical_clock::detail::high;using canonical_clock::detail::transfer;using canonical_clock::detail::bits;using canonical_clock::detail::shift;
template<class Read,class Journal,class Calls>bool execute(unsigned entry,Registers& r,canonical_clock::detail::IO<Read,Journal>& io,const Calls& calls,
 const ReturnStack* stack=nullptr,std::optional<unsigned> loopAddress=std::nullopt)noexcept {
 const auto call=[&](unsigned target){return canonical_frame_service::detail::execute(target,r,io,calls,stack,loopAddress);};
 const auto jsr=[&](unsigned target,unsigned returned){
  if(!stack)return call(target);
  if(stack->size>=63){io.status=Status::invalidInput;return false;}
  ReturnStack reached;
  reached.top[0]=returned;reached.size=stack->size+1;
  for(unsigned i=0;i<stack->size;++i)reached.top[i+1]=stack->top[i];
  return canonical_frame_service::detail::execute(target,r,io,calls,&reached,loopAddress);
 };
 const auto downstream=[&](unsigned target,Registers& registers,const auto& read,auto& writes){
  return canonical_registers::callReceiver(calls,target,registers,read,writes,stack,loopAddress);
 };
 const auto step=[&](unsigned index){if(io.status!=Status::applied)return;const auto at=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],1,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!at)io.status=Status::invalidAddress;else r.r[index]=*at;};
 const auto indexed=[&](unsigned index,Word offset){if(io.status!=Status::applied)return 0u;const auto at=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],offset,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!at){io.status=Status::invalidAddress;return 0u;}return *at;};
 switch(entry){
 case 0x529fd:case 0x52a0a:case 0x52a44:case 0x52a7b:case 0x52a89:case 0x52a97:case 0x52b19:case 0x52ba0:case 0x52bf4:case 0x52c4f:return canonical_frontpanel::execute(entry,r,io,call);
 case 0x52cab:return call(0x53df8);
 case 0x52548:case 0x52551:{const bool begin=entry==0x52548;if(begin){const auto value=io.get(Space::x,0xffffc2);io.put(Space::x,0xffffc2,raw(bits(value)&~2u));r.r[0]=bits(io.get(Space::x,0x2a));r.m[0]=0x27f;}r.y0=raw(begin?0xf70000:0xf40000);const auto at=dsp_lab::runtime::advanceDsp56300Address24(r.r[0],1,r.m[0],dsp_lab::runtime::AddressDirection::subtract);if(!at){io.status=Status::invalidAddress;return false;}r.r[0]=*at;io.put(Space::x,r.r[0],r.y0);if(!begin){io.put(Space::x,0x2a,raw(r.r[0]));r.m[0]=r.m[1];const auto value=io.get(Space::x,0xffffc2);io.put(Space::x,0xffffc2,raw(bits(value)|2u));}return io.status==Status::applied;}
 case 0x52ed2:case 0x52ee0:{r.x0=entry==0x52ed2?0x60000:0x70000;io.put(Space::y,0x482ec,r.x0);r.x0=entry==0x52ed2?0x240000:0x300000;io.put(Space::x,0x483d9,r.x0);if(!call(0x52548))return false;r.y0=entry==0x52ed2?0x10000:0x20000;for(unsigned i=0;i<2;++i){if(i)r.y0=0x7f0000;const auto at=dsp_lab::runtime::advanceDsp56300Address24(r.r[0],1,r.m[0],dsp_lab::runtime::AddressDirection::subtract);if(!at){io.status=Status::invalidAddress;return false;}r.r[0]=*at;io.put(Space::x,r.r[0],r.y0);}return call(0x52551);}

 case 0x52430:{r.x1=transfer(r.b);r.b=dsp_lab::runtime::detail::floorShiftI64<4>(r.b);const auto type=Word(bits(high(r.b))&0xf0000u);r.a=shift(I(io.get(Space::x,0x480c9))*unit,4);r.b=I(type)*unit;r.a=wrap(r.a+r.b);r.b=I(r.x1)*unit;io.put(Space::y,0x34,r.y0);r.y0=transfer(r.a);if(!call(0x523b9))return false;r.y0=transfer(r.b);if(!call(0x523b9))return false;r.a=I(r.y1)*unit;r.y0=io.get(Space::y,0x34);if(r.a<0)r.a=I(r.y0)*unit;r.y0=transfer(r.a);if(!call(0x523b9))return false;r.y0=io.get(Space::y,0x34);return call(0x523b9);}
 case 0x52cad:{r.r[1]=bits(io.get(Space::y,0x48468));r.a=I(io.get(Space::y,0x48467))*unit;const bool usePart=!r.a;r.a=I(io.get(Space::y,0x48466))*unit;r.x1=io.get(Space::x,indexed(1,0x116));if(usePart)r.a=I(r.x1)*unit;r.x1=transfer(r.a);if(usePart){r.a=I(io.get(Space::x,0x48354))*unit;if(r.a)return call(0x52cee);}
  r.x0=raw(0x900000);const bool less=r.b<I(r.x0)*unit;if(r.b<=I(r.x0)*unit){const auto read=[&](Space space,unsigned at){return io.read(space,at);};const auto result=held_note::process(less,r,read,io.writes);if(result!=held_note::Status::applied){io.status=result==held_note::Status::missingWord?Status::missingWord:result==held_note::Status::capacity?Status::capacity:Status::invalidAddress;return false;}}
  r.b=wrap(r.b+I(r.x1)*unit);if(!call(0x52430))return false;r.a=I(io.get(Space::x,0x48353))*unit;return !r.a?io.status==Status::applied:call(0x5231d);}
 case 0x53df8:{r.r[0]=bits(io.get(Space::x,0x53c55));r.n[0]=32;r.n[5]=0x12345b;io.put(Space::y,0x34,transfer(r.b));io.put(Space::x,r.r[0],raw(r.n[5]));r.r[0]=indexed(0,raw(r.n[0]));io.put(Space::y,r.r[0],transfer(r.b));r.r[0]=indexed(0,raw(r.n[0]));io.put(Space::y,r.r[0],r.y1);r.r[0]=indexed(0,raw(r.n[0]));io.put(Space::y,r.r[0],r.y0);r.r[0]=indexed(0,raw(r.n[0]));if(!call(0x53dab))return false;r.b=I(io.get(Space::y,0x34))*unit;return call(0x52cad);}

 case 0x5362b:
  if(!jsr(0x536e1,0x5362e)||!jsr(0x5332b,0x53630))return false;
  return call(0x543b2);

 case 0x53bdc:{if(r.y0>32)return canonical_clock::detail::external(entry,r,io,downstream);const auto read=[&](Space space,unsigned at){return io.read(space,at);};const auto result=canonical_release::process(canonical_release::Entry::free53BDC,r,read,io.writes);
  if(result!=canonical_release::Status::applied){io.status=result==canonical_release::Status::missingWord?Status::missingWord:result==canonical_release::Status::capacity?Status::capacity:Status::invalidAddress;return false;}return io.status==Status::applied;}
 case 0x53e7b:{r.a=0;r.r[2]=0x4a004;r.b=0;r.n[2]=32;r.r[6]=0x4a014;r.n[6]=r.n[2];for(unsigned i=0;i<256&&io.status==Status::applied;++i){io.put(Space::x,r.r[2],0);r.r[2]=indexed(2,raw(r.n[2]));io.put(Space::y,r.r[6],0);r.r[6]=indexed(6,raw(r.n[6]));}return io.status==Status::applied;}
 case 0x53da4:r.r[0]=bits(io.get(Space::x,0x53c55));r.n[0]=32;io.put(Space::y,r.r[0],raw(r.n[5]));r.r[0]=indexed(0,raw(r.n[0]));[[fallthrough]];
 case 0x53dab:r.b=wrap(I(raw(r.r[0]))*unit+I(0xc0)*unit);r.a=0;r.x0=io.get(Space::x,0x53c57);io.put(Space::x,r.r[0],0);if(r.b<I(r.x0)*unit)r.b=0;io.put(Space::x,0x53c55,raw(r.r[0]));io.put(Space::x,0x53c60,transfer(r.b));return io.status==Status::applied;
 case 0x53db7:r.a=I(io.get(Space::x,0x53c5d))*unit;if(!r.a)return io.status==Status::applied;r.r[1]=bits(transfer(r.a));if(!call(0x113))return false;r.x0=0;io.put(Space::x,0x53c5d,0);io.put(Space::x,indexed(1,0x11),0);if(!call(0x53e7b))return false;return call(0x53cdc);
 case 0x53dc4:r.a=I(io.get(Space::x,0x53c5c))*unit;if(!r.a)return io.status==Status::applied;r.x0=12;io.put(Space::x,0x53c5f,r.x0);return call(0x53cdc);
 case 0x53dcd:r.x0=-0x10000;io.put(Space::x,0x53c5f,r.x0);return call(0x53cdc);
 case 0x53dd1:{r.a=I(io.get(Space::x,0x53c5c))*unit;r.x0=io.get(Space::x,0x54132);const bool first=r.a==I(r.x0)*unit;if(first)r.a=0;r.n[5]=0x123458;io.put(Space::x,0x53c5c,transfer(r.a));if(first)return call(0x53da4);
  r.a=I(io.get(Space::x,0x53c5d))*unit;r.x0=io.get(Space::x,0x54132);const bool second=r.a==I(r.x0)*unit;if(second)r.a=0;r.n[5]=0x123459;io.put(Space::x,0x53c5d,transfer(r.a));if(!second)return io.status==Status::applied;if(!call(0x53da4))return false;return call(0x53e7b);}
 case 0x53e07:{r.b=I(io.get(Space::y,r.r[0]))*unit;r.r[0]=indexed(0,raw(r.n[0]));const bool message=r.b<0;r.y1=io.get(Space::y,r.r[0]);r.r[0]=indexed(0,raw(r.n[0]));r.y0=io.get(Space::y,r.r[0]);r.r[0]=indexed(0,raw(r.n[0]));if(!message)return io.status==Status::applied;io.put(Space::x,0x53c56,raw(r.r[0]));if(!call(0x52cad))return false;r.r[0]=bits(io.get(Space::x,0x53c56));r.n[0]=32;return call(0x53cdc);}
 case 0x560ed:case 0x56103:{r.a=I(io.get(Space::x,entry==0x560ed?0x53c5c:0x53c5d))*unit;r.r[1]=bits(transfer(r.a));if(!r.a)return io.status==Status::applied;if(!call(0x113))return false;r.r[2]=r.r[1];if(!call(0x257))return false;
  for(unsigned i=0;i<3;++i){if(entry==0x560ed){r.x0=io.get(Space::x,indexed(1,-0x21+Word(8*i)));io.put(Space::x,0x53c61+i,r.x0);}else{r.x0=io.get(Space::x,0x53c65+i);io.put(Space::x,indexed(1,-0x21+Word(8*i)),r.x0);}}
  if(entry==0x560ed){r.x0=io.get(Space::y,indexed(4,0x9a));io.put(Space::x,0x53c64,r.x0);}else{r.x0=io.get(Space::x,0x53c68);io.put(Space::y,indexed(4,0x9a),r.x0);}return io.status==Status::applied;}
 case 0x53e85:{r.x1=raw(0xedc987);io.put(Space::y,0x4a005,r.x1);r.a=I(io.get(Space::x,0x48293))*unit;if(!r.a)return io.status==Status::applied;r.r[0]=0x4a00b;r.n[0]=16;r.y1=raw(r.r[0]);bool found=false;
  for(unsigned i=0;i<512&&io.status==Status::applied;++i){r.a=I(io.get(Space::y,r.r[0]))*unit;if(r.a==I(r.x1)*unit){found=true;break;}r.r[0]=indexed(0,raw(r.n[0]));}if(!found)return io.status==Status::applied;
  r.b=0;r.a=wrap(I(raw(r.r[0]))*unit-I(r.y1)*unit);io.put(Space::x,r.r[0],0);r.b=wrap(I(raw(r.r[7]))*unit-r.a);r.x1=0x4a000;r.x0=0x2000;if(r.b<I(r.x1)*unit)r.b=wrap(r.b+I(r.x0)*unit);r.r[7]=bits(transfer(r.b));r.b=wrap(I(io.get(Space::x,0x17))*unit-r.a);if(r.b<I(r.x1)*unit)r.b=wrap(r.b+I(r.x0)*unit);io.put(Space::x,0x17,transfer(r.b));r.x1=raw(0xedc987);io.put(Space::y,0x4a00b,r.x1);return io.status==Status::applied;}
 case 0x53c6f:{r.a=I(io.get(Space::y,0x4a00b))*unit;r.x1=raw(0xedc987);if(r.a!=I(r.x1)*unit)return call(0x53e85);if(!call(0x560ed)||!call(0x56103))return false;
  r.a=I(io.get(Space::x,0x55247))*unit;r.x1=5;r.a=wrap(r.a+I(r.x1)*unit);r.n[0]=32;r.r[0]=bits(transfer(r.a));r.x0=0;io.put(Space::x,0x53c60,0);r.r[0]=indexed(0,raw(r.n[0]));
  for(unsigned at:{0x55865u,0x548d4u,0x53c59u,0x53c61u,0x53c62u,0x53c63u,0x53c64u}){r.x0=io.get(Space::x,at);io.put(Space::y,r.r[0],r.x0);r.r[0]=indexed(0,raw(r.n[0]));}
  r.a=I(io.get(Space::x,0x55247))*unit;r.x1=21;r.a=wrap(r.a+I(r.x1)*unit);r.x0=0x800;r.r[0]=bits(transfer(r.a));r.a=wrap(r.a+I(r.x0)*unit);r.b=0;io.put(Space::x,0x53c57,transfer(r.a));io.put(Space::y,r.r[0],0);io.put(Space::x,0x53c55,raw(r.r[0]));
  r.a=I(io.get(Space::x,0x55247))*unit;r.x1=11;r.a=wrap(r.a+I(r.x1)*unit);r.r[0]=bits(transfer(r.a));r.r[0]=indexed(0,raw(r.n[0]));r.x0=io.get(Space::y,r.r[0]);r.r[0]=indexed(0,raw(r.n[0]));r.a=shift(4*unit,16);r.b=I(io.get(Space::x,0x48293))*unit;r.a=wrap(r.a+I(r.x0)*unit);r.x0=io.get(Space::x,0x55865);if(r.b)r.a=I(r.x0)*unit;io.put(Space::x,0x55865,high(r.a));
  for(unsigned at:{0x53c58u,0x53c5au,0x53c65u,0x53c66u,0x53c67u,0x53c68u}){r.x0=io.get(Space::y,r.r[0]);r.r[0]=indexed(0,raw(r.n[0]));io.put(Space::x,at,r.x0);}
  r.a=I(io.get(Space::x,0x55247))*unit;r.x1=27;r.a=wrap(r.a+I(r.x1)*unit);r.r[0]=bits(transfer(r.a));return call(0x53cdc);}
 case 0x53cdc:{r.b=I(io.get(Space::y,r.r[0]))*unit;r.r[0]=indexed(0,raw(r.n[0]));if(!r.b)return io.status==Status::applied;r.b=wrap(r.b-I(0x123456)*unit+I(0x53c69)*unit);r.r[2]=bits(transfer(r.b));if(r.b<I(0x53c69)*unit)return io.status==Status::applied;r.r[5]=bits(io.get(Space::x,r.r[2]));if(r.b>=I(0x53c6f)*unit)return io.status==Status::applied;return call(r.r[5]);}
 case 0x102:{r.b=I(raw(r.r[1]))*unit;r.x0=io.get(Space::x,0x54131);r.a=I(io.get(Space::x,indexed(1,1)))*unit;if(!r.b)r.a=I(r.x0)*unit;r.x1=io.get(Space::x,0x54133);if(!r.a)return io.status==Status::applied;io.put(Space::x,0x54132,transfer(r.a));const bool loaded=r.a==I(r.x1)*unit;r.x0=0x1f38;if(loaded)r.a=I(r.x0)*unit;r.r[1]=bits(transfer(r.a));return io.status==Status::applied;}
 case 0x519b2:io.put(Space::x,r.r[2],transfer(r.a));return io.status==Status::applied;
 case 0x55aac:r.y1=transfer(r.a);r.b=0;r.y0=9;io.put(Space::x,0x559fa,0);return call(0x53bdc);
 case 0x55a4d:{r.a=I(io.get(Space::x,0x559fa))*unit;r.r[1]=0;if(r.a&&!call(0x55aac))return false;
  while(io.status==Status::applied){if(!call(0x102))return false;if(!r.a)return true;r.a=I(io.get(Space::x,indexed(1,0x2a)))*unit;r.r[4]=bits(transfer(r.a));if(!r.a)continue;io.put(Space::x,0x559fc,raw(r.r[4]));r.r[4]=bits(io.get(Space::x,indexed(4,0)));
   bool nextProgram=false;while(!nextProgram&&io.status==Status::applied){r.b=wrap(I(io.get(Space::x,indexed(4,7)))*unit+unit);r.a=I(io.get(Space::x,indexed(4,4)))*unit;r.x1=io.get(Space::x,indexed(4,5));io.put(Space::x,indexed(4,7),transfer(r.b));io.put(Space::x,0x559fb,raw(r.r[4]));
    if(r.a!=I(r.x1)*unit){r.n[2]=bits(io.get(Space::x,indexed(4,2)));r.r[6]=bits(io.get(Space::x,indexed(4,3)));r.x0=io.get(Space::x,0x54132);r.b=I(io.get(Space::x,0x54133))*unit;r.r[2]=0;if(r.b!=I(r.x0)*unit)r.r[2]=r.r[6];r.b=I(io.get(Space::x,indexed(4,6)))*unit;r.a=wrap(r.a+r.b);
     if(r.b>0&&r.a>I(r.x1)*unit)r.a=I(r.x1)*unit;else if(r.b<0&&r.a<I(r.x1)*unit)r.a=I(r.x1)*unit;r.r[2]=indexed(2,raw(r.n[2]));r.r[5]=bits(io.get(Space::x,indexed(4,8)));io.put(Space::x,indexed(4,4),transfer(r.a));io.put(Space::x,r.r[2],transfer(r.a));r.y0=transfer(r.a);if(!call(r.r[5]))return false;
    }else{r.x0=0x2b1;if(r.b>=I(r.x0)*unit){r.a=I(io.get(Space::x,0x559fa))*unit;if(!r.a){r.x1=io.get(Space::x,0x559fc);r.b=I(raw(r.r[4]))*unit;r.r[2]=bits(r.x1);if(r.b==I(r.x1)*unit){io.put(Space::x,0x559fa,raw(r.r[4]));r.a=0;io.put(Space::x,indexed(1,0x2a),0);nextProgram=true;continue;}
      r.x0=io.get(Space::x,indexed(4,0));io.put(Space::x,indexed(2,0),r.x0);r.a=I(io.get(Space::x,indexed(1,0x2a)))*unit;const bool last=r.a==r.b;io.put(Space::x,0x559fb,raw(r.r[2]));if(last)r.a=I(r.x1)*unit;io.put(Space::x,0x559fa,raw(r.r[4]));io.put(Space::x,indexed(1,0x2a),transfer(r.a));if(last){nextProgram=true;continue;}
     }}
    }
    r.r[4]=bits(io.get(Space::x,0x559fb));r.a=I(io.get(Space::x,indexed(1,0x2a)))*unit;r.x0=raw(r.r[4]);io.put(Space::x,0x559fc,raw(r.r[4]));nextProgram=r.a==I(r.x0)*unit;r.r[4]=bits(io.get(Space::x,indexed(4,0)));
   }
  }return false;
 }
 case 0x19b:r.b=0;r.x0=0x101;io.put(Space::x,0x482c0,r.x0);io.put(Space::x,0x482be,0);return io.status==Status::applied;
 case 0x5592d:r.r[0]=bits(io.get(Space::x,0x55863));r.m[0]=0x7fd;io.put(Space::x,r.r[0],r.y0);step(0);io.put(Space::x,0x55863,raw(r.r[0]));r.m[0]=r.m[1];return io.status==Status::applied;
 case 0x55920:r.b=I(io.get(Space::x,0x55866))*unit;if(!r.b)return call(0x522de);r.a=I(r.y0)*unit;r.x0=-0xb0000;if(r.a==I(r.x0)*unit)r.b=0;io.put(Space::x,0x55866,transfer(r.b));return !r.b?call(0x522de):call(0x5592d);
 case 0x522dc:return call(0x55920);
 case 0x523d3:r.a=I(io.get(Space::x,0x48157))*unit;if(!r.a)return io.status==Status::applied;r.y0=io.get(Space::x,0x482b9);return call(0x523df);
 case 0x523da:r.a=I(io.get(Space::x,0x48157))*unit;r.y0=io.get(Space::x,0x482bd);return !r.a?io.status==Status::applied:call(0x523df);
 case 0x523df:if(!call(0x523b9))return false;r.y0=io.get(Space::x,0x482bd);return io.status==Status::applied;
 case 0x522de:case 0x522a8:{const bool externalByte=entry==0x522de;
  r.a=I(r.y0)*unit;r.r[2]=bits(io.get(Space::x,0x482c0));io.put(Space::x,0x482bd,r.y0);
  if(r.a>=0&&!jsr(r.r[2],externalByte?0x522e3:0x522ad))return false;
  r.a=I(io.get(Space::x,0x482bd))*unit;
  if(r.a<0&&!jsr(0x522e9,externalByte?0x522e7:0x522b1))return false;
  if(externalByte)return call(0x523da);
  r.a=I(io.get(Space::x,0x482e2))*unit;return r.a>0?call(0x523df):io.status==Status::applied;
 }
 case 0x522e9:{r.a=I(r.y0)*unit;r.x0=-0x100000;if(r.a>=I(r.x0)*unit)return call(0x52367);r.x0=0x10000;io.put(Space::x,0x482be,r.x0);r.a=I(r.y0)*unit;r.x0=-0x400000;r.a=wrap(r.a-I(r.x0)*unit);r.x0=0x200000;
  bool oneByte=false;if(r.a>=0){r.a=wrap(r.a-I(r.x0)*unit);r.x0=0x100000;oneByte=r.a<0;}io.put(Space::x,0x482b9,r.y0);r.x0=oneByte?0x52310:0x52305;io.put(Space::x,0x482c0,r.x0);return io.status==Status::applied;}
 case 0x52303:if(!call(0x523d3))return false;[[fallthrough]];
 case 0x52305:io.put(Space::x,0x482ba,r.y0);r.x0=0x52313;io.put(Space::x,0x482be,r.x0);io.put(Space::x,0x482c0,r.x0);return io.status==Status::applied;
 case 0x5230e:if(!call(0x523d3))return false;[[fallthrough]];
 case 0x52310:r.x0=0x5230e;break;
 case 0x52313:r.x0=0x52303;break;
 case 0x52367:{r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xff000000ffffffu)|(std::uint64_t(r.a)&0x000f0000000000u),56);r.b=I(0x482d1)*unit;r.x0=high(r.a);r.b=wrap(r.b+2*I(r.x0)*128);r.r[2]=bits(transfer(r.b));r.r[2]=bits(io.get(Space::y,r.r[2]));return call(r.r[2]);}
 case 0x52377:r.a=0;r.x0=0x10000;io.put(Space::x,0x482c9,r.x0);io.put(Space::x,0x482c8,0);return io.status==Status::applied;
 // System F4 starts the host packet descriptor. Both packed MIDI queues
 // advance the same callback/descriptor state through this table.
 case 0x5256c:{
  r.a=I(io.get(Space::x,0x482e3))*unit;
  if(r.a)return call(0x5258d);
  r.b=0;r.x0=0x47b51;
  io.put(Space::y,0x482e5,r.x0);io.put(Space::x,0x482bf,r.x0);
  io.put(Space::x,0x482e2,0);r.r[0]=0x482f0;
  return call(0x5259a);
 }
 case 0x5257b:{
  r.a=wrap(-I(io.get(Space::x,0x48157))*unit);r.x0=0x101;r.b=0;
  io.put(Space::x,0x482c0,r.x0);io.put(Space::x,0x482be,transfer(r.a));io.put(Space::x,0x482bf,0);
  return io.status==Status::applied;
 }
 case 0x5258d:
  r.a=0;r.x0=0x101;io.put(Space::x,0x482c0,r.x0);io.put(Space::x,0x482bf,0);
  return io.status==Status::applied;
 case 0x52594:
  r.r[0]=bits(io.get(Space::y,0x482e4));step(0);[[fallthrough]];
 case 0x5259a:
  io.put(Space::y,0x482e4,raw(r.r[0]));r.x0=io.get(Space::y,r.r[0]);
  io.put(Space::x,0x482c0,r.x0);return io.status==Status::applied;
 case 0x525af:{
  r.r[0]=bits(io.get(Space::y,0x482e4));step(0);r.r[2]=bits(io.get(Space::y,r.r[0]));
  io.put(Space::y,0x482eb,r.y0);r.x0=io.get(Space::y,r.r[2]);step(2);
  if(io.status!=Status::applied)return false;
  if(r.x0<0||r.x0>256){io.status=Status::invalidInput;return false;}
  for(int i=0;i<r.x0&&io.status==Status::applied;++i){
   r.a=I(io.get(Space::y,r.r[2]))*unit;step(2);
   if(r.a==I(r.y0)*unit){r.r[0]=bits(io.get(Space::y,r.r[2]));return call(0x5259a);}
   step(2);
  }
  return call(0x5257b);
 }
 case 0x525c4:
  r.r[0]=bits(io.get(Space::y,0x482e4));step(0);r.a=I(io.get(Space::y,r.r[0]))*unit;step(0);
  return call(r.a==I(r.y0)*unit?0x5259a:0x5257b);
 case 0x525e0:{
  // Single packet encodes the displayed part and mode in one input byte.
  r.y0=raw(bits(r.y0)&~0x700000u);
  r.a=wrap(256*I(r.y0));
  if(r.a>=16*unit)return call(0x5257b);
  r.b=wrap(I(0x48469)*unit+256*I(r.y0));r.r[2]=bits(transfer(r.b));
  io.put(Space::y,0x482e7,r.y0);r.r[1]=bits(io.get(Space::x,r.r[2]));
  io.put(Space::y,0x482e6,raw(r.r[1]));
  return call(0x52594);
 }
 case 0x52672:{
  const auto control=io.get(Space::x,0xffffc2);
  io.put(Space::x,0xffffc2,raw(bits(control)&~2u));r.r[5]=0x47b51;
  io.put(Space::y,0x482e5,raw(r.r[5]));
  if(bits(r.y0)&0x400000u){
   r.r[5]=0x48175;io.put(Space::y,0x48479,raw(r.r[5]));
   r.b=0;r.r[1]=bits(io.get(Space::x,0x48469));
   io.put(Space::y,0x482eb,r.y0);io.put(Space::y,0x482e6,raw(r.r[1]));
   io.put(Space::y,0x481a8,0);
   if(!jsr(0x52f75,0x52687))return false;
   r.b=I(io.get(Space::y,0x48467))*unit;io.put(Space::y,0x48467,raw(r.r[0]));
   if(!r.b&&!jsr(0x5362b,0x5268d))return false;
   if(!jsr(0x51474,0x5268f))return false;
   r.y0=io.get(Space::y,0x482eb);
  }
  return call(0x525e0);
 }
 case 0x52692:
  r.r[5]=bits(io.get(Space::y,0x482e5));r.a=I(raw(r.r[5]))*unit;
  if(r.a>=I(0x47f51)*unit)return call(0x561aa);
  io.put(Space::x,r.r[5],r.y0);step(5);step(5);
  io.put(Space::y,0x482e5,raw(r.r[5]));
  return io.status==Status::applied;
 case 0x52f75:{
  // P52F75 replays the selected preset's value/callback records. Once the
  // cursor advances, the original handler may replace it before the next row.
  for(unsigned record=0;record<=512&&io.status==Status::applied;++record){
   r.r[2]=bits(io.get(Space::y,0x48479));r.r[1]=bits(io.get(Space::y,0x482e6));
   if(!call(0x1d6))return false;
   r.y0=io.get(Space::x,r.r[2]);step(2);step(2);
   io.put(Space::y,0x48479,raw(r.r[2]));
   r.r[2]=indexed(2,-1);r.r[0]=bits(io.get(Space::x,r.r[2]));r.r[2]=indexed(2,-1);
   r.x0=0x52f89;r.b=I(raw(r.r[0]))*unit;
   if(r.b==I(r.x0)*unit)return io.status==Status::applied;
   if(record==512)break;
   r.a=I(r.y0)*unit;r.x0=r.y0;
   if(!jsr(r.r[0],0x52f88))return false;
  }
  if(io.status==Status::applied)io.status=Status::invalidInput;
  return false;
 }
 case 0x51dc5:{
  r.a=0;r.r[0]=0x481ab;
  for(unsigned row=0;row<20&&io.status==Status::applied;++row){
   io.put(Space::x,r.r[0],0);step(0);
  }
  if(!call(0x1d6))return false;
  r.a=0;r.b=0;
  const auto sx=[&](Word value){io.put(Space::x,indexed(1,0xb3),value);};
  const auto sy=[&](Word value){io.put(Space::y,indexed(4,0xb3),value);};
  const auto advance=[&]{step(1);step(4);};
  const auto clearSources=[&]{
   for(unsigned row=0;row<3&&io.status==Status::applied;++row){
    sx(0);sy(0);advance();sx(0);advance();
   }
  };
  clearSources();
  for(unsigned row=0;row<2&&io.status==Status::applied;++row){sy(0);advance();}
  clearSources();
  for(unsigned row=0;row<20&&io.status==Status::applied;++row){
   sx(0);sy(transfer(r.b));r.b=wrap(r.b+3*unit);advance();
  }
  r.x0=0x481c0;r.x1=1;
  for(unsigned row=0;row<20&&io.status==Status::applied;++row){
   sx(r.x0);sy(0);advance();sx(0);sy(r.x1);advance();sx(0);advance();
  }
  return io.status==Status::applied;
 }
 case 0x52742:{
  const bool migrated=canonical_single_upgrade::migrate(r,io);
  if(io.status!=Status::applied)return false;
  if(migrated&&!jsr(0x529cd,0x529c5))return false;
  r.x0=0;io.put(Space::x,0x47b53,0);
  return migrated?io.status==Status::applied:call(0x529ed);
 }
 case 0x529ed:
  r.a=I(io.get(Space::y,0x48352))*unit;
  if(r.a)return call(0x529cd);
  r.r[0]=bits(io.get(Space::x,0x2a));r.m[0]=0x27f;r.x0=raw(0xf4f4f4);
  r.r[0]=indexed(0,-1);io.put(Space::x,r.r[0],r.x0);
  return call(0x529f9);
 case 0x529cd:{
  r.x0=0;io.put(Space::y,0x48352,0);r.r[0]=bits(io.get(Space::x,0x2a));r.m[0]=0x27f;
  r.n[2]=2;r.r[2]=0x47f4f;
  const auto take=[&]{
   r.x0=io.get(Space::x,r.r[2]);r.r[2]=indexed(2,-2);
   return I(r.x0);
  };
  const auto pack=[&]{
   r.a=wrap(r.a+65536*take());r.a=wrap(r.a+unit*take());
   io.put(Space::x,r.r[0],high(r.a));r.r[0]=indexed(0,-1);
  };
  r.x0=io.get(Space::x,0x47b53);r.a=wrap(256*I(r.x0));r.r[0]=indexed(0,-1);pack();
  for(unsigned row=0;row<170&&io.status==Status::applied;++row){r.a=wrap(256*take());pack();}
  r.x0=raw(0xf400f4);io.put(Space::x,r.r[0],r.x0);
  return call(0x529f9);
 }
 case 0x529f9:{
  r.m[0]=r.m[1];io.put(Space::x,0x2a,raw(r.r[0]));
  const auto control=io.get(Space::x,0xffffc2);
  io.put(Space::x,0xffffc2,raw(bits(control)|2u));
  return io.status==Status::applied;
 }
 case 0x561aa:{
  r.y0=io.get(Space::y,0x482e7);
  r.b=wrap(I(0x48469)*unit+256*I(r.y0));r.r[2]=bits(transfer(r.b));
  r.r[1]=bits(io.get(Space::x,r.r[2]));if(!call(0x1d6))return false;
  io.put(Space::x,0,raw(r.r[1]));io.put(Space::y,0,raw(r.r[4]));
  if(!call(0x24c)||!jsr(0x541fe,0x561bb))return false;
  r.r[1]=bits(io.get(Space::x,0));r.r[4]=bits(io.get(Space::y,0));r.b=0;
  io.put(Space::y,0x482e6,raw(r.r[1]));io.put(Space::y,0x481a6,raw(r.r[1]));
  io.put(Space::y,0x481a7,0);
  if(!jsr(0x51dc5,0x561c5)||!jsr(0x52742,0x561c7))return false;
  r.r[5]=0x47b51;io.put(Space::y,0x48479,raw(r.r[5]));
  if(!jsr(0x52f75,0x561cd))return false;
  r.b=I(raw(bits(io.get(Space::x,indexed(1,0x9f)))&0xff0000u))*unit;
  if(!r.b&&!jsr(0x5191f,0x561d3))return false;
  r.x0=0;io.put(Space::y,0x481a6,0);
  return call(0x5258d);
 }
 case 0x558e2:r.x0=0x558e9;io.put(Space::x,0x482c0,r.x0);io.put(Space::x,0x482be,r.x0);return io.status==Status::applied;
 case 0x558e9:io.put(Space::x,0x5586d,r.y0);r.x0=0x558f0;io.put(Space::x,0x482c0,r.x0);return io.status==Status::applied;
 case 0x522be:{while(io.status==Status::applied){r.b=0;r.a=I(io.get(Space::x,0x26))*unit;r.x0=io.get(Space::x,0x25);r.r[0]=bits(transfer(r.a));if(r.a==I(r.x0)*unit){r.a=I(io.get(Space::x,0x482be))*unit;r.x0=0x522be;io.put(Space::x,0x482c2,r.x0);return r.a<=0?call(0x5226e):io.status==Status::applied;}
   const auto blocked=io.get(Space::x,0x5586a);r.a=I(io.get(Space::x,0x482be))*unit;if(blocked&&r.a<=0)return io.status==Status::applied;r.m[0]=0x7f;r.x0=-0x10000;io.put(Space::x,0x482c8,0);r.a=I(io.get(Space::x,r.r[0]))*unit;step(0);r.a=dsp_lab::sign_extend((std::uint64_t(r.a)&0xff000000ffffffu)|(std::uint64_t(bits(high(r.a))&bits(r.x0))<<24),56);io.put(Space::x,0x26,raw(r.r[0]));r.m[0]=r.m[1];r.y0=high(r.a);if(!call(0x522dc))return false;
  }return false;}
 case 0x5226e:{r.a=I(io.get(Space::x,0x28))*unit;r.x0=io.get(Space::x,0x27);const bool empty=r.a==I(r.x0)*unit;r.x0=io.get(Space::x,0x482c0);if(empty)return io.status==Status::applied;io.put(Space::x,0x482c1,r.x0);return call(0x52275);}
 case 0x52275:{while(io.status==Status::applied){r.a=I(io.get(Space::x,0x28))*unit;r.x0=io.get(Space::x,0x27);r.r[0]=bits(transfer(r.a));if(r.a==I(r.x0)*unit){r.a=I(io.get(Space::x,0x482bf))*unit;r.x0=0x52275;io.put(Space::x,0x482c2,r.x0);return !r.a?call(0x522b7):io.status==Status::applied;}
   const auto blocked=io.get(Space::x,0x5586a);r.a=I(io.get(Space::x,0x482bf))*unit;if(blocked&&!r.a)return io.status==Status::applied;r.m[0]=0x1ff;r.b=I(io.get(Space::x,r.r[0]))*unit;step(0);io.put(Space::x,0x28,raw(r.r[0]));r.m[0]=r.m[1];const auto packed=bits(high(r.b));r.a=I((packed>>16)&0xffu)<<40;io.put(Space::x,0x482c7,transfer(r.b));r.y0=high(r.a);if(!jsr(0x522a8,0x5228f))return false;
   for(unsigned offset:{8u,0u}){r.b=I(io.get(Space::x,0x482c7))*unit;r.a=I((bits(high(r.b))>>offset)&0xffu)<<40;r.y0=high(r.a);if(!jsr(0x522a8,offset?0x52297:0x5229f))return false;}
  }return false;}
 case 0x522b7:{r.a=I(io.get(Space::x,0x26))*unit;r.x0=io.get(Space::x,0x25);const bool empty=r.a==I(r.x0)*unit;r.x0=io.get(Space::x,0x482c1);if(empty)return io.status==Status::applied;io.put(Space::x,0x482c0,r.x0);return call(0x522be);}
 case 0xd8f:{r.b=0;r.r[0]=bits(io.get(Space::x,0x482c2));const auto active=io.get(Space::x,0x482c9);r.a=I(io.get(Space::x,0x482c8))*unit;if(!active)return call(r.r[0]);r.a=wrap(r.a+unit);const bool timeout=r.a==I(0x2ee)*unit;io.put(Space::x,0x482c8,transfer(r.a));if(!timeout)return call(r.r[0]);io.put(Space::x,0x482c9,0);if(!call(r.r[0]))return false;return call(0x5362b);}
 case 0x5586e:{
  r.a=I(io.get(Space::x,0x5413b))*unit;r.x0=io.get(Space::y,0x2a);r.a=wrap(r.a-I(r.x0)*unit);r.y1=0x3ff;r.b=I(io.get(Space::x,0x5586b))*unit;if(r.a>I(r.y1)*unit)r.a=I(r.y1)*unit;r.x1=16;
  if(r.b>r.a){r.b=wrap(r.b-I(r.x1)*unit);if(r.b<r.a)r.b=r.a;}else{r.b=wrap(r.b+I(r.x1)*unit);if(r.b>r.a)r.b=r.a;}
  r.r[5]=bits(io.get(Space::x,0x5595e));r.a=I(io.get(Space::x,0x5412e))*unit;io.put(Space::x,0x5586b,transfer(r.b));if(!r.a)r.b=I(r.y1)*unit;io.put(Space::x,0x5586c,transfer(r.b));if(!call(r.r[5]))return false;
  r.b=I(io.get(Space::x,0x55865))*unit;r.a=shift(I(io.get(Space::y,0x16))*unit,16);r.b=wrap(r.b+r.a);r.a=I(io.get(Space::x,0x55867))*unit;io.put(Space::x,0x55865,high(r.b));if(r.a){
   bool draining=true;while(draining&&io.status==Status::applied){r.b=I(io.get(Space::x,0x55865))*unit;r.a=I(io.get(Space::x,0x55869))*unit;r.a=wrap(r.a-r.b);r.x0=io.get(Space::x,0x5586c);r.a=dsp_lab::runtime::detail::floorShiftI64<10>(I(high(r.a))*unit);r.a=wrap(r.a-I(r.x0)*unit);if(r.a>0)break;
    r.b=I(io.get(Space::x,0x482be))*unit;bool blocked=r.b>0;if(!blocked){r.b=I(io.get(Space::x,0x482bf))*unit;blocked=r.b!=0;}if(blocked){r.x0=0x10000;io.put(Space::x,0x5586a,r.x0);break;}
    r.x0=0;io.put(Space::x,0x5586a,0);r.x0=io.get(Space::x,0x55869);io.put(Space::x,0x55868,r.x0);
    while(io.status==Status::applied){r.m[0]=0x7fd;r.a=I(io.get(Space::x,0x55864))*unit;r.x0=io.get(Space::x,0x55863);r.r[0]=bits(transfer(r.a));if(r.a==I(r.x0)*unit){r.x0=0;io.put(Space::x,0x55866,0);io.put(Space::x,0x55867,0);draining=false;break;}
     r.a=I(io.get(Space::x,0x53c60))*unit;if(r.a){draining=false;break;}r.y0=io.get(Space::x,r.r[0]);step(0);r.a=I(r.y0)*unit;r.x0=-0xb0000;io.put(Space::x,0x55864,raw(r.r[0]));if(r.a==I(r.x0)*unit){r.y0=io.get(Space::x,r.r[0]);step(0);io.put(Space::x,0x55869,r.y0);io.put(Space::x,0x55864,raw(r.r[0]));break;}r.m[0]=r.m[1];if(!call(0x522de))return false;
    }
   }
  }
  r.y1=io.get(Space::x,0x55868);r.a=I(r.y1)*unit;r.b=I(io.get(Space::x,0x55865))*unit;r.a=I(high(wrap(r.a-r.b)))*unit;r.x0=0x10000;if(r.a<=0)r.b=wrap(r.b-I(r.x0)*unit);else r.b=I(r.y1)*unit;io.put(Space::x,0x55868,high(r.b));r.m[0]=r.m[1];return io.status==Status::applied;
 }
 default:return canonical_clock::detail::execute(entry,r,io,downstream);
 }
 // Shared P52315 tail, reached only by52310/52313 after their actual X0.
 io.put(Space::x,0x482c0,r.x0);r.a=0;r.y1=io.get(Space::x,0x482ba);r.b=I(io.get(Space::x,0x482b9))*unit;io.put(Space::x,0x482be,0);return call(0x5231d);
}
} // namespace detail
// Actual frame/queue call bodies. A supplied callback must implement its real
// nested service. Default unknown calls reject with no register/journal commit.
template<class Read,class WriteJournal,class Calls=RejectCalls>Status process(unsigned entry,Registers& registers,const Read& read,WriteJournal& writes,const Calls& calls={},
 const ReturnStack* stack=nullptr,std::optional<unsigned> loopAddress=std::nullopt)noexcept {
 for(unsigned i=0;i<8;++i)if(registers.r[i]>0xffffffu||registers.n[i]>0xffffffu||registers.m[i]>0xffffffu)return Status::invalidInput;
 if(!wave_cache::word(registers.x0)||!wave_cache::word(registers.x1)||!wave_cache::word(registers.y0)||!wave_cache::word(registers.y1)||registers.a<-(I(1)<<55)||registers.a>=(I(1)<<55)||registers.b<-(I(1)<<55)||registers.b>=(I(1)<<55))return Status::invalidInput;
 if((stack&&(!stack->valid()||entry!=0x52275))||(loopAddress&&*loopAddress>0xffffffu))return Status::invalidInput;
 auto next=registers;auto pending=writes;canonical_clock::detail::IO<Read,WriteJournal> io{read,pending};if(!detail::execute(entry,next,io,calls,stack,loopAddress)||io.status!=Status::applied)return io.status==Status::applied?Status::unsupportedCall:io.status;registers=next;writes=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_frame_service
