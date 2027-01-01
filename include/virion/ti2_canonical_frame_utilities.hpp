#pragma once
#include "ti2_canonical_voice_initialization.hpp"
#include "ti2_canonical_load_governor.hpp"
namespace virion::ti2::canonical_frame_utilities {
using namespace canonical_voice_initialization;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedEntry,unsupportedCall,excludedExternalInput};
struct Result {Status status=Status::applied;unsigned endpoint=0;explicit operator bool()const noexcept{return status==Status::applied;}};
struct Reject {template<class Read,class Writes>Status operator()(unsigned,Registers&,const Read&,Writes&)const noexcept{return Status::unsupportedCall;}};
template<class Read,class Writes,class Calls>class Machine:public canonical_activation::Machine<Read,Writes>{
 using Base=canonical_activation::Machine<Read,Writes>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::wrap;using Base::low;using Base::q;
 Calls& calls;Result issue{};
 Machine(const Read&read,Writes&w,Registers&r,Calls&calls):Base{read,w,r},calls(calls){}
 Result result()const noexcept{using S=linked_shrink::Status;const auto s=this->status;return s==S::applied?issue:Result{s==S::missingWord?Status::missingWord:s==S::invalidAddress?Status::invalidAddress:s==S::capacity?Status::capacity:s==S::unsupportedAddressing?Status::unsupportedAddressing:Status::invalidInput};}
 bool good()const noexcept{return bool(result());}
 static Word transfer(I a)noexcept{return wave_cache::transfer(a);}
 static void left(I& a,unsigned n)noexcept{a=wrap(I(std::uint64_t(a)<<(n&63u)));}
 static void right(I& a,unsigned n)noexcept{for(unsigned i=0;i<(n&63u);++i)a=dsp_lab::runtime::detail::floorShiftI64<1>(a);}
 static void mask(I& a,unsigned m)noexcept{a=wrap(I((std::uint64_t(a)&~(std::uint64_t(0xffffff)<<24))|(((std::uint64_t(a)>>24)&m)<<24)));}
 bool external(unsigned entry)noexcept{if(!good())return false;const auto read=[&](Space s,unsigned a)->std::optional<Word>{const auto key=canonical_bus::key(s,a);if(!key){this->status=linked_shrink::Status::invalidAddress;return {};}auto v=this->writes.latest(*key);if(!v)v=this->original(s,a);if(!v||!wave_cache::word(*v)){this->status=linked_shrink::Status::missingWord;return {};}return v;};const auto s=canonical_registers::callReceiver(calls,entry,r,read,this->writes,nullptr,std::nullopt);if(s!=Status::applied)issue={s,entry};return good();}
 void geometry530C4()noexcept{
  r.b=I(y(0x55fda))*q;r.x1=y(0x56267);if(r.b>I(r.x1)*q)r.b=I(r.x1)*q;r.y0=y(0x16);r.a=I(r.y0)*q;r.y1=transfer(r.b);left(r.a,bits(r.y1));finishGeometry();r.a=I(y(0x55fd9))*q;r.b=r.a;right(r.b,bits(r.y1));r.b=wrap(r.b-I(r.y0)*q);r.a=wrap(r.a-I(r.y0)*q);sy(0x48570,transfer(r.b));r.m[6]=bits(transfer(r.a));
 }
 void finishGeometry()noexcept{
  sy(0x4856f,transfer(r.b));r.b=wrap(r.b-I(r.y0)*q);sy(0x4856c,transfer(r.a));r.a=wrap(r.a-I(r.y0)*q);r.b=wrap(r.b-I(r.y0)*q);sy(0x4856d,transfer(r.a));r.a=wrap(r.a+I(r.y0)*q);sy(0x4856b,transfer(r.b));right(r.a,1);sy(0x4856e,transfer(r.a));
 }
 void snapshot549E7()noexcept{r.x0=0;put(0x548d8,r.x0);put(0x548d9,r.x0);put(0x548db,r.x0);r.x0=get(0x548d3);put(0x548d0,r.x0);r.x0=get(0x548dd);r.a=0;put(0x548dc,r.x0);put(0x548dd,transfer(r.a));}
 void counter5CE77()noexcept{
  r.a=wrap(I(get(0x1fae))*q-I(0x40)*q);if(r.a<0)r.a=0;r.b=I(get(0x1fab))*q;put(0x1fae,transfer(r.a));if(!r.b||!good())return;r.a=I(get(0x1fac))*q;r.x0=get(0x5ce76);const bool equal=r.a==I(r.x0)*q;r.b=I(y(0x5ce75))*q;if(!equal)r.b=0;put(0x5ce76,transfer(r.a));sy(0x5ce75,transfer(r.b));if(!equal||!good())return;r.b=wrap(r.b+q);r.a=0;r.x0=0x18;sy(0x5ce75,transfer(r.b));if(r.b<I(r.x0)*q||!good())return;put(0x1fab,transfer(r.a));
 }
 void telemetry6F827()noexcept{sy(0x6f81a,stored(r.r[0]));sy(0x6f81b,stored(r.m[0]));r.r[0]=bits(y(0x6f819));r.m[0]=0xffb;put(r.r[0],r.y0);step(0,1);sy(0x6f819,stored(r.r[0]));r.r[0]=bits(y(0x6f81a));r.m[0]=bits(y(0x6f81b));}
 void telemetry54B70()noexcept{
  r.a=I(get(0x55248))*q;r.x0=get(0x545fc);r.a=wrap(r.a-I(r.x0)*q);mask(r.a,0xfff000);r.y0=get(0x54b6f);r.b=0;r.a=wrap(r.a+I(r.y0)*q);put(0x54b6f,transfer(r.b));r.y0=transfer(r.a);telemetry6F827();r.y0=get(0x548cf);telemetry6F827();r.a=I(get(0x548d0))*q;mask(r.a,0xfff000);r.b=I(get(0x5412f))*q;r.a=wrap(r.a+r.b);r.y0=transfer(r.a);telemetry6F827();r.a=I(get(0x548d8))*q;left(r.a,3);r.y0=get(0x548d4);r.a=wrap(r.a+I(r.y0)*q);r.x0=get(0x5412e);mask(r.a,0xfff000);r.a=wrap(r.a+I(r.x0)*q);r.y0=transfer(r.a);telemetry6F827();r.y0=get(0x548dc);
 }
 void inputPrefix5F236()noexcept{
  r.a=I(get(0x5f22f))*q;r.x0=0x261;r.a=wrap(r.a-I(r.x0)*q);if(r.a<0)r.a=0;put(0x5f22f,transfer(r.a));const auto opcode=get(0x5f54d);if(!good())return;if(bits(opcode)!=0xc&&!external(0x5f54d))return;r.a=I(get(0x5f158))*q;if(!r.a||!good())return;r.a=I(get(0x53eba))*q;if(r.a||!good())return;r.a=I(get(0x55248))*q;r.x0=0x400000;if(r.a<=I(r.x0)*q){issue={Status::excludedExternalInput,0x5f25b};return;}r.r[5]=bits(get(0x5f163));r.m[5]=0xac3;r.x0=get(at(5,-1));put(r.r[5],r.x0);step(5,1);put(0x5f163,stored(r.r[5]));r.m[5]=r.m[0];
 }
 void clear552F3()noexcept{
  r.a=I(get(0x55248))*q;if(r.a>I(0x380000)*q||!good())return;r.r[1]=bits(y(0x55251));r.n[5]=bits(y(0x55252));r.n[1]=5;if(r.n[5]>1024){issue={Status::invalidInput,0x552f3};return;}const auto count=r.n[5];for(unsigned i=0;i<count&&good();++i){r.a=I(y(at(1,3)))*q;r.x0=y(at(1,4));r.r[5]=bits(y(r.r[1]));r.a=wrap(r.a+I(r.x0)*q);if(!r.a){if(r.r[5]==0x530f5)execute(0x530f5);else if(!external(r.r[5]))return;r.r[6]=bits(transfer(r.a));r.b=0;const auto words=bits(r.y0);if(words>65536){issue={Status::invalidInput,0x552f3};return;}for(unsigned n=0;n<words&&good();++n){sy(r.r[6],transfer(r.b));step(6,stored(r.n[6]));}}step(1,stored(r.n[1]));}
 }
 void execute(unsigned entry)noexcept{
  switch(entry){case 0x548ea:{canonical_load_governor::Frontier frontier;const auto status=canonical_load_governor::process(canonical_load_governor::Entry::service548EA,r,this->original,this->writes,frontier);using S=canonical_load_governor::Status;if(status!=S::applied)issue={status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::unsupportedCall?Status::unsupportedCall:Status::invalidInput,entry};break;}case 0x530c4:geometry530C4();break;case 0x530e1:r.a=0;r.m[6]=bits(y(0x4856d));sy(0x48571,transfer(r.a));break;case 0x530e7:r.n[6]=bits(y(0x4856c));r.r[2]=bits(y(0x48571));r.n[2]=r.n[6];step(6,stored(r.n[6]));r.n[6]=2;step(2,stored(r.n[2]));sy(0x48571,stored(r.r[2]));r.m[6]=bits(y(0x4856d));break;case 0x530f5:r.b=I(y(0x29))*q;r.a=I(y(0x28))*q;r.y0=y(0x16);finishGeometry();break;case 0x549e7:snapshot549E7();break;case 0x5ce77:counter5CE77();break;case 0x6f827:telemetry6F827();break;case 0x54b70:telemetry54B70();break;case 0x5f236:inputPrefix5F236();break;case 0x552f3:clear552F3();break;default:issue={Status::unsupportedEntry,entry};}
 }
};
template<class Read,class Calls,class Writes=Journal>Result process(unsigned entry,Registers&r,const Read&read,Writes&w,Calls&calls)noexcept{
 for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu)return {Status::invalidInput};if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return {Status::invalidInput};auto returned=r;auto pending=w;auto actual=calls;Machine<Read,Writes,Calls> machine{read,pending,returned,actual};machine.execute(entry);const auto result=machine.result();if(!result)return result;r=returned;w=pending;calls=actual;return result;
}
}
