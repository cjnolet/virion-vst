#pragma once
#include "ti2_grain_word_source.hpp"
namespace virion::ti2::formant_word {
namespace grain=grain_word;namespace w=wavetable_word;
using Word=grain::Word;using I=grain::I;using Buffer=grain::Buffer;using State=grain::State;using Visit=grain::Visit;using Result=grain::Result;using Status=grain::Status;
struct ControlResources {
 std::array<Word,2> pitchBase{};
 static constexpr unsigned byteSize=22;
 static std::optional<ControlResources> parse(const std::uint8_t* bytes,std::size_t size)noexcept {
  if(!bytes||size!=byteSize)return {};constexpr std::array<unsigned,4> header{{0x46525343,1,2,2}};
  for(unsigned i=0;i<4;++i)if(dsp_lab::read_unsigned_word(bytes,16,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  ControlResources r;for(unsigned i=0;i<2;++i)r.pitchBase[i]=Word(dsp_lab::read_signed_word(bytes+16,6,i,{3,24,dsp_lab::ByteOrder::little}));return r;
 }
};
struct Resources {
 grain::Resources shared;std::array<Word,2> pitchBase{};
 bool valid()const noexcept{return shared.valid()&&w::word(pitchBase[0])&&w::word(pitchBase[1]);}
 static std::optional<Resources> bind(const grain::Resources& common,const ControlResources& controls)noexcept{Resources r{common,controls.pitchBase};if(!r.valid())return {};return r;}
};
struct Addresses:grain::Addresses {unsigned formantCenter=0;};
struct Construction:grain::Construction {std::array<unsigned,3> formantSubtract{},formantBase{},formantCenter{};};
inline std::optional<Construction> constructPorts(unsigned model,const std::array<unsigned,13>& ports,const Addresses& a,Word actualFillArgument)noexcept {
 if((model!=6&&model!=7)||a.formantCenter>0xffffffu)return {};const bool complex=model==7;
 const auto base=grain::constructPorts(complex?5:4,ports,a,actualFillArgument);if(!base)return {};
 Construction c;static_cast<grain::Construction&>(c)=*base;const unsigned mid=complex?a.formantCenter:a.center[0];
 c.formantSubtract={ports[0],model==6?0x568eau:0x568ebu,mid};c.formantBase={0x1e70,mid,mid};c.formantCenter={ports[6],mid,mid};
 c.sum={a.spread,mid,a.center[0]};c.difference={a.spread,mid,a.center[1]};c.center={};return c;
}
class Graph final {
public:
 bool construct(unsigned model)noexcept{if(model!=6&&model!=7)return false;return graph_.construct(model);}
 bool restore(State s)noexcept{return graph_.restore(s);}unsigned model()const noexcept{return graph_.model();}const State& state()const noexcept{return graph_.state();}
 Status process(const Resources& resources,const Visit& actual,const Buffer& input,std::array<Word,2>& random,Word& flags,w::Shared& shared,primary_word::Globals& globals,primary_control::Scratch& scratch,Buffer& output,Result& result)noexcept {
  if(!graph_.model())return Status::uninitialized;if(!resources.valid())return Status::missingResource;
  auto visit=actual;visit.formantPitchConstant=resources.pitchBase[graph_.model()==7];
  return graph_.process(resources.shared,visit,input,random,flags,shared,globals,scratch,output,result);
 }
private:grain::Graph graph_{};
};
} // namespace virion::ti2::formant_word
