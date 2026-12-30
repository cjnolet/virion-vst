#include "virion/ti2_live_controls.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
namespace live=virion::ti2::live_controls;
namespace cr=virion::ti2_control_receivers;
namespace ct=virion::ti2_control_runtime;
namespace smooth=virion::ti2_control_smooth;
using Space=live::Space;
void check(bool v,const char* why){if(!v){std::cerr<<"FAIL "<<why<<'\n';std::exit(1);}}
cr::Metadata metadata(){
 std::array<std::uint8_t,cr::Metadata::byteSize> bytes{};
 const auto put=[&](unsigned n,unsigned v){for(unsigned b=0;b<4;++b)bytes[4*n+b]=std::uint8_t(v>>(8*b));};
 for(unsigned n=0;n<cr::Metadata::header.size();++n)put(n,cr::Metadata::header[n]);
 for(unsigned n=0;n<cr::count;++n){put(8+2*n,0x20000+n);put(9+2*n,1);}
 put(8+2*153,0x51afb);put(9+2*153,0);return *cr::Metadata::parse(bytes.data(),bytes.size());
}
// Functional transaction contract test. The actual TI callback laws are
// independently qualified in the canonical receiver suite, not invented here.
struct Receiver {
 bool fail=false;
 bool supports(unsigned ordinal)const noexcept{return ordinal==40;}
 template<class Read,class Journal> bool receive(cr::ReceiverWord word,unsigned part,unsigned expanded,
                                                 const Read& read,Journal& writes)const noexcept {
  const auto counter=read(Space::x,part);if(!counter||!writes.stage(part,*counter+1))return false;
  if(!writes.stage(virion::ti2::wave_cache::key(Space::y,0x100),word.rawWord)||
     !writes.stage(expanded,word.rawWord))return false;
  return !fail;
 }
};
using Owner=live::Owner<Receiver>;
struct PartOnlyReceiver {
 static constexpr bool requiresExpanded=false;
 bool supports(unsigned ordinal)const noexcept{return ordinal==40;}
 template<class Read,class Journal>bool receive(cr::ReceiverWord word,unsigned part,unsigned,
                                               const Read&,Journal& writes)const noexcept {
  return writes.stage(part,word.rawWord);
 }
};
int main(){
 const auto meta=metadata();virion::VirusSingle original;original.parameters[0]=9;original.parameters[153]=1;
 original.parameters[40]=10;original.parameters[38]=71;original.parameters[504]=4;
 const auto read=[](Space space,unsigned at)->std::optional<std::int32_t>{return space==Space::y&&at==2?0x45c80:0;};
 auto beforeNote=std::make_unique<live::Owner<PartOnlyReceiver>>();auto beforeWrites=std::make_unique<live::Journal>();
 const auto noExpanded=[](Space space,unsigned at)->std::optional<std::int32_t>{if(space==Space::y&&at==2)return {};return 0;};
 check(beforeNote->initialize(PartOnlyReceiver{},meta,0x30040,0,original)&&
       bool(beforeNote->editByte(40,23,noExpanded,*beforeWrites))&&!beforeWrites->latest(0),
       "part-only receiver does not invent or require an unused pre-note Y2/Expanded context");
 auto owner=std::make_unique<Owner>();auto writes=std::make_unique<live::Journal>();
 check(owner->initialize(Receiver{},meta,0x30040,0x45c80,original),"initialize exact owner");
 check(owner->workingCarrier().parameters[0]==12&&owner->workingCarrier().parameters[50]==71&&
       owner->carrier().parameters==original.parameters,"legacy working upgrade retains original wire512");
 check(!owner->initialize(Receiver{},meta,0x30040,0x45c80,original),"held owner cannot be reset by initialization");
 check(owner->editByte(40,10,read,*writes).queued,"first byte target queues");
 check(owner->editByte(40,100,read,*writes).queued,"repeat target queues");
 check(*owner->runtime().authored(40)==(100<<16)&&*writes->latest(0x45c80)==(10<<16),"authored differs from audible");
 check(*writes->latest(0x30040)==2,"second callback sees earlier canonical journal store");
 check(owner->workingCarrier().parameters[40]==100&&owner->carrier().parameters[40]==10,"working edits preserve imported wire");
 auto copy=std::make_unique<Owner>(*owner);auto copyWrites=std::make_unique<live::Journal>(*writes);
 const auto before=*writes->latest(0x45c80);
 check(bool(copy->primary(read,*copyWrites)),"copied active scheduler dispatches into relocated owner");
 check(*writes->latest(0x45c80)==before&&owner->runtime().primaryServices()==0&&copy->runtime().primaryServices()==1,
       "copy never mutates original runtime or journal");
 check(*copyWrites->latest(0x45c80)>before&&*copy->runtime().authored(40)==(100<<16),"smooth publishes real intermediate controls");
 const auto layout=*smooth::partBlockLayout(64,6,4);auto bank=copy->replay(layout);check(bool(bank),"working replay exists");
 const auto primaryCurrent=copy->runtime().ingress().scheduler().records()[0].current;
 auto step=smooth::ReplayStep::unavailable;
 check(bool(copy->replayNext(*bank,0,read,*copyWrites,step))&&step==smooth::ReplayStep::serviced,"working replay dispatches canonical bank");
 check(copy->runtime().ingress().scheduler().records()[0].current==primaryCurrent,"secondary replay preserves primary history");
 check(bool(copy->updateMetadata(Receiver{},meta))&&copy->runtime().primaryServices()==1&&
       copy->runtime().ingress().scheduler().records()[0].current==primaryCurrent,"metadata publication preserves queued history and clock epoch");
 check(!copy->editByte(41,0,read,*copyWrites)&&!copy->runtime().authored(41),"unsupported mapped consumer is explicit");
 check(!copy->editNativeByte(40,0.5,read,*copyWrites)&&!copy->editNativeByte(40,128,read,*copyWrites),"native plain raw domain is explicit");
 check(bool(copy->editQ16(40,1,read,*copyWrites))&&*copy->runtime().authored(40)==1,"low source coordinate survives without normalization");
 auto failed=std::make_unique<Owner>();check(failed->initialize(Receiver{true},meta,0x30040,0x45c80,original),"failure owner initialized");
 auto failedWrites=std::make_unique<live::Journal>();failedWrites->stage(0x30040,17);
 const auto result=failed->editByte(40,23,read,*failedWrites);
 check(result.status==live::Status::receiverRejected&&failedWrites->size()==1&&*failedWrites->latest(0x30040)==17&&
       !failed->runtime().authored(40)&&failed->workingCarrier().parameters[40]==10,"callback failure rolls back all history and stores");
 auto retained=std::make_unique<Owner>();auto retainedWrites=std::make_unique<live::Journal>();
 check(retained->initialize(Receiver{},meta,0x30040,0x45c80,original),"retained owner initializes");
 check(bool(retained->editByte(40,10,read,*retainedWrites))&&bool(retained->editByte(40,100,read,*retainedWrites)),"old program queues");
 virion::VirusSingle nextProgram=original;nextProgram.parameters[0]=12;
 retainedWrites->stage(0x31040+0xb1,0x10000);
 check(bool(retained->selectPart(0x31040,nextProgram,read,*retainedWrites)),"actual allocated program selection preserves scheduler");
 check(bool(retained->editByte(40,20,read,*retainedWrites))&&bool(retained->editByte(40,90,read,*retainedWrites)),"new program queues");
 check(retained->runtime().ingress().scheduler().records()[0].owner==0x30040&&
       retained->runtime().ingress().scheduler().records()[1].owner==0x31040,"old/new records retain actual canonical parts");
 check(bool(retained->primary(read,*retainedWrites))&&*retainedWrites->latest(0x30040)==3&&
       *retainedWrites->latest(0x31040)==3,"global service publishes both retained owners");
 const auto oldCurrent=retained->runtime().ingress().scheduler().records()[0].current;
 check(bool(retained->editByte(153,3,read,*retainedWrites))&&bool(retained->noteOn(read,*retainedWrites)),"new program note flush");
 check(retained->runtime().ingress().scheduler().records()[0].current==oldCurrent&&
       retained->runtime().ingress().scheduler().records()[1].current==(90<<16),"note flush does not retarget older held program");
 check(bool(retained->retirePart(0x30040,read,*retainedWrites))&&
       retained->runtime().ingress().scheduler().records()[0].owner==0&&
       retained->runtime().ingress().scheduler().records()[1].owner==0x31040&&*retainedWrites->latest(0x49951+2)==0,
       "actual retirement clears only old owner and publishes canonical queue");
 check(bool(retained->invalidatePartReceiver(0x31040,40,read,*retainedWrites))&&
       retained->runtime().ingress().scheduler().records()[1].owner==0,"actual descriptor invalidation clears matching owner record");
 // Note-mode flush and Off keep the same pending/held state; no reconstruction
 // from the byte carrier is allowed when a working or primary tick executes.
 check(bool(owner->editByte(153,3,read,*writes)),"note mode edit");
 check(bool(owner->noteOn(read,*writes))&&*writes->latest(0x45c80)==(100<<16),"note mode flushes canonical target");
 check(bool(owner->editByte(153,0,read,*writes)),"off mode edit");
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned n=0;n<1000;++n){owner->editByte(40,n%128,read,*writes);owner->primary(read,*writes);owner->elapse(64);writes->clear();}
 allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"live edits and services allocate nothing");
 std::cout<<"PASS live-control transaction, copy, wire512, legacy, canonical forwarding, Smooth/replay, note, rollback, noalloc\n";
}
