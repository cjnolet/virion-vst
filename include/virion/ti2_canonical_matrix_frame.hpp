#pragma once
#include "ti2_canonical_matrix_controls.hpp"
namespace virion::ti2::canonical_matrix_frame {
using namespace canonical_matrix_controls;
inline constexpr bool supports(unsigned entry)noexcept{return entry==0xc61||entry==0x37b;}
namespace detail {
template<class Read,class Writes>struct Prefix:canonical_retirement::detail::Visit<Read,Writes>{
 using Base=canonical_retirement::detail::Visit<Read,Writes>;using Base::r;using Base::x;using Base::get;using Base::put;using Base::store;using Base::at;using Base::bits;using Base::word;
 Prefix(const Read&read,Writes&w,Registers&r):Base{read,w,r}{}
 void run()noexcept{r.r[0]=bits(get(Space::y,at(4,0x126)));put(2,word(r.r[0]));r.r[2]=bits(x(at(0,0x2b)));store(Space::y,2,word(r.r[2]));r.x0=0;for(unsigned a=7;a<=10;++a)store(Space::y,a,r.x0);r.x0=-0x10000;store(Space::y,2,r.x0);for(unsigned i=0;i<3;++i){r.x0=x(0x55fe0+i);store(Space::y,0xb+i,r.x0);}}
};
}
// Actual C61 prefix/tail and37B source publication. The actual executing SSH/LA
// are explicit. Only the original conditionalJSR frames382/389 are inserted;
// C61 falls through C79 without another frame. Native matrix/CB4 owners execute
// the dynamic sources and destination receivers on current pending RAM.
template<class Read,class Writes=Journal,class Calls=RejectCalls>Status process(unsigned entry,Registers&r,const Read&read,Writes&w,const Calls&calls={},const ReturnStack*actualEntryStack=nullptr,LoopAddress actualLoopAddress=std::nullopt)noexcept{
 if(!supports(entry))return Status::unsupportedCall;if((actualEntryStack&&!actualEntryStack->valid())||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return Status::invalidInput;auto next=r;auto pending=w;detail::Prefix<Read,Writes>prefix{read,pending,next};if(!prefix.valid())return canonical_note_flush_state::detail::convert(prefix.status);
 if(entry==0xc61){prefix.run();if(prefix.status!=canonical_release::Status::applied)return canonical_note_flush_state::detail::convert(prefix.status);const auto s=canonical_matrix_controls::process(0xc79,next,read,pending,calls,actualEntryStack,actualLoopAddress);if(s!=Status::applied)return s;}
 else for(unsigned lane=0;lane<2;++lane){next.y0=prefix.get(Space::y,0xb+lane);next.r[5]=lane?0x51b55:0x51b47;next.b=I(prefix.x(prefix.at(1,0xca+int(lane))))*prefix.q;if(prefix.status!=canonical_release::Status::applied)return canonical_note_flush_state::detail::convert(prefix.status);if(!next.b)continue;
  ReturnStack reached;const ReturnStack*supplied=nullptr;if(actualEntryStack){if(actualEntryStack->size>=63)return Status::invalidInput;reached=*actualEntryStack;for(unsigned i=reached.size;i>0;--i)reached.top[i]=reached.top[i-1];reached.top[0]=lane?0x389:0x382;++reached.size;supplied=&reached;}
  const auto s=canonical_matrix_controls::process(0x1e9,next,read,pending,calls,supplied,actualLoopAddress);if(s!=Status::applied)return s;
 }
 r=next;w=pending;return Status::applied;
}
} // namespace virion::ti2::canonical_matrix_frame
