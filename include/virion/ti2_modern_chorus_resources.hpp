#pragma once
#include "ti2_modern_chorus_word.hpp"

namespace virion::ti2::modern_chorus {
constexpr unsigned maximumNodes=160,maximumBuffers=64,maximumScalars=192;
struct Node {unsigned site=0,descriptor=0,count=0;std::array<unsigned,6> args{};};
struct Program {unsigned selector=0,body=0,count=0;std::array<Node,maximumNodes> nodes{};};
inline std::optional<unsigned> arity(unsigned d)noexcept {
 switch(d){
 case 0x54e05:case 0x54e23:return 2;
 case 0x54dbe:case 0x5b2c4:return 1;
 case 0x5b303:return 0;
 case 0x5922e:case 0x59503:case 0x5951f:case 0x59581:case 0x5969b:
 case 0x5971f:case 0x5b3e1:case 0x5b489:case 0x5b758:case 0x5c307:
 case 0x5c344:case 0x5c3bb:case 0x5c3d8:return 2;
 case 0x594a2:case 0x5ae68:case 0x5af35:case 0x5af59:case 0x5b785:
 case 0x5b926:case 0x5b93e:case 0x5b988:case 0x5ba27:case 0x5ba46:
 case 0x5c1cd:case 0x5c26d:case 0x5cfdb:case 0x5d008:case 0x5ee5f:return 3;
 case 0x595b7:case 0x5afec:case 0x5b7d8:case 0x5b7f5:case 0x5b812:
 case 0x5b830:case 0x5ba0c:case 0x5bb62:case 0x5c612:return 4;
 case 0x5c58a:return 5;
 case 0x5c548:case 0x5c5ca:return 6;
 default:return {};
 }
}
inline bool valid(const Program& p)noexcept {
 constexpr std::array<unsigned,5> bodies{{0x5703b,0x56e74,0x56f63,0x56fcf,0x570c4}};
 constexpr std::array<unsigned,5> counts{{32,55,26,26,148}};
 if(p.selector<2||p.selector>6||p.body!=bodies[p.selector-2]||p.count!=counts[p.selector-2])return false;
 for(unsigned i=0;i<p.count;++i){const auto& n=p.nodes[i];const auto expected=arity(n.descriptor);if(!expected||n.count!=*expected||n.site>0x7ffff)return false;for(unsigned j=0;j<6;++j)if(j<n.count?n.args[j]>0xffffff:n.args[j]!=0)return false;}
 return true;
}

// Tables supplement the shared Tape node resources. Every address belongs to
// an authenticated original Chorus table; absent cells remain unavailable.
struct Tables {
 t::Resources common;
 static constexpr unsigned extraCount=345;
 std::array<Word,extraCount> extra{};
 static constexpr std::array<unsigned,8> starts{{0x5c574,0x5c5b2,0x5bb36,0x5e2e6,0x5e5ad,0x5ebc9,0x5ae65,0x4f000}};
 static constexpr std::array<unsigned,8> lengths{{9,10,34,13,158,39,2,80}};
 bool valid()const noexcept{if(!common.valid())return false;for(auto v:extra)if(!word(v))return false;return true;}
 std::optional<Word> at(I address)const noexcept {
  unsigned index=0;for(unsigned i=0;i<starts.size();++i){if(address>=starts[i]&&address<I(starts[i])+lengths[i])return extra[index+unsigned(address-starts[i])];index+=lengths[i];}return common.at(address);
 }
 HyperTables hyper()const noexcept {HyperTables h;for(unsigned i=0;i<9;++i)h.spread[i]=extra[i];for(unsigned i=0;i<10;++i)h.mix[i]=extra[9+i];return h;}
};
struct Resources {
 Tables tables;
 distortion_classic_word::ControlResources controls;
 std::array<Program,5> programs{};
 bool valid()const noexcept{if(!tables.valid()||!controls.valid())return false;for(unsigned i=0;i<5;++i)if(programs[i].selector!=i+2||!modern_chorus::valid(programs[i]))return false;return true;}
 static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
  if(!data||size<32+t::Resources::byteSize+distortion_classic_word::ControlResources::byteSize+Tables::extraCount*3)return {};
  constexpr std::array<unsigned,8> header{{0x48434d56,1,5,2,6,Tables::extraCount,9,160}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  Resources r;unsigned offset=32;
  const auto tape=t::Resources::parse(data+offset,t::Resources::byteSize);if(!tape)return {};r.tables.common=*tape;offset+=t::Resources::byteSize;
  const auto control=distortion_classic_word::ControlResources::parse(data+offset,distortion_classic_word::ControlResources::byteSize);if(!control)return {};r.controls=*control;offset+=distortion_classic_word::ControlResources::byteSize;
  for(auto& v:r.tables.extra){v=Word(dsp_lab::read_signed_word(data+offset,3,0,{3,24,dsp_lab::ByteOrder::little}));offset+=3;}
  const auto take=[&](unsigned& result){if(offset>size||size-offset<4)return false;result=unsigned(dsp_lab::read_unsigned_word(data+offset,4,0,{4,32,dsp_lab::ByteOrder::little}));offset+=4;return true;};
  for(auto& p:r.programs){if(!take(p.selector)||!take(p.body)||!take(p.count)||p.count>maximumNodes)return {};for(unsigned i=0;i<p.count;++i){auto& n=p.nodes[i];if(!take(n.site)||!take(n.descriptor)||!take(n.count))return {};for(auto& a:n.args)if(!take(a))return {};}}
  if(offset!=size||!r.valid())return {};return r;
 }
};
} // namespace virion::ti2::modern_chorus
