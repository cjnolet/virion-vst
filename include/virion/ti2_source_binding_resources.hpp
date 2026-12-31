#pragma once
#include "ti2_source_bindings.hpp"
namespace virion::ti2::source_bindings {
struct SourceTemplate {unsigned selector=0,wrapper=0,body=0;std::array<Word,13> ports{};};
class Resources final {
public:
 static constexpr unsigned byteSize=4*(8+8*16);
 static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
  if(!data||size!=byteSize)return {};
  constexpr dsp_lab::WordFormat format{4,32,dsp_lab::ByteOrder::little};unsigned cursor=0;
  const auto get=[&](){return unsigned(dsp_lab::read_unsigned_word(data,size,cursor++,format));};
  constexpr std::array<unsigned,8> header{{0x42445356,1,8,13,0x567c9,7,0x57da5,0x57dc4}};
  for(auto expected:header)if(get()!=expected)return {};
  Resources result;constexpr std::array<unsigned,8> wrappers{{0x567d3,0x569f9,0x567ea,0x56814,0x5685f,0x568ed,0x568a2,0x56973}};
  constexpr std::array<unsigned,8> masks{{0x1000,0x1017,0x1f0b,0x1f8f,0x1f4b,0x1feb,0x1f4b,0x1feb}};
  for(unsigned model=0;model<8;++model){auto& source=result.sources_[model];source.selector=get();source.wrapper=get();source.body=get();if(source.selector!=model||source.wrapper!=wrappers[model]||source.body!=source.wrapper+5)return {};
   for(unsigned i=0;i<13;++i){const auto actual=get();const auto tag=i==12?0xa80000u:i==10?0x980000u:0x900000u;const auto expected=tag|((masks[model]&(1u<<i))?source.body+i:0u);if(actual!=expected)return {};source.ports[i]=stored(actual);}
  }
  result.valid_=true;return result;
 }
 bool valid()const noexcept{return valid_;}
 const SourceTemplate* source(unsigned model)const noexcept{return valid_&&model<8?&sources_[model]:nullptr;}
 std::optional<Word> templateWord(unsigned address)const noexcept{if(!valid_)return {};for(const auto& source:sources_)if(address>=source.body&&address<source.body+13)return source.ports[address-source.body];return {};}
private:std::array<SourceTemplate,8> sources_{};bool valid_=false;
};
// This is the actual selected wrapper's thirteen-port registration, not a
// stand-in allocation or a dispatch to a different source when data is absent.
// The private, authenticated template resource supplies immutable X words;
// caller RAM supplies stack/global/argument/compiled storage. Journal writes
// still forward first, including qualified physical aliases into template RAM.
template<class Read,class Writable> inline Status beginSource(const Resources& resources,unsigned model,const Read& read,const Writable& writable,Journal& writes,Registers& registers,Word actualY16,PushEndpoint* endpoint=nullptr)noexcept {
 const auto* source=resources.source(model);if(!source)return Status::invalidInput;
 const auto sourceRead=[&](unsigned at)->std::optional<Word>{if(const auto value=resources.templateWord(at))return value;return read(at);};
 auto next=registers;next.r1=13;next.r2=source->body;const auto status=push(sourceRead,writable,writes,next,actualY16,endpoint);if(status==Status::applied)registers=next;return status;
}
struct Selection {unsigned model=0,wrapper=0;};
// Literal P57DFB source-table dispatch. Its three template words name the
// stored selector cell, activity cell and authenticated567C9 table. Disabled
// admission selects the original model0 branch; unknown tables are rejected.
template<class Read,class Writable> inline Status dispatchSource(const Resources& resources,const Read& read,const Writable& writable,Journal& writes,Registers& registers,Word actualY16,Selection& selection,PushEndpoint* endpoint=nullptr)noexcept {
 if(!resources.valid()||registers.r4>0xfffffcu)return Status::invalidInput;
 Access<Read,Writable> access(read,writable,writes);const auto selectorAddress=access.read(registers.r4),enabledAddress=access.read(registers.r4+1),table=access.read(registers.r4+2);
 if(!selectorAddress||!enabledAddress||!table)return Status::missingMemory;if(bits(*table)!=0x567c9)return Status::invalidInput;
 const auto value=access.read(bits(*selectorAddress)),enabled=access.read(bits(*enabledAddress));if(!value||!enabled)return Status::missingMemory;if(*enabled&&*value<0)return Status::invalidInput;
 Selection next;const unsigned coordinate=unsigned(*value);next.model=*enabled?std::min(coordinate>=0x10000u?coordinate>>16:coordinate,7u):0;next.wrapper=resources.source(next.model)->wrapper;
 auto r=registers;r.r4+=3;const auto status=beginSource(resources,next.model,read,writable,writes,r,actualY16,endpoint);if(status==Status::applied){registers=r;selection=next;}return status;
}
} // namespace virion::ti2::source_bindings
