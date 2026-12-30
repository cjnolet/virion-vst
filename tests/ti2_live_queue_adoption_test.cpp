#include "virion/ti2_live_controls.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace l=virion::ti2::live_controls;namespace cr=virion::ti2_control_receivers;using Space=l::Space;
static cr::Metadata metadata(){std::array<std::uint8_t,cr::Metadata::byteSize> b{};const auto put=[&](unsigned n,unsigned v){for(unsigned i=0;i<4;++i)b[4*n+i]=std::uint8_t(v>>(8*i));};for(unsigned i=0;i<8;++i)put(i,cr::Metadata::header[i]);for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);put(9+2*40,1);return *cr::Metadata::parse(b.data(),b.size());}
// Explicit interoperability double: callback41 performs the same seven-cell
// queue clear as original P51ADD. Genuine cancellation ordering is separately
// checked by control_performance_queue_check against original instructions.
struct Receiver {
 static constexpr bool requiresExpanded=false;bool fail=false;
 bool supports(unsigned ordinal)const noexcept{return ordinal==40||ordinal==41;}
 template<class Read,class Journal>bool receive(cr::ReceiverWord word,unsigned part,unsigned,const Read& read,Journal& writes)const noexcept {
  bool found=false;
  for(unsigned i=0;i<16;++i){const unsigned at=0x49951+7*i;const auto owner=read(Space::x,at+2),receiver=read(Space::x,at+3),active=read(Space::x,at),current=read(Space::x,at+4);
   if(!owner||!receiver||!active||!current)return false;
   if(unsigned(*owner)==part&&unsigned(*receiver)==cr::valueBase+81){
    if(!*active||(word.ordinal==40&&*current!=word.rawWord))return false;found=true;
    if(word.ordinal==41)for(unsigned j=0;j<7;++j)if(!writes.stage(at+j,0))return false;
   }
  }
  if(!found)return false;const auto old=read(Space::x,part);if(!old||!writes.stage(part,*old+1))return false;
  return !(fail&&word.ordinal==41);
 }
};
static bool same(const l::Journal& a,const l::Journal& b){if(a.size()!=b.size())return false;for(unsigned i=0;i<a.size();++i)if(a.at(i)->address!=b.at(i)->address||a.at(i)->value!=b.at(i)->value)return false;return true;}
int main(){
 const auto meta=metadata();virion::VirusSingle carrier;carrier.parameters[153]=1;constexpr unsigned part=0x30040;
 const auto read=[](Space,unsigned)->std::optional<int>{return 0;};
 l::Owner<Receiver> owner;assert(owner.initialize({},meta,part,0,carrier));l::Journal writes;
 assert(owner.editByte(40,10,read,writes));assert(owner.editByte(40,100,read,writes));
 assert(owner.runtime().ingress().scheduler().records()[0].active);
 assert(writes.stage(0x49951,0)); // a stale prior store must not be adopted
 assert(owner.editByte(41,1,read,writes));
 const auto& cleared=owner.runtime().ingress().scheduler().records()[0];assert(!cleared.active&&!cleared.owner&&!cleared.receiver&&!cleared.current&&!cleared.target);
 assert(writes.latest(0x49951)==0&&writes.latest(part)==3);
 assert(owner.primary(read,writes));assert(writes.latest(part)==3); // canceled future callback
 l::Owner<Receiver> failure;assert(failure.initialize(Receiver{true},meta,part,0,carrier));l::Journal failed;
 assert(failure.editByte(40,10,read,failed));assert(failure.editByte(40,100,read,failed));const auto before=failed;const auto record=failure.runtime().ingress().scheduler().records()[0];
 assert(!failure.editByte(41,1,read,failed)&&same(failed,before));assert(failure.runtime().ingress().scheduler().records()[0].active==record.active);
 auto full=failed;while(full.size()+1<full.capacity())assert(full.stage(0x61000,1));const auto fullBefore=full;
 assert(!failure.editByte(41,1,read,full)&&same(full,fullBefore));assert(failure.runtime().ingress().scheduler().records()[0].active==record.active);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<512;++i){l::Owner<Receiver> next;assert(next.initialize({},meta,part,0,carrier));l::Journal journal;assert(next.editByte(40,10,read,journal));assert(next.editByte(41,1,read,journal));}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 std::cout<<"PASS before-callback queue snapshot, new-store-only adoption, future cancellation, rollback, exhaustion and zero allocations\n";
}
