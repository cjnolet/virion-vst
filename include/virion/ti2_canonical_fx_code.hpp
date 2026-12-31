#pragma once
#include <array>
#include <optional>

namespace virion::ti2::canonical_fx_code {
// Native identities for the concrete threaded FX bodies. These are descriptor
// ABIs, not an instruction decoder. A caller authenticates the actual copied
// code/resource epoch before supplying a retained code-cache binding.
// words is the original copied count: executable words plus one prefetch.
// The next allocation header may legally replace that final prefetch word.
struct Spec {unsigned source=0,constructor=0,words=0;};
inline constexpr std::array<Spec,9> specs{{
 {0x5634a,0x56343,34},{0x56373,0x5636c,20},{0x5638e,0x56387,26},
 {0x563af,0x563a8,16},{0x563c6,0x563bf,16},{0x5ee65,0x5ee57,23},
 {0x5af96,0x5af84,28},{0x5afc4,0x5afb2,28},{0x5aff2,0x5afe0,37}
}};
inline const Spec* spec(unsigned source)noexcept{for(const auto& item:specs)if(item.source==source)return &item;return nullptr;}
struct Binding {unsigned source=0,actual=0,words=0;};
class Bindings final {
public:
 bool add(unsigned source,unsigned actual,unsigned actualWords)noexcept{
  const auto* known=spec(source);if(!known||actualWords!=known->words||!actual||actual>=0xc0000||actualWords>0xc0000-actual)return false;
  for(unsigned i=0;i<count_;++i){const auto& b=items_[i];if(b.source==source)return b.actual==actual&&b.words==actualWords;if(actual<b.actual+b.words&&b.actual<actual+actualWords)return false;}
  if(count_==items_.size())return false;items_[count_++]={source,actual,actualWords};return true;
 }
 const Binding* source(unsigned at)const noexcept{for(unsigned i=0;i<count_;++i)if(items_[i].source==at)return &items_[i];return nullptr;}
 const Binding* actual(unsigned at)const noexcept{for(unsigned i=0;i<count_;++i)if(items_[i].actual==at)return &items_[i];return nullptr;}
 std::optional<unsigned> returnPC(unsigned sourceEntry,unsigned originalReturnPC)const noexcept{
  const auto* binding=source(sourceEntry);if(!binding||originalReturnPC<sourceEntry||originalReturnPC-sourceEntry>=binding->words-1)return {};return binding->actual+(originalReturnPC-sourceEntry);
 }
 unsigned size()const noexcept{return count_;}
private:
 std::array<Binding,9> items_{};unsigned count_=0;
};
} // namespace virion::ti2::canonical_fx_code
