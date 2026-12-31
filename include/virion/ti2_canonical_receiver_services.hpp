#pragma once
#include "ti2_canonical_cb4.hpp"
#include "ti2_canonical_remaining_controls.hpp"
#include "ti2_canonical_control_modes.hpp"
#include "ti2_canonical_character_control.hpp"
#include "ti2_canonical_ordinary_controls.hpp"
#include "ti2_canonical_ordinary32_controls.hpp"
#include "ti2_canonical_controllers64.hpp"
#include "ti2_canonical_ordinary96_controls.hpp"
#include "ti2_canonical_effect_controls.hpp"
#include "ti2_canonical_mode_controls.hpp"
#include "ti2_canonical_sustain_control.hpp"
#include "ti2_canonical_user_arp_control.hpp"
#include "ti2_canonical_extended_controls.hpp"
#include "ti2_canonical_controllers128.hpp"
#include "ti2_canonical_extended_fx_controls.hpp"
#include "ti2_canonical_extra_envelope_controls.hpp"

#include "ti2_canonical_unison_controls.hpp"
#include "ti2_canonical_matrix_controls.hpp"
#include "ti2_canonical_effects192.hpp"

namespace virion::ti2::canonical_receiver_services {
using Registers=canonical_registers::State;using Status=canonical_cb4::Status;
using ReturnStack=canonical_character_control::ReturnStack;using LoopAddress=std::optional<unsigned>;
inline constexpr bool supports(unsigned entry)noexcept {
 return canonical_matrix_controls::supports(entry)||canonical_effects192::supports(entry)||canonical_unison_controls::supports(entry)||canonical_controllers128::supports(entry)||canonical_extended_fx_controls::supports(entry)||canonical_extra_envelope_controls::supports(entry)||canonical_user_arp_control::supports(entry)||canonical_extended_controls::supports(entry)||canonical_character_control::supports(entry)||canonical_effect_controls::supports(entry)||canonical_mode_controls::supports(entry)||canonical_sustain_control::supports(entry)||canonical_ordinary_controls::supports(entry)||canonical_ordinary32_controls::supports(entry)||canonical_controllers64::supports(entry)||canonical_ordinary96_controls::supports(entry)||canonical_control_modes::supports(entry)||canonical_remaining_controls::supports(entry);
}
namespace detail {
inline constexpr unsigned maximumDepth=64;
template<class Read,class Writes>bool dispatch(unsigned,Registers&,const Read&,Writes&,const ReturnStack*,unsigned,LoopAddress=std::nullopt)noexcept;
template<class Read>struct ReachedCalls {
 const Read* backing=nullptr;const ReturnStack* actualReceiverStack=nullptr;unsigned depth=0;LoopAddress actualLoopAddress=std::nullopt;
 template<class ForwardingRead,class Writes>bool operator()(unsigned entry,Registers& r,const ForwardingRead&,Writes& writes)const noexcept {
  return backing&&supports(entry)&&dispatch(entry,r,*backing,writes,actualReceiverStack,depth,actualLoopAddress);
 }
 template<class ForwardingRead,class Writes>bool operator()(unsigned entry,Registers& r,const ForwardingRead&,Writes& writes,const ReturnStack* reached)const noexcept {
  return backing&&supports(entry)&&dispatch(entry,r,*backing,writes,reached?reached:actualReceiverStack,depth,actualLoopAddress);
 }
 template<class ForwardingRead,class Writes>bool operator()(unsigned entry,Registers& r,const ForwardingRead&,Writes& writes,const ReturnStack* reached,LoopAddress loopAddress)const noexcept {
  return backing&&supports(entry)&&dispatch(entry,r,*backing,writes,reached,depth,loopAddress);
 }
};
// Every concrete owner forwards the actual pending journal before backing RAM.
// Keeping this reader type fixed prevents recursive IO-adapter instantiation.
// Legacy nested callbacks have unavailable context; explicit callbacks carry
// only the reached stack/LA supplied by their executing native owner.
template<class Read>struct NestedCalls {
 const Read* backing=nullptr;unsigned depth=0;
 template<class ForwardingRead,class Writes>bool operator()(unsigned entry,Registers& r,const ForwardingRead& read,Writes& writes)const noexcept {return (*this)(entry,r,read,writes,nullptr,std::nullopt);}
 template<class ForwardingRead,class Writes>bool operator()(unsigned entry,Registers& r,const ForwardingRead& read,Writes& writes,const ReturnStack* stack)const noexcept {return (*this)(entry,r,read,writes,stack,std::nullopt);}
 template<class ForwardingRead,class Writes>bool operator()(unsigned entry,Registers& r,const ForwardingRead&,Writes& writes,const ReturnStack* stack,LoopAddress loopAddress)const noexcept {
  if(!backing||depth>=maximumDepth||(loopAddress&&*loopAddress>0xffffffu))return false;
  if(entry==0xcb4)return canonical_cb4::process(r,*backing,writes,ReachedCalls<Read>{backing,nullptr,depth,loopAddress},stack)==Status::applied;
  return supports(entry)&&dispatch(entry,r,*backing,writes,stack,depth,loopAddress);
 }
};
template<class Read>struct ClockCalls {
 NestedCalls<Read> nested;
 template<class ForwardingRead,class Writes>canonical_clock::Status operator()(unsigned entry,Registers& r,const ForwardingRead& read,Writes& writes,const ReturnStack* stack=nullptr,LoopAddress loopAddress=std::nullopt)const noexcept {
  return nested(entry,r,read,writes,stack,loopAddress)?canonical_clock::Status::applied:canonical_clock::Status::unsupportedCall;
 }
};
template<class Read>struct VoiceCalls {
 NestedCalls<Read> nested;
 template<class ForwardingRead,class Writes>canonical_voice_initialization::Status operator()(unsigned entry,Registers& r,const ForwardingRead& read,Writes& writes,const ReturnStack* stack=nullptr,LoopAddress loopAddress=std::nullopt)const noexcept {
  return nested(entry,r,read,writes,stack,loopAddress)?canonical_voice_initialization::Status::applied:canonical_voice_initialization::Status::unsupportedCall;
 }
};
template<class Read,class Writes>bool dispatch(unsigned entry,Registers& r,const Read& read,Writes& writes,const ReturnStack* actualReceiverStack,unsigned depth,LoopAddress actualLoopAddress)noexcept {
 if(depth>=maximumDepth||(actualLoopAddress&&*actualLoopAddress>0xffffffu))return false;
 const NestedCalls<Read> nested{&read,depth+1};const ClockCalls<Read> clock{nested};auto voice=VoiceCalls<Read>{nested};
 if(canonical_matrix_controls::supports(entry))return canonical_matrix_controls::process(entry,r,read,writes,nested,actualReceiverStack,actualLoopAddress)==Status::applied;
 if(canonical_effects192::supports(entry))return canonical_effects192::process(entry,r,read,writes,clock)==canonical_clock::Status::applied;
 if(canonical_unison_controls::supports(entry))return canonical_unison_controls::process(entry,r,read,writes)==canonical_clock::Status::applied;
 if(canonical_controllers128::supports(entry))return bool(canonical_controllers128::process(entry,r,read,writes,voice));
 if(canonical_extended_fx_controls::supports(entry))return canonical_extended_fx_controls::process(entry,r,read,writes)==canonical_clock::Status::applied;
 if(canonical_extra_envelope_controls::supports(entry))return canonical_extra_envelope_controls::process(entry,r,read,writes)==canonical_clock::Status::applied;
 if(canonical_user_arp_control::supports(entry))return canonical_user_arp_control::process(entry,r,read,writes)==canonical_clock::Status::applied;
 if(canonical_extended_controls::supports(entry))return canonical_extended_controls::process(entry,r,read,writes,clock,actualReceiverStack,actualLoopAddress)==canonical_clock::Status::applied;
 if(canonical_character_control::supports(entry))return bool(canonical_character_control::process(entry,r,read,writes,nested,actualReceiverStack,actualLoopAddress));
 if(canonical_effect_controls::supports(entry))return bool(canonical_effect_controls::process(entry,r,read,writes,nested,actualReceiverStack,actualLoopAddress));
 if(canonical_mode_controls::supports(entry))return bool(canonical_mode_controls::process(entry,r,read,writes,nested,actualReceiverStack,actualLoopAddress));
 if(canonical_sustain_control::supports(entry))return bool(canonical_sustain_control::process(entry,r,read,writes,nested,actualReceiverStack,actualLoopAddress));
 if(canonical_ordinary_controls::supports(entry))return bool(canonical_ordinary_controls::process(entry,r,read,writes));
 if(canonical_ordinary32_controls::supports(entry))return canonical_ordinary32_controls::process(entry,r,read,writes)==canonical_clock::Status::applied;
 if(canonical_controllers64::supports(entry))return bool(canonical_controllers64::process(entry,r,read,writes,voice));
 if(canonical_ordinary96_controls::supports(entry))return canonical_ordinary96_controls::process(entry,r,read,writes,clock,actualReceiverStack,actualLoopAddress)==canonical_clock::Status::applied;
 if(canonical_control_modes::supports(entry))return canonical_control_modes::process(entry,r,read,writes,clock)==canonical_clock::Status::applied;
 return canonical_remaining_controls::supports(entry)&&canonical_remaining_controls::process(entry,r,read,writes,clock,actualReceiverStack,actualLoopAddress)==canonical_clock::Status::applied;
}
}
// Legacy receive() takes context at the reached receiver. Entry APIs construct
// real cached/DO frames from actual caller context and keep unknown LA unknown.
struct ReceiverCalls {
 const ReturnStack* actualReceiverStack=nullptr;LoopAddress actualLoopAddress=std::nullopt;
 template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes)const noexcept {return supports(entry)&&detail::dispatch(entry,r,read,writes,actualReceiverStack,0,actualLoopAddress);}
 template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes,const ReturnStack* reached)const noexcept {return supports(entry)&&detail::dispatch(entry,r,read,writes,reached?reached:actualReceiverStack,0,actualLoopAddress);}
 template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes,const ReturnStack* reached,LoopAddress loopAddress)const noexcept {return supports(entry)&&detail::dispatch(entry,r,read,writes,reached,0,loopAddress);}
};
struct RemainingCalls {
 template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes)const noexcept {return ReceiverCalls{}(entry,r,read,writes);}
};
struct FlushCalls {
 template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes)const noexcept {return entry==0xcb4&&detail::NestedCalls<Read>{&read,0}(entry,r,read,writes);}
 template<class Read,class Writes>bool operator()(unsigned entry,Registers& r,const Read& read,Writes& writes,const ReturnStack* stack)const noexcept {return entry==0xcb4&&detail::NestedCalls<Read>{&read,0}(entry,r,read,writes,stack,0x51ac8);}
};
template<class Read,class Writes>Status receive(Registers& r,const Read& read,Writes& writes,const ReturnStack* actualReceiverStack=nullptr,LoopAddress actualLoopAddress=std::nullopt)noexcept {
 if(actualLoopAddress&&*actualLoopAddress>0xffffffu)return Status::invalidInput;
 return canonical_cb4::process(r,read,writes,detail::ReachedCalls<Read>{&read,actualReceiverStack,0,actualLoopAddress});
}
template<class Read,class Writes>Status flush(Registers& r,const Read& read,Writes& writes)noexcept {return canonical_note_flush_state::process(r,read,writes,FlushCalls{});}
template<class Read,class Writes>Status receiveFromEntry(Registers& r,const Read& read,Writes& writes,const ReturnStack* actualEntryStack=nullptr,LoopAddress actualLoopAddress=std::nullopt)noexcept {
 if(actualLoopAddress&&*actualLoopAddress>0xffffffu)return Status::invalidInput;
 return canonical_cb4::process(r,read,writes,detail::ReachedCalls<Read>{&read,nullptr,0,actualLoopAddress},actualEntryStack);
}
template<class Read,class Writes>Status flushFromEntry(Registers& r,const Read& read,Writes& writes,const ReturnStack* actualEntryStack=nullptr,LoopAddress actualPreviousLoopAddress=std::nullopt)noexcept {
 return canonical_note_flush_state::process(r,read,writes,FlushCalls{},actualEntryStack,actualPreviousLoopAddress);
}
} // namespace virion::ti2::canonical_receiver_services
