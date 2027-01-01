#include <virion/engine.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_global_frame;namespace v=virion::ti2;
struct Notes {unsigned count=0;template<class Read,class Writes>v::canonical_arpeggiator::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return v::canonical_arpeggiator::Status::unsupportedCall;}};
struct Reset {unsigned count=0;template<class Read,class Writes>v::canonical_global_reset::Status operator()(unsigned,c::Registers&,const Read&,Writes&)noexcept{++count;return v::canonical_global_reset::Status::unsupportedCall;}};
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 unsigned missing=0;std::map<unsigned,int>memory;
 const auto set=[&](c::Space space,unsigned at,int value){memory[*v::canonical_bus::key(space,at)]=value;};
 const auto read=[&](c::Space space,unsigned at)->std::optional<int>{const auto key=v::canonical_bus::key(space,at);if(!key)return {};const auto found=memory.find(*key);if(found==memory.end())missing=*key;return found==memory.end()?std::nullopt:std::optional<int>{found->second};};
 const auto program=[](unsigned)->std::optional<int>{return {};};
 c::Registers initial;initial.m.fill(0xffffff);c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
 auto writes=std::make_unique<c::Journal>();c::Dependencies<v::canonical_global_programs::Reject,Notes,Reset> calls{};
 auto engine=std::make_unique<virion::Engine>();auto r=initial;set(c::Space::x,0x55248,64);set(c::Space::y,0x46dca,123);set(c::Space::y,0x46d77,-456);
 const auto rejected=c::prepare(r,read,program,*writes,calls,stack,0x12345);
 assert(!rejected&&rejected.endpoint==0x560d8&&!writes->size()&&same(r,initial)&&!calls.notes.count&&!calls.reset.count);
 // Missing downstream input must not publish even the fully staged prefix.
 assert(rejected.status==c::Status::dependencyRejected);
 // A complete sparse native preparation: each read is explicitly supplied.
 constexpr unsigned part=0x72040;
 set(c::Space::y,0x48468,part);set(c::Space::x,part+0x126,0);
 for(unsigned at:{1u,0x54131u,0x54133u,0x49236u,0x4923cu,0x482e3u,0xb51u,0xb52u,0xb53u,0x484a0u,0x484b3u,0x48298u,0x48297u,0x480b7u})set(c::Space::x,at,0);
 for(unsigned row=0;row<16;++row){set(c::Space::x,0x49951+7*row,0);set(c::Space::x,0x49953+7*row,0);}
 set(c::Space::x,0x4c000,123);set(c::Space::x,0x4c001,-321);
 set(c::Space::y,0xb11,0x4f154);set(c::Space::y,0xb10,-1);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto ready=engine->prepareTI2CanonicalGlobalFrame(r,read,program,*writes,calls,stack,0x12345);
 allocation_probe::trackAllocations=false;
 if(!ready)std::cerr<<"contract endpoint="<<std::hex<<ready.endpoint<<" status="<<ready.dependencyStatus<<" missing="<<missing<<"\n";
 assert(ready&&ready.continuation==0x5633f&&!allocation_probe::allocations&&!calls.notes.count&&!calls.reset.count);
 const auto keyY=[](unsigned at){return *v::canonical_bus::key(c::Space::y,at);};
 assert(writes->latest(keyY(0x48294))==-8388608&&writes->latest(keyY(0x48295))==-512);
 assert(writes->latest(keyY(0x46dcb))==123&&writes->latest(keyY(0x46dca))==0&&writes->latest(keyY(0x46d78))==-456&&writes->latest(keyY(0x46d77))==0);
 assert(writes->latest(keyY(0x4856b))==4&&writes->latest(0x484a0)==1&&r.a==0&&r.b==-0x1000000&&r.m[2]==r.m[1]);
 assert(memory[keyY(0x46dca)]==123&&memory[0x484a0]==0);
 const auto needed=writes->size();assert(needed>8);writes->clear();r=initial;
 // Provisional source words must feed the prefix in this same transaction.
 assert(writes->stage(0x55248,0x400000));
 assert(c::prepare(r,read,program,*writes,calls,stack,0x12345)&&writes->latest(keyY(0x48295))==0);
 writes->clear();r=initial;
 // Fail after RNG and input scratch; every earlier store/register rolls back.
 memory.erase(keyY(0xb11));
 const auto late=c::prepare(r,read,program,*writes,calls,stack,0x12345);
 assert(!late&&late.endpoint==0x25d&&late.continuation==0&&!writes->size()&&same(r,initial));set(c::Space::y,0xb11,0x4f154);
 // Reset dependencies are copied too: rejecting an actual callback discards
 // its policy mutation along with the entire prefix and control processing.
 set(c::Space::x,0x484a0,-2);for(unsigned i=0;i<18;++i)set(c::Space::x,0x484a1+i,0);
 const auto downstream=c::prepare(r,read,program,*writes,calls,stack,0x12345);
 assert(!downstream&&downstream.endpoint==0x52f9d&&!calls.reset.count&&!writes->size()&&same(r,initial));set(c::Space::x,0x484a0,0);
 c::Budgets budgets;budgets.arpeggiatorVisits=0;
 assert(!c::prepare(r,read,program,*writes,calls,stack,0x12345,budgets)&&!writes->size()&&same(r,initial));
 // Capacity runs out late, without coalescing ordered pending writes.
 while(writes->size()<writes->capacity()-needed+1)assert(writes->stage(9,7));const auto retained=writes->size();
 const auto full=c::prepare(r,read,program,*writes,calls,stack,0x12345);
 assert(!full&&full.endpoint==0x25d&&writes->size()==retained&&writes->latest(9)==7&&same(r,initial));writes->clear();
 const auto invalid=[&](const c::ReturnStack& s,unsigned la){assert(!c::prepare(r,read,program,*writes,calls,s,la)&&same(r,initial)&&!writes->size());};
 c::ReturnStack bad=stack;bad.size=63;invalid(bad,0x12345);bad=stack;bad.top[0]=0x1000000;invalid(bad,0x12345);invalid(stack,0x1000000);
 initial.a=c::I(1)<<55;r=initial;assert(!c::prepare(r,read,program,*writes,calls,stack,0x12345)&&same(r,initial)&&!writes->size());
 std::cout<<"PASS native global frame literal prefix/history, provisional reads, genuine continuation, sparse complete service composition, early/late/downstream/capacity/budget/input rollback and zero allocation\n";
}
