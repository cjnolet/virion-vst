#pragma once
#include "ti2_canonical_arpeggiator.hpp"
#include "ti2_canonical_boot_defaults.hpp"
#include "ti2_canonical_frame_service.hpp"
#include "ti2_canonical_program_lifecycle.hpp"
#include "ti2_canonical_receiver_services.hpp"

namespace virion::ti2::canonical_single_packet {
using canonical_frame_service::Registers;
using canonical_frame_service::ReturnStack;
using canonical_frame_service::Status;

struct PatternCompilerCalls {
 template<class Read,class Writes>
 canonical_arpeggiator::Status operator()(unsigned,Registers&,const Read&,Writes&)const noexcept {
  return canonical_arpeggiator::Status::unsupportedCall;
 }
};

// The packet supplies its real byte-service stack and LA. Program lifecycle
// retains that stack while retiring/re-publishing the selected part.
template<class Receivers=canonical_receiver_services::ReceiverCalls,
         class Remaining=canonical_frame_service::RejectCalls>
struct Calls {
 Receivers receivers{};
 Remaining remaining{};

 template<class Read,class Writes>
 Status operator()(unsigned entry,Registers& registers,const Read& read,Writes& writes,
                   const ReturnStack* stack,std::optional<unsigned> loopAddress)const noexcept {
  if(stack&&stack->size>=2&&stack->top[0]==0x52f88&&stack->top[1]==0x52687){
   if(!loopAddress)return Status::missingStack;
   const auto handled=canonical_boot_defaults::systemReceiver(entry,registers,read,writes,*stack,*loopAddress);
   if(handled){
    using Boot=canonical_boot_defaults::Status;
    switch(*handled){
     case Boot::applied:return Status::applied;
     case Boot::missingWord:return Status::missingWord;
     case Boot::invalidAddress:case Boot::unsupportedAddressing:return Status::invalidAddress;
     case Boot::capacity:return Status::capacity;
     case Boot::unsupportedCallback:return Status::unsupportedCall;
     default:return Status::invalidInput;
    }
   }
  }
  if(entry==0x536e1||entry==0x5332b){
   namespace Keys=canonical_key_reset;
   const auto status=Keys::process(Keys::Entry(entry),registers,read,writes);
   switch(status){
    case Keys::Status::applied:return Status::applied;
    case Keys::Status::missingWord:return Status::missingWord;
    case Keys::Status::invalidAddress:case Keys::Status::unsupportedAddressing:return Status::invalidAddress;
    case Keys::Status::capacity:return Status::capacity;
    default:return Status::invalidInput;
   }
  }
  if(entry==0x5191f){
   if(!stack||!stack->size||!loopAddress)return Status::missingStack;
   namespace Arp=canonical_arpeggiator;
   PatternCompilerCalls noteOn;
   Arp::Result result;
   // P5191F compiles user steps and may release an already queued note.
   // Note-on is a different call path and stays unavailable during compilation.
   const auto status=Arp::process(Arp::Entry::user5191F,registers,read,writes,noteOn,result,4096,stack,loopAddress);
   switch(status){
    case Arp::Status::applied:return Status::applied;
    case Arp::Status::missingWord:return Status::missingWord;
    case Arp::Status::invalidAddress:case Arp::Status::unsupportedAddressing:return Status::invalidAddress;
    case Arp::Status::capacity:return Status::capacity;
    case Arp::Status::unsupportedCall:return Status::unsupportedCall;
    default:return Status::invalidInput;
   }
  }
  if(entry!=0x541fe&&entry!=0x543b2){
   if(!canonical_receiver_services::supports(entry))
    return canonical_registers::callReceiver(remaining,entry,registers,read,writes,stack,loopAddress);
   if(!stack||!stack->size||!loopAddress)return Status::missingStack;
   return canonical_registers::callReceiver(receivers,entry,registers,read,writes,stack,loopAddress)
     ?Status::applied:Status::unsupportedCall;
  }
  if(!stack||!stack->size||!loopAddress)return Status::missingStack;
  using Owner=canonical_program_lifecycle::Status;
  const auto result=canonical_program_lifecycle::process(canonical_program_lifecycle::Entry(entry),
      registers,read,writes,receivers,stack,loopAddress);
  switch(result.status){
   case Owner::applied:return Status::applied;
   case Owner::missingWord:return Status::missingWord;
   case Owner::invalidAddress:case Owner::unsupportedAddressing:return Status::invalidAddress;
   case Owner::capacity:return Status::capacity;
   case Owner::missingStack:return Status::missingStack;
   case Owner::unsupportedCall:return Status::unsupportedCall;
   default:return Status::invalidInput;
  }
 }
};
} // namespace virion::ti2::canonical_single_packet
