#pragma once
#include <virion/ti2_canonical_clock.hpp>
#include <virion/ti2_canonical_allocation.hpp>
#include <dsp_lab/runtime_accumulator_flags.hpp>
namespace virion::ti2::canonical_program_messages {
using Registers=canonical_registers::State;using ReturnStack=canonical_registers::ReturnStack;
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;using Journal=program_context::Journal;
enum class Status {applied,invalidInput,missingWord,invalidAddress,unsupportedAddressing,capacity,unsupportedCall,budgetExceeded};
enum class Entry:unsigned {controller54FF0=0x54ff0,value55991=0x55991,allocate55AA5=0x55aa5};
struct Result {unsigned receivers=0,created=0,retargeted=0,controllerState=0;};
namespace detail {
template<class Read,class Program,class Writes,class Calls>struct Machine {
 Registers&r;canonical_clock::detail::IO<Read,Writes>io;const Program&program;Calls&calls;const ReturnStack*stack;std::optional<unsigned>la;unsigned remaining;Status issue=Status::applied;Result result{};
 static constexpr I q=0x1000000;
 static I wrap(I value)noexcept{return canonical_clock::detail::wrap(value);}static I left(I value,unsigned n=1)noexcept{return canonical_clock::detail::shift(value,n);}
 template<unsigned N>static I right(I value)noexcept{return dsp_lab::runtime::detail::floorShiftI64<N>(value);}
 static Word word(I value)noexcept{return canonical_clock::detail::raw(value);}static unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
 static Word transfer(I value)noexcept{return wave_cache::transfer(value);}
 bool good()const noexcept{return issue==Status::applied&&io.status==canonical_clock::Status::applied;}
 Status outcome()const noexcept {using S=canonical_clock::Status;return io.status==S::applied?issue:io.status==S::missingWord?Status::missingWord:io.status==S::capacity?Status::capacity:io.status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;}
 bool spend()noexcept{if(!good())return false;if(!remaining){issue=Status::budgetExceeded;return false;}--remaining;return true;}
 Word x(unsigned at)noexcept{return io.get(Space::x,at);}void put(unsigned at,Word value)noexcept{io.put(Space::x,at,value);}
 unsigned at(unsigned index,int delta=0)noexcept {if(!good())return 0;const auto next=dsp_lab::runtime::advanceDsp56300Address24(r.r[index],delta,r.m[index],dsp_lab::runtime::AddressDirection::add);if(!next){issue=Status::unsupportedAddressing;return 0;}return *next;}
 void step(unsigned index,int delta)noexcept{r.r[index]=at(index,delta);}Word take(unsigned index,int delta=1)noexcept{const auto value=x(r.r[index]);step(index,delta);return value;}
 Word px(unsigned offset)noexcept{return x(at(1,int(offset)));}void sx(unsigned offset,Word value)noexcept{put(at(1,int(offset)),value);}
 Word code(unsigned at)noexcept {if(!good())return 0;const auto key=canonical_memory::Owner::key(canonical_memory::Area::p,at);if(!key){issue=Status::invalidAddress;return 0;}auto value=io.writes.latest(*key);if(!value)value=program(at);if(!value||!wave_cache::word(*value)){issue=Status::missingWord;return 0;}return *value;}
 bool allocate()noexcept {r.y0=9;const auto status=canonical_allocation::process(canonical_allocation::Entry::low53B0F,r,io.original,io.writes);using S=canonical_allocation::Status;if(status!=S::applied){issue=status==S::missingWord?Status::missingWord:status==S::invalidAddress?Status::invalidAddress:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::capacity?Status::capacity:Status::invalidInput;return false;}put(0x559f9,r.y1);return good();}
 bool receiver()noexcept {
  if(!spend())return false;const auto read=[&](Space space,unsigned address){return io.read(space,address);};
  issue=canonical_registers::callReceiver(calls,r.r[5],r,read,io.writes,stack,la);if(issue==Status::applied)++result.receivers;return good();
 }
 bool truncate(bool selected)noexcept {
  if(selected)r.x1=x(0x54ed0);else r.x0=x(0x54ed0);r.a=right<23>(r.a);
  const auto shifted=dsp_lab::runtime::shiftLeftDsp56300AccumulatorVariable56(std::uint64_t(r.a)&0xffffffffffffffULL,bits(selected?r.x1:r.x0));if(!shifted){issue=Status::invalidInput;return false;}r.a=wrap(I(shifted->accumulator));return good();
 }
 bool emit()noexcept {
  r.a=I(x(0x54148))*q;r.x0=px(2);const bool selected=r.a==I(r.x0)*q;r.r[5]=bits(take(0,-1));
  if(selected){r.a=I(r.y0)*q;r.b=I(code(r.r[5]))*q;step(2,word(r.n[2]));if(!good())return false;if(!r.b&&!truncate(true))return false;put(r.r[2],transfer(r.a));r.y0=transfer(r.a);return receiver();}
  step(2,word(r.n[2]));r.a=I(r.y0)*q;r.x1=x(r.r[2]);r.b=I(code(r.r[5]))*q;if(!good())return false;
  if(!r.b){if(!truncate(false))return false;put(r.r[2],transfer(r.a));r.y0=transfer(r.a);return receiver();}
  // Actual559FE: install the startup-owned scratch record, then allocate its
  // replacement from the real free-list owner. No heap/node is fabricated.
  r.a=wrap(r.a-I(r.x1)*q);r.r[4]=bits(x(0x559f9));r.x0=transfer(r.a);if(r.a>0)r.a=wrap(2*I(r.x0)*r.x0);else if(r.a<0)r.a=wrap(-2*I(r.x0)*r.x0);
  r.b=I(r.y1)*q;r.y1=0x17c786;r.x0=transfer(r.a);r.a=wrap(2*I(r.x0)*r.y1);
  put(at(4,1),transfer(r.b));put(at(4,4),r.x1);put(at(4,5),r.y0);put(at(4,6),transfer(r.a));put(at(4,2),word(r.n[2]));put(at(4,3),word(r.r[6]));put(at(4,8),word(r.r[5]));r.x0=0;put(at(4,7),r.x0);
  r.a=I(px(0x2a))*q;sx(0x2a,word(r.r[4]));r.r[0]=bits(transfer(r.a));if(!r.a)r.r[0]=r.r[4];r.r[2]=bits(x(at(0)));put(at(4),word(r.r[2]));put(at(0),word(r.r[4]));if(!good())return false;++result.created;return allocate();
 }
 bool find()noexcept {
  r.r[4]=bits(px(0x29));r.a=I(take(4))*q;const bool above=r.a>I(r.y1)*q;r.b=I(take(4))*q;
  if(above){r.r[4]=bits(px(0x28));r.n[4]=0;r.x0=px(0x29);
   for(;;){if(!spend())return false;step(4,word(r.n[4]));r.a=I(word(r.r[4]))*q;if(r.a==I(r.x0)*q)return good();r.a=I(take(4))*q;const bool past=r.a>I(r.y1)*q;r.b=I(take(4))*q;if(past)return good();r.n[4]=bits(transfer(r.b));r.b=right<1>(r.b);r.a=wrap(r.a+r.b);if(r.a>I(r.y1)*q)break;}
  }else {
   r.n[4]=bits(transfer(r.b));r.b=right<1>(r.b);r.a=wrap(r.a+r.b);
   while(r.a<=I(r.y1)*q){if(!spend())return false;step(4,word(r.n[4]));r.a=I(take(4))*q;const bool stop=r.a<0||r.a>I(r.y1)*q;r.b=I(take(4))*q;if(stop)return good();r.n[4]=bits(transfer(r.b));r.b=right<1>(r.b);r.a=wrap(r.a+r.b);}
  }
  r.a=wrap(r.a-r.b);r.b=wrap(I(r.y1)*q-r.a);r.r[6]=0;r.a=I(word(r.r[4]))*q;r.b=left(r.b);r.r[2]=0;r.a=wrap(r.a+r.b);r.r[0]=bits(transfer(r.a));r.r[3]=at(4,-2);sx(0x29,word(r.r[3]));
  r.a=I(take(0))*q;r.b=I(px(0x24))*q;r.n[2]=bits(transfer(r.a));
  if(r.a>=r.b){r.x0=px(0x26);r.b=wrap(r.b+I(r.x0)*q);r.x0=x(0x54132);const bool inside=r.a<r.b;r.a=I(x(0x54133))*q;if(inside){r.r[6]=bits(px(0x27));if(r.a!=I(r.x0)*q)r.r[2]=r.r[6];}}
  return good()&&emit();
 }
 bool retarget()noexcept {
  r.a=I(x(at(4,7)))*q;if(!good())return false;
  if(!r.a){r.a=wrap(I(x(at(4,4)))*q-I(r.y0)*q);put(at(4,5),r.y0);put(at(4,6),transfer(r.a));++result.retargeted;return good();}
  r.b=I(x(at(4,5)))*q;if(r.b==I(r.y0)*q)return good();r.y1=x(at(4,4));r.x0=x(0x559fd);r.b=wrap(2*I(r.y0)*r.x0);r.x1=transfer(r.a);r.b=wrap(r.b-2*I(r.x0)*r.y1);r.a=right<24>(r.b);if(r.a<0)r.a=wrap(-r.a);
  const auto division=dsp_lab::runtime::nonRestoringDivide56x24({std::uint64_t(r.a)&0xffffffffffffffULL,false,false,false},r.x1,24);if(!division){issue=Status::invalidInput;return false;}r.a=left(I(division->accumulator));r.x0=0;if(r.b<0)r.a=wrap(-r.a);put(at(4,5),r.y0);put(at(4,6),word(r.a));put(at(4,7),r.x0);++result.retargeted;return good();
 }
 bool existing()noexcept {
  r.a=I(px(0x2a))*q;r.r[4]=bits(transfer(r.a));if(!good())return false;if(!r.a)return find();r.x1=transfer(r.a);
  for(;;){if(!spend())return false;r.a=I(x(at(4,1)))*q;r.b=I(x(at(4)))*q;if(r.a==I(r.y1)*q){sx(0x2a,word(r.r[4]));return retarget();}const bool end=r.b==I(r.x1)*q;r.r[4]=bits(transfer(r.b));if(end)return find();}
 }
 bool value()noexcept {
  r.a=I(x(0x54148))*q;r.x0=px(2);if(r.a==I(r.x0)*q){r.r[1]=bits(x(0x54147));const auto status=canonical_program_context::process(canonical_program_context::Entry::select113,r,io.original,io.writes);using S=canonical_program_context::Status;if(status!=S::applied){issue=status==S::missingWord?Status::missingWord:status==S::capacity?Status::capacity:status==S::unsupportedAddressing?Status::unsupportedAddressing:status==S::invalidAddress?Status::invalidAddress:Status::invalidInput;return false;}put(0x54137,word(r.r[1]));}return good()&&existing();
 }
 bool controller()noexcept {
  r.b=I(x(0x54ec5))*q;r.y0=x(0x54ec6);r.a=I(r.y0)*q;r.x0=0x630000;
  if(r.b==I(r.x0)*q){r.a=right<9>(r.a);r.x0=0x10000;put(0x54137,r.x0);put(0x54ec9,transfer(r.a));++result.controllerState;return good();}
  r.x0=0x620000;
  if(r.b==I(r.x0)*q){r.a=right<16>(r.a);r.y1=x(0x54ec9);r.a=wrap(r.a+I(r.y1)*q);r.x0=0x10000;put(0x54137,r.x0);put(0x54ec9,transfer(r.a));++result.controllerState;return good();}
  r.x0=0x060000;
  if(r.b==I(r.x0)*q){r.b=I(x(0x54fef))*q;const bool coarse=r.b>=0;r.y1=x(0x54ec9);
   if(coarse){r.a=I(r.y0)*q;r.x0=-0x10000;put(0x54fef,r.x0);r.b=right<7>(r.b);r.a=wrap(r.a+r.b);r.x0=0x7ffc00;r.a=wrap(r.a-I(r.x0)*q);if(r.a>=0)r.a=left(r.a);r.a=wrap(r.a+I(r.x0)*q);r.x0=14;}
   else {r.a=I(r.y0)*q;r.x0=0x7e0000;r.a=wrap(r.a-I(r.x0)*q);if(r.a>=0)r.a=left(r.a);r.a=wrap(r.a+I(r.x0)*q);r.x0=7;}
   put(0x54ed0,r.x0);r.y0=transfer(r.a);return good()&&value();
  }
  r.x0=0x260000;if(r.b==I(r.x0)*q){put(0x54fef,r.y0);r.x0=0x10000;put(0x54137,r.x0);++result.controllerState;return good();}
  r.b=right<16>(r.b);r.a=I(r.y0)*q;r.x0=0x7e0000;r.a=wrap(r.a-I(r.x0)*q);if(r.a>=0)r.a=left(r.a);r.a=wrap(r.a+I(r.x0)*q);r.x0=7;r.y1=transfer(r.b);put(0x54ed0,r.x0);r.y0=transfer(r.a);return good()&&value();
 }
 bool run(Entry entry)noexcept {switch(entry){case Entry::controller54FF0:return controller();case Entry::value55991:return value();case Entry::allocate55AA5:return allocate();}issue=Status::invalidInput;return false;}
};
}
// Actual54FF0/55991/55AA5. The caller supplies live descriptor tables,
// startup-owned559F9 scratch and the real free-list epoch. P words govern
// quantization/admission, never firmware execution. Calls is a value policy
// for actual native tail receivers, using the unchanged entry SSH/LA.
// Rescans, circular-list iterations and receiver calls consume maximumVisits;
// this is not an instruction count. All RAM, registers, policy and Result
// changes roll back together on missing data, exhaustion or downstream error.
template<class Read,class Program,class Writes,class Calls>Status process(Entry entry,Registers&registers,const Read&read,const Program&program,Writes&writes,Calls&calls,Result&result,const ReturnStack*stack=nullptr,std::optional<unsigned>la=std::nullopt,unsigned maximumVisits=4096)noexcept {
 if((stack&&!stack->valid())||(la&&*la>0xffffffu))return Status::invalidInput;auto next=registers;auto pending=writes;auto actual=calls;
 if(canonical_clock::process(0x101,next,read,pending)!=canonical_clock::Status::applied)return Status::invalidInput;
 detail::Machine<Read,Program,Writes,Calls> machine{next,{read,pending},program,actual,stack,la,maximumVisits};if(!machine.run(entry))return machine.outcome();registers=next;writes=pending;calls=std::move(actual);result=machine.result;return Status::applied;
}
}
