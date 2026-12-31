#include "virion/ti2_canonical_receiver_services.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace s=virion::ti2::canonical_receiver_services;namespace c=virion::ti2::wave_cache;
struct Fixture {
 std::map<unsigned,c::Word> words;mutable unsigned reads=0;unsigned failRead=0;
 void put(c::Space area,unsigned at,c::Word value){words[*virion::ti2::canonical_bus::key(area,at)]=value;}
 std::optional<c::Word> operator()(c::Space area,unsigned at)const noexcept {++reads;if(failRead&&reads==failRead)return {};const auto key=virion::ti2::canonical_bus::key(area,at);if(!key)return {};const auto it=words.find(*key);return it==words.end()?std::optional<c::Word>(0):std::optional<c::Word>(it->second);}
};
static s::Registers state(){s::Registers r;r.m.fill(0xffffff);r.r[1]=0x70000;r.r[4]=0x70169;r.r[2]=0x47b52;r.y0=0x400000;r.a=0x400000LL*0x1000000;return r;}
static bool same(const s::Registers&a,const s::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 using Journal=virion::ti2::program_context::Journal;
 const auto x=c::Space::x;
 for(unsigned target:{0x519b5u,0x4fcc1u,0x4f731u,0x50c66u,0x535a3u,0x53697u,0x56e3cu,0x51afbu,0x5143eu,0x506d6u,0x50751u,0x5734cu,0x576ecu,0x57cc3u,0x56634u,0x56648u,0x51828u,0x50dfbu,0x50e93u,0x51914u,0x521b9u,0x521fcu,0x5ee81u,0x565a8u,0x51834u,0x50de3u,0x4f41du,0x50b3du,0x5368fu,0x4fba4u,0x50500u,0x4f6d3u}){
  Fixture f;f.put(x,0x47b52,int(target));f.put(x,0x50c42,0xc);f.put(x,0x50b3c,0xc);auto r=state();Journal journal;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=s::receive(r,f,journal);allocation_probe::trackAllocations=false;if(result!=s::Status::applied){std::cerr<<"family target="<<std::hex<<target<<" status="<<unsigned(result)<<'\n';return 1;}assert(!allocation_probe::allocations&&s::supports(target));
 }
 // Nested CB4 must see ALL parent stores through the pending journal, with a
 // stable backing-reader type even when the caller supplies a temporary view.
 Fixture f;auto r=state();Journal journal;assert(journal.stage(0x47b52,0x504b3));for(unsigned at:{0x70028u,0x70029u,0x7002au,0x70191u})assert(journal.stage(at,0x400000));for(unsigned at=0x46d05;at<=0x46d30;++at)assert(journal.stage(at,0x600000));const auto temporary=[](c::Space,unsigned)->std::optional<c::Word>{return {};};allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const bool forwarded=s::detail::NestedCalls<Fixture>{&f,0}(0xcb4,r,temporary,journal);allocation_probe::trackAllocations=false;assert(forwarded&&!allocation_probe::allocations&&journal.latest(0x70192).value_or(0)>0&&journal.latest(0x70034)==0x200000);
 // Flush must execute the same complete receiver bank, rather than a narrower
 // old owner list. This row reaches the ordinary controller source-store body.
 f.words.clear();f.put(x,0x47b52,0x519b5);f.put(x,0x49951,1);f.put(x,0x49953,0x70000);f.put(x,0x49954,0x47b52);f.put(x,0x49955,0);f.put(x,0x49956,0x123456);r=state();journal.clear();assert(s::flush(r,f,journal)==s::Status::applied&&journal.latest(0x47b51)==0x123456);
 // Actual reached receiver SSH is accepted only at this level. A nested CB4
 // gets no outer stack substitution and must reject a reached higher snapshot.
 f.words.clear();for(unsigned at:{0x70126u,0x54131u,0x54132u,0x54133u})f.put(x,at,0x74000);for(unsigned at:{0x1f3au,0x74002u})f.put(x,at,0x100000);for(unsigned at:{0x1f3bu,0x74003u})f.put(x,at,0x50000);f.put(x,0x7403e,0x70000);f.put(x,0x1f76,0x70000);f.put(x,0x70207,0x78000);f.put(x,0x49236,1);f.put(x,0x53b03,0x53983);f.put(x,0x53b04,0x53985);f.put(x,0x53b05,0x53b03);f.put(x,0x53b06,0x10000);f.put(x,0x53983,0x80000);f.put(x,0x53984,0x10000);f.put(x,0x47b52,0x57cc3);
 s::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;const auto initial=state();r=initial;journal.clear();const auto direct=s::receive(r,f,journal,&stack);if(direct!=s::Status::applied){std::cerr<<"direct-stack status="<<unsigned(direct)<<'\n';return 1;}assert(journal.latest(0x52035)==0x1ef2);
 // Entry-context APIs compose actual CB4 and flush-derived return frames.
 r=initial;journal.clear();assert(s::receiveFromEntry(r,f,journal,&stack)==s::Status::applied&&journal.latest(0x52035)==0x1ef2);
 f.put(x,0x49951,1);f.put(x,0x49953,0x70000);f.put(x,0x49954,0x47b52);f.put(x,0x49955,0);f.put(x,0x49956,0x400000);
 r=initial;journal.clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto contextualFlush=s::flushFromEntry(r,f,journal,&stack,0x12345);allocation_probe::trackAllocations=false;assert(contextualFlush==s::Status::applied&&!allocation_probe::allocations&&journal.latest(0x52035)==0x51ac0&&journal.latest(0x52037)==0x12345&&journal.latest(0x52038)==0x1ef2);
 r=initial;journal.clear();assert(s::flushFromEntry(r,f,journal,&stack)!=s::Status::applied&&same(r,initial)&&!journal.size());
 r=initial;journal.clear();assert(s::flushFromEntry(r,f,journal,nullptr,0x12345)!=s::Status::applied&&same(r,initial)&&!journal.size());
 r=initial;journal.clear();assert(s::receiveFromEntry(r,f,journal,&stack,0x1000000)==s::Status::invalidInput&&same(r,initial)&&!journal.size());
 s::ReturnStack invalid;invalid.size=64;r=initial;journal.clear();assert(s::receiveFromEntry(r,f,journal,&invalid)==s::Status::invalidInput&&same(r,initial)&&!journal.size());
 r=initial;journal.clear();assert(s::flushFromEntry(r,f,journal,&stack,0x1000000)==s::Status::invalidInput&&same(r,initial)&&!journal.size());
 f.put(x,0x49951,0);
 r=initial;journal.clear();assert((!s::detail::NestedCalls<Fixture>{&f,0}(0xcb4,r,f,journal)&&same(r,initial)&&!journal.size()));assert(!s::detail::dispatch(0x519b5,r,f,journal,&stack,s::detail::maximumDepth)&&same(r,initial)&&!journal.size());
 f.words.clear();f.put(x,0x47b52,0x519b5);r=initial;journal.clear();f.reads=0;assert(s::receive(r,f,journal)==s::Status::applied);const auto count=f.reads;for(unsigned fail:{1u,count}){r=initial;journal.clear();f.reads=0;f.failRead=fail;assert(s::receive(r,f,journal)!=s::Status::applied&&same(r,initial)&&!journal.size());}f.failRead=0;
 r=initial;journal.clear();assert(!s::ReceiverCalls{}(0,r,f,journal)&&same(r,initial)&&!journal.size());dsp_lab::runtime::FixedWriteJournal<c::Word,unsigned,1> full;assert(full.stage(7,9));assert(s::receive(r,f,full)==s::Status::capacity&&same(r,initial)&&full.size()==1);
 std::cout<<"PASS receiver registry complete families, noalloc, nested pending forwarding, active flush, reached-only stack/strict nested rejection, entry/flush actual stack transport, bounded depth and missing/capacity rollback\n";
}
