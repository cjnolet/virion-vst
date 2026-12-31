#pragma once
#include <array>
#include <cstdint>
#include <optional>
#include <type_traits>

namespace virion::ti2::canonical_registers {
// Actual top-first SSH words at a declared native entry. A null pointer means
// unavailable context; an empty value denotes a known empty hardware stack.
struct ReturnStack{std::array<unsigned,64> top{};unsigned size=0;bool valid()const noexcept{if(size>63)return false;for(unsigned i=0;i<size;++i)if(top[i]>0xffffffu)return false;return true;}};
// TI2 canonical voice/scheduler call carrier. Fields represent the actual
// executing register words, not synthesized defaults. Value initialization
// alone does not establish a valid original entry context. Each owner states
// which returned scratch registers it qualifies; flags and stack state remain
// with their concrete caller and are deliberately absent from this carrier.
// R/M/N are stored unsigned24; data words are signed24; A/B are signed56 with
// 24 fractional bits. This value type owns no RAM, resources or executable code.
struct State {
 std::array<unsigned,8> r{},m{},n{};
 std::int32_t x0=0,x1=0,y0=0,y1=0;
 std::int64_t a=0,b=0;
};
// TI2 receiver ABI: context-aware owners receive actual SSH and the current LA.
// A context field is never recovered from a legacy callback's captured state.
// Keep the existing bool/status return protocol of the concrete caller.
template<class Calls,class Read,class Writes>
decltype(auto) callReceiver(Calls& calls,unsigned entry,State& state,const Read& read,Writes& writes,const ReturnStack* actualStack,std::optional<unsigned> actualLoopAddress)noexcept{
 if constexpr(std::is_invocable_v<Calls&,unsigned,State&,const Read&,Writes&,const ReturnStack*,std::optional<unsigned>>)return calls(entry,state,read,writes,actualStack,actualLoopAddress);
 else if constexpr(std::is_invocable_v<Calls&,unsigned,State&,const Read&,Writes&,const ReturnStack*>)return calls(entry,state,read,writes,actualStack);
 else return calls(entry,state,read,writes);
}
} // namespace virion::ti2::canonical_registers
