#pragma once
#include "ti2_canonical_clock.hpp"

namespace virion::ti2::canonical_single_upgrade {
using canonical_clock::Space;
using canonical_clock::Word;
using canonical_clock::detail::bits;
using canonical_clock::detail::raw;
using canonical_clock::detail::unit;

constexpr Word packed(int value) noexcept {
 return Word(value*0x10000);
}

// P52742 through P529C4. All migration stages rewrite the incoming Single
// image before its receiver catalog is replayed. The caller owns the reply:
// older Singles always send the full upgraded image before clearing X:47B53.
template<class Registers,class IO>
bool migrate(Registers& registers,IO& io) noexcept {
 constexpr unsigned versionAddress=0x47b51;
 const auto read=[&](unsigned address){return io.get(Space::x,address);};
 const auto write=[&](unsigned address,Word value){io.put(Space::x,address,value);};
 const auto set=[&](unsigned address,int value){write(address,packed(value));};
 const auto copy=[&](unsigned from,unsigned to){write(to,read(from));};
 const Word version=read(versionAddress);
 if(version>=packed(12))return false;

 if(version<packed(1)){
  set(versionAddress,1);
  set(0x47c71,57);
  set(0x47c93,36);
  set(0x47b7b,96);
  for(auto address:{0x47c75u,0x47c77u,0x47c79u,0x47c6bu,0x47ccdu})set(address,0);
  const auto old=bits(read(0x47d47));
  const auto second=bits(read(0x47d4d));
  write(0x47b59,raw(((old<<5)+second)&0x630000u));
 }
 if(version<packed(2)){
  set(versionAddress,2);
  if(!(bits(read(0x47b59))&0x030000u))set(0x47b59,3);
  const auto half=dsp_lab::runtime::detail::floorShiftI64<1>(read(0x47c2b));
  write(0x47c2b,Word((half&0x7f0000)+packed(64)));
 }
 if(version<packed(3)){
  set(versionAddress,3);
  for(auto address:{0x47bb5u,0x47c7bu,0x47cefu,0x47cf3u})set(address,0);
  for(auto address:{0x47cf1u,0x47cf5u})set(address,64);
 }
 if(version<packed(4)){
  set(versionAddress,4);
  set(0x47c83,1);
  set(0x47d13,0);
  set(0x47d15,32);
 }
 if(version<packed(5)){
  set(versionAddress,5);
  for(auto address:{0x47ca3u,0x47c95u,0x47c9du,0x47d17u,0x47d47u,0x47d49u})set(address,0);
  for(auto address:{0x47ca5u,0x47ca7u,0x47c3fu,0x47b9fu})set(address,64);
  set(0x47c31,1);
  set(0x47ca9,40);
  for(auto source:{0x47bd9u,0x47bf1u}){
   const auto selector=read(source);
   const auto value=read(source+6);
   write(source+6,selector==packed(1)?value:packed(64));
  }
  set(0x47cf9,3);
  set(0x47cfb,0);
  set(0x47cfd,36);
  set(0x47cff,112);
  set(0x47d01,48);
  set(0x47d03,64);
  set(0x47d05,127);
  for(auto address:{0x47ccdu,0x47ccfu}){
   auto value=read(address);
   if(value>0)value+=packed(13);
   if(value>packed(82))value-=packed(82);
   write(address,value);
  }
 }
 if(version<packed(6)){
  set(versionAddress,6);
  set(0x47b67,127);
  for(auto address:{0x47cc5u,0x47c55u,0x47c5du})set(address,0);
  set(0x47c5b,64);
  const auto enabled=read(0x47c6f)!=0;
  const auto mode=read(0x47c73);
  write(0x47c73,enabled?mode:packed(4));
  if(enabled){
   registers.y0=packed(3);
   if(mode==packed(3)){
    set(0x47c73,4);
    set(0x47c55,1);
   }else set(0x47c55,0);
  }
 }
 if(version<packed(7)){
  set(versionAddress,7);
  for(auto address:{0x47d09u,0x47d0fu,0x47d11u})set(address,64);
  set(0x47cab,43);
  set(0x47cad,85);
  set(0x47d0b,71);
  set(0x47d0d,51);
  for(auto address:{0x47d1fu,0x47d25u,0x47d2bu})set(address,3);
  for(auto address:{0x47d21u,0x47d27u,0x47d2du,0x4f1c3u,0x47cb7u,0x47cb9u})set(address,0);
  for(auto address:{0x47d23u,0x47d29u,0x47d2fu})set(address,64);
 }
 if(version<packed(8)){
  set(versionAddress,8);
  bool keep=read(0x47c69)!=0;
  for(auto address:{0x47cd1u,0x47cd7u,0x47ce1u,0x47d1fu,0x47d25u,0x47d2bu})
   keep=(read(address)==packed(23))||keep;
  for(auto address:{0x47cd3u,0x47cd9u,0x47cddu,0x47ce3u,0x47ce7u,0x47cebu,
                    0x47cefu,0x47cf3u,0x47d21u,0x47d27u,0x47d2du})
   keep=(read(address)==packed(58))||keep;
  const auto route=read(0x47c5f);
  write(0x47c5f,keep?route:packed(48));
  const auto mode=read(0x47c31);
  // Modes 2–4 migrate the entire old reverb block. Higher values are
  // recoded in the old control and initialize a fresh reverb block.
  if(mode>packed(1)&&mode<=packed(4)){
   write(0x47d53,mode-packed(1));
   copy(0x47c33,0x47d55);
   copy(0x47c35,0x47d5f);
   copy(0x47c37,0x47d63);
   copy(0x47c39,0x47d59);
   copy(0x47c3b,0x47d57);
   copy(0x47c3d,0x47d5b);
   copy(0x47c3f,0x47d5d);
   copy(0x47c79,0x47d61);
   for(auto address:{0x47c31u,0x47c3du})set(address,1);
   for(auto address:{0x47c33u,0x47c37u,0x47c79u})set(address,0);
   set(0x47c35,64);
   set(0x47c39,40);
   set(0x47c3b,6);
   set(0x47c3f,64);
  }else{
   write(0x47c31,mode>packed(4)?mode-packed(3):mode);
   for(auto address:{0x47d55u,0x47d63u,0x47d61u})set(address,0);
   set(0x47d53,1);
   set(0x47d5f,28);
   set(0x47d59,80);
   set(0x47d57,2);
   set(0x47d5b,20);
   set(0x47d5d,49);
  }
 }
 const auto correctLegacySelector=[&]{
  const auto selector=read(0x47d4f);
  write(0x47d4f,selector>=packed(2)?0:selector);
 };
 const auto adjust=[&](unsigned selector,int threshold,unsigned address,int defaultValue){
  const auto value=read(selector);
  const auto previous=read(address);
  const auto migrated=value<packed(threshold)?packed(defaultValue):previous;
  write(address,migrated);
  return migrated;
 };
 if(version<packed(9)){
  set(versionAddress,9);
  correctLegacySelector();
  adjust(0x47d8d,4,0x47da5,64);
  adjust(0x47d97,4,0x47dcd,64);
  set(0x47d69,3);
  set(0x47d6b,4);
  set(0x47d6d,2);
  for(auto address:{0x47d65u,0x47d73u,0x47d77u,0x47d85u,0x47dddu,0x47ddfu})set(address,0);
  for(auto address:{0x47d67u,0x47d7bu,0x47d7du})set(address,64);
  for(auto address:{0x47d79u,0x47d7fu,0x47d81u,0x47de1u})set(address,127);
 }
 if(version<packed(10)){
  set(versionAddress,10);
  correctLegacySelector();
  const auto type=read(0x47d19);
  const auto first=read(0x47de3);
  write(0x47de3,type<packed(18)?packed(127):first);
  const auto second=read(0x47de5);
  write(0x47de5,type<packed(20)?packed(64):second);
  const auto last=adjust(0x47d77,3,0x47d83,64);
  registers.b=last*unit;
  registers.x1=packed(64);
 }
 if(version<packed(11)){
  set(versionAddress,11);
  set(0x47c1f,1);
  set(0x47c21,127);
  set(0x47c51,64);
  copy(0x47b9d,0x47bb5);
  for(unsigned i=0;i<6;++i)copy(0x47c13+2*i,0x47f41+2*i);
  copy(0x47c53,0x47c6f);
 }
 set(versionAddress,12);
 for(auto address:{0x47df1u,0x47dfbu})set(address,20);
 for(auto address:{0x47df3u,0x47df9u,0x47dfdu,0x47e03u})set(address,70);
 for(auto address:{0x47df5u,0x47dffu})set(address,0);
 for(auto address:{0x47df7u,0x47e01u})set(address,64);
 return true;
}
} // namespace virion::ti2::canonical_single_upgrade
