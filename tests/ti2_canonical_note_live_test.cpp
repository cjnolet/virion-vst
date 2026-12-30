#include "virion/ti2_live_controls.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace l=virion::ti2::live_controls;namespace cr=virion::ti2_control_receivers;namespace n=virion::ti2::note_flush;
cr::Metadata metadata(){
 std::array<std::uint8_t,cr::Metadata::byteSize> bytes{};
 const auto put=[&](unsigned i,unsigned value){for(unsigned b=0;b<4;++b)bytes[4*i+b]=std::uint8_t(value>>(8*b));};
 for(unsigned i=0;i<cr::Metadata::header.size();++i)put(i,cr::Metadata::header[i]);
 for(unsigned i=0;i<512;++i){put(8+2*i,0x519b5);put(9+2*i,1);}put(8+2*153,0x51afb);put(9+2*153,0);return *cr::Metadata::parse(bytes.data(),bytes.size());
}
// Functional bridge continuation. Original CB4 arithmetic has separate oracle
// coverage; this test checks that the existing LiveOwner queue is the one swept.
struct Receiver {
 static constexpr bool requiresExpanded=false;bool reject=false;
 bool supports(unsigned ordinal)const noexcept{return ordinal==40;}
 template<class Read,class Journal>bool receive(cr::ReceiverWord word,unsigned part,unsigned,const Read& read,Journal& writes)const noexcept {
  if(!writes.stage(part+0x13,word.rawWord))return false;
  const auto actualPart=read(l::Space::x,0),cursor=read(l::Space::y,0x481a2);
  if(actualPart&&*actualPart==std::int32_t(part)){
   if(!cursor||*cursor!=0x49952||read(l::Space::x,0x49951)!=0||read(l::Space::x,0x49955)!=word.rawWord)return false;
   if(!writes.stage(0x70000,*cursor)||!writes.stage(0x70001,*read(l::Space::x,3)))return false;
   return !reject;
  }return true;
 }
};
struct EndpointReceiver {
 static constexpr bool requiresExpanded=false;
 struct CallbackRegisters {unsigned r1=0,r4=0;std::optional<std::int32_t> r3,r6,m0,m1,m4,m5,m6;};
 bool supports(unsigned ordinal)const noexcept{return ordinal==40||ordinal==41;}
 template<class Read,class Journal>bool receive(cr::ReceiverWord word,unsigned part,unsigned,const Read&,Journal& writes)const noexcept{return writes.stage(part+word.ordinal,word.rawWord);}
 template<class Read,class Journal>bool receive(cr::ReceiverWord,CallbackRegisters& actual,unsigned,const Read& read,Journal& writes)const noexcept {
  if(!actual.m0||!actual.m1||!actual.m4||!actual.m5||actual.r4!=actual.r1+0x169)return false;
  const auto counter=read(l::Space::x,0x70010);if(!counter||*counter<0||*counter>1)return false;
  if(!writes.stage(0x70011+unsigned(*counter),std::int32_t(actual.r1))||!writes.stage(0x70010,*counter+1))return false;
  actual.r1+=6;actual.r4+=6;return true;
 }
};
int main(){
 constexpr unsigned part=0x72040;
 const auto read=[](l::Space,unsigned)->std::optional<std::int32_t>{return 0;};
 virion::VirusSingle carrier;carrier.parameters[0]=12;carrier.parameters[153]=3;carrier.parameters[40]=10;
 using Owner=l::Owner<Receiver>;auto owner=std::make_unique<Owner>();auto writes=std::make_unique<l::Journal>();
 assert(owner->initialize(Receiver{},metadata(),part,0,carrier));
 assert(owner->editByte(40,10,read,*writes)&&owner->editByte(40,100,read,*writes));
 assert(owner->runtime().ingress().scheduler().records()[0].active);
 auto copied=std::make_unique<Owner>(*owner);auto copiedWrites=std::make_unique<l::Journal>(*writes);
 n::Registers actual{part,0,0,0,0,0x3c0000,0x640000,0xffffff};
 actual.m4=0xffffff;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=owner->noteOnCanonical(actual,read,*writes);
 allocation_probe::trackAllocations=false;
 assert(status&&!allocation_probe::allocations&&actual.r5==0x499c1&&actual.r4==part+0x169&&actual.y1==0x3c0000&&actual.y0==0x640000);
 assert(writes->latest(0x70000)==0x49952&&writes->latest(0x70001)==0x3c0000&&writes->latest(part+0x13)==(100<<16));
 const auto& row=owner->runtime().ingress().scheduler().records()[0];assert(!row.active&&row.current==(100<<16)&&row.target==row.current&&owner->runtime().authored(40)==(100<<16));
 assert(copied->runtime().ingress().scheduler().records()[0].active&&!copiedWrites->latest(0x70000));
 struct Context {std::optional<std::int32_t> m5,r5,n5,m4;};
 struct Call {unsigned entry=0x51aa9,part=0x72040,partY=0x721a9;std::int32_t pitch=0x3d0000,velocity=0x650000;Context context;};
 Call invocation;assert(!copied->noteOnCanonicalCall(invocation,read,*copiedWrites));
 invocation.context.m5=-1;invocation.context.m4=-1;assert(copied->noteOnCanonicalCall(invocation,read,*copiedWrites));
 assert(invocation.context.r5==0x499c1&&invocation.context.n5==2&&invocation.pitch==0x3d0000&&invocation.velocity==0x650000&&!copied->runtime().ingress().scheduler().records()[0].active);
 auto failed=std::make_unique<Owner>();auto rejectedWrites=std::make_unique<l::Journal>();assert(failed->initialize(Receiver{true},metadata(),part,0,carrier));
 assert(failed->editByte(40,10,read,*rejectedWrites)&&failed->editByte(40,100,read,*rejectedWrites));
 const auto size=rejectedWrites->size();auto rejected=actual;rejected.r5=17;
 assert(!failed->noteOnCanonical(rejected,read,*rejectedWrites)&&rejected.r5==17&&rejectedWrites->size()==size&&failed->runtime().ingress().scheduler().records()[0].active);
 auto other=actual;other.r1=part+0x400;assert(!copied->noteOnCanonical(other,read,*copiedWrites));
 using EndpointOwner=l::Owner<EndpointReceiver>;auto endpoints=std::make_unique<EndpointOwner>();auto endpointWrites=std::make_unique<l::Journal>();
 assert(endpoints->initialize(EndpointReceiver{},metadata(),part,0,carrier));
 assert(endpoints->editByte(40,10,read,*endpointWrites)&&endpoints->editByte(40,100,read,*endpointWrites));
 assert(endpoints->editByte(41,20,read,*endpointWrites)&&endpoints->editByte(41,110,read,*endpointWrites));
 auto endpoint=actual;endpoint.r1=part;endpoint.r4=part+0x169;const auto endpointBefore=endpointWrites->size();
 assert(!endpoints->noteOnCanonical(endpoint,read,*endpointWrites)&&endpointWrites->size()==endpointBefore);
 endpoint.m0=-1;endpoint.m1=-1;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto endpointStatus=endpoints->noteOnCanonical(endpoint,read,*endpointWrites);allocation_probe::trackAllocations=false;
 assert(endpointStatus&&!allocation_probe::allocations&&endpointWrites->latest(0x70010)==2&&endpointWrites->latest(0x70011)==std::int32_t(part)&&endpointWrites->latest(0x70012)==std::int32_t(part+6));
 assert(endpoint.r1==part&&endpoint.r4==part+0x169&&!endpoint.r2);
 std::cout<<"PASS actual51AA9 uses same LiveOwner queue/current/authored state; callback scratch prefix, value copies, atomic receiver rejection and zero allocations\n";
}
