#pragma once
#include "ti2_canonical_voice_pitch_noise.hpp"
namespace virion::ti2::canonical_full_voice_initialization {
using namespace canonical_voice_initialization;
template<class Read,class Writes,class Calls>class Machine:public canonical_voice_pitch_noise::Machine<Read,Writes,Calls>{
 using Base=canonical_voice_pitch_noise::Machine<Read,Writes,Calls>;
public:
 using Base::r;using Base::get;using Base::put;using Base::y;using Base::sy;using Base::at;using Base::step;using Base::bits;using Base::stored;using Base::good;
 Machine(const Read&read,Writes&w,Registers&r,Calls&c):Base{read,w,r,c}{}
 bool callAt(unsigned entry,unsigned returned)noexcept{return this->within(returned,[&](){return call(entry);});}
 void initialize564CB()noexcept{
  if(!callAt(0x4fe89,0x564cd))return;r.r[0]=bits(get(2));r.r[1]=bits(get(0));r.r[4]=bits(y(0));r.x0=y(at(0,0x2e));put(0x4923a,r.x0);
  for(unsigned i=0;i<3&&good();++i){r.n[0]=12+3*i;if(!callAt(i==0?0x359:i==1?0x360:0x376,std::array<unsigned,3>{{0x564d6,0x564d9,0x564dc}}[i]))return;sy(0xb+i,wave_cache::transfer(r.a));}
  r.x0=0;for(unsigned i=7;i<=10&&good();++i)sy(i,r.x0);if(!callAt(0xc79,0x564e3))return;r.r[1]=bits(get(0));r.r[4]=bits(y(0));r.r[0]=bits(get(2));this->loadY3();if(!callAt(0x53104,0x564e9))return;r.r[0]=bits(get(2));if(!callAt(0x4fb02,0x564ec))return;r.r[0]=bits(y(2));if(!callAt(0x4fd85,0x564ef))return;r.r[0]=bits(get(2));if(!callAt(0x5047a,0x564f2)||!callAt(0x4fe9a,0x564f4)||!callAt(0x50363,0x564f6))return;
  for(unsigned i=0;i<4&&good();++i){r.n[0]=3*i;if(!callAt(0x4f3cf+std::array<unsigned,4>{{0,13,25,37}}[i],std::array<unsigned,4>{{0x564f9,0x564fc,0x564ff,0x56502}}[i]))return;}
  if(!callAt(0x4f7c2,0x56504)||!callAt(0x4f7ca,0x56506)||!callAt(0x50c42,0x56508)||!callAt(0x50b3c,0x5650a))return;r.r[0]=bits(get(2));this->loadY3();sy(at(4,0x126),stored(r.r[0]));
 }
 void create56006()noexcept{
  r.y0=0x3b;r.r[6]=0x1f8a;this->allocate();if(!good())return;r.r[5]=bits(r.y1);r.r[2]=0x45c80;for(unsigned i=0;i<0x3b&&good();++i){r.x0=get(r.r[2]);step(2,1);put(r.r[5],r.x0);step(5,1);}r.r[5]=bits(r.y1);r.r[1]=0x1f38;r.r[1]=bits(get(at(1,0x3e)));this->mapPart();put(0,stored(r.r[1]));sy(0,stored(r.r[4]));r.r[0]=0xb59;r.y1=get(0x1f80);r.y0=get(0x1f81);put(2,stored(r.r[0]));put(3,r.y1);sy(3,r.y0);put(at(0,0x2b),stored(r.r[5]));sy(2,stored(r.r[5]));r.x1=0xb13;put(at(0,1),r.x1);put(at(0,0x2e),r.y1);put(at(0,0x2f),r.y0);put(at(0,0x2c),stored(r.r[1]));r.x0=0x50000;sy(at(0,0x2c),r.x0);r.x0=0x10000;put(0x49238,r.x0);if(!callAt(0x564cb,0x56030))return;store56030();
 }
 void store56030()noexcept{
  r.y0=0x64;r.r[6]=0x1f8a;this->allocate();if(!good())return;r.r[2]=bits(get(2));r.r[0]=bits(r.y1);for(unsigned i=0;i<50&&good();++i){this->loadX(2,1);put(r.r[0],r.x1);step(0,1);put(r.r[0],r.x0);step(0,1);}r.r[0]=bits(get(0x54135));r.r[2]=bits(y(2));put(0x1f8b,r.y1);put(at(2,0x33),stored(r.r[0]));
 }
 void load56046()noexcept{
  r.r[2]=0xb59;put(0x55fdf,stored(r.r[0]));for(unsigned i=0;i<50&&good();++i){r.x1=get(r.r[0]);step(0,1);r.x0=get(r.r[0]);step(0,1);this->storeX(2,1);}r.r[0]=0xb59;
 }
 void save56052()noexcept{
  r.r[2]=bits(get(2));r.r[0]=bits(get(0x55fdf));for(unsigned i=0;i<50&&good();++i){this->loadX(2,1);put(r.r[0],r.x1);step(0,1);put(r.r[0],r.x0);step(0,1);}
 }
 bool call(unsigned entry)noexcept{if(!good())return false;switch(entry){case 0x56006:create56006();break;case 0x564cb:initialize564CB();break;case 0x56030:store56030();break;case 0x56046:load56046();break;case 0x56052:save56052();break;default:return Base::call(entry);}return good();}
};
template<class Read,class Calls,class Writes=Journal>Result process(unsigned entry,Registers&r,const Read&read,Writes&w,Calls&calls,const ReturnStack* stack=nullptr,LoopAddress la=std::nullopt)noexcept{
 for(unsigned i=0;i<8;++i)if(r.r[i]>0xffffffu||r.m[i]>0xffffffu||r.n[i]>0xffffffu)return {Status::invalidInput};
 if(!wave_cache::word(r.x0)||!wave_cache::word(r.x1)||!wave_cache::word(r.y0)||!wave_cache::word(r.y1)||r.a<-(I(1)<<55)||r.a>=(I(1)<<55)||r.b<-(I(1)<<55)||r.b>=(I(1)<<55))return {Status::invalidInput};
 auto returned=r;auto pending=w;auto actual=calls;Machine<Read,Writes,Calls>machine{read,pending,returned,actual};machine.setContext(stack,la);machine.call(entry);const auto result=machine.result();if(!result)return result;r=returned;w=pending;calls=actual;return result;
}
}
