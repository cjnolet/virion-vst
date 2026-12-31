#include "virion/ti2_canonical_work_voice_graph.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace w=virion::ti2::canonical_work_voice_graph;namespace g=virion::ti2::canonical_voice_graph;namespace cm=virion::ti2::canonical_memory;
static bool same(const w::Registers&a,const w::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
// Deliberate continuation stand-in: arithmetic/real voice nodes have separate
// joined firmware coverage. This checks stage publication and error atomicity.
struct Voice {
 unsigned mode=0;
 template<class Read>g::Status operator()(unsigned entry,w::Registers&r,const Read&read,w::Journal&writes,g::Result&result)const noexcept{
  assert(entry==0x563dd&&read(g::Space::x,0x1f02)==0x70000);
  assert(writes.stage(0x72000,123));r.r[2]=0x73000;r.r[5]=mode==2?0x101:0xf60;result={r.r[5],3,true};
  return mode==1?g::Status::controlRejected:g::Status::applied;
 }
};
int main(){
 cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
 for(auto pair:std::array<std::array<unsigned,2>,5>{{{{0x75000,0x563dd}},{{0x1f8a,0x70000}},{{0x1f02,7}},{{0x5524a,0}},{{0x55249,0}}}})assert(memory.write(cm::Area::x,pair[0],int(pair[1]))==cm::Status::applied);
 assert(memory.write(cm::Area::y,0x55247,0x4a000)==cm::Status::applied);
 unsigned missing=0xffffffffu;const auto read=[&](g::Space s,unsigned at)->std::optional<int>{return at==missing?std::nullopt:memory.read(s,at);};
 w::Registers initial;initial.m.fill(0xffffff);initial.r[3]=0x75000;initial.r[7]=0x4a800;auto q=initial;
 w::Cursor cursor;w::Result result{99,true};w::Journal writes;
 missing=0x1f8a;assert(w::step(cursor,q,read,writes,result,Voice{})==w::Status::missingWord&&same(q,initial)&&cursor.stage==w::Stage::begin&&!writes.size()&&result.callbacks==99&&result.complete);missing=0xffffffffu;
 while(writes.size()<writes.capacity())assert(writes.stage(0x90000,0));
 assert(w::step(cursor,q,read,writes,result,Voice{})==w::Status::capacity&&same(q,initial)&&cursor.stage==w::Stage::begin&&writes.size()==writes.capacity());writes.clear();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 auto status=w::step(cursor,q,read,writes,result,Voice{});allocation_probe::trackAllocations=false;
 assert(status==w::Status::applied&&!allocation_probe::allocations&&cursor.stage==w::Stage::voice&&cursor.nextEntry==0x563dd&&q.r[3]==0x75001&&writes.latest(0x1f02)==0x70000&&!result.complete);
 assert(memory.publish(writes)==cm::Status::applied);writes.clear();const auto before=q;const auto entered=cursor;
 for(unsigned mode:{1u,2u}){result={99,true};assert(w::step(cursor,q,read,writes,result,Voice{mode})==(mode==1?w::Status::graphRejected:w::Status::unsupportedContinuation));assert(same(q,before)&&cursor.stage==entered.stage&&cursor.visits==entered.visits&&!writes.size()&&result.callbacks==99&&result.complete);}
 assert(w::step(cursor,q,read,writes,result,Voice{},cursor.visits)==w::Status::budgetExceeded&&same(q,before)&&!writes.size());
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;status=w::step(cursor,q,read,writes,result,Voice{});allocation_probe::trackAllocations=false;
 assert(status==w::Status::applied&&!allocation_probe::allocations&&cursor.stage==w::Stage::finish&&result.callbacks==3&&writes.latest(0x72000)==123);
 assert(memory.publish(writes)==cm::Status::applied);writes.clear();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;status=w::step(cursor,q,read,writes,result,Voice{});allocation_probe::trackAllocations=false;
 assert(status==w::Status::applied&&!allocation_probe::allocations&&result.complete&&cursor.stage==w::Stage::complete&&writes.latest(0x1f8a)==0x70000&&writes.latest(0x55249)==0);
 assert(q.a==0&&q.b==-std::int64_t(0x400000)*0x1000000&&q.r[7]==initial.r[7]);
 const auto count=writes.size();assert(w::step(cursor,q,read,writes,result,Voice{})==w::Status::invalidInput&&writes.size()==count);
 std::cout<<"PASS staged native work prefix/ring-meter return, explicit voice continuation, RAM publication, ordered writes, atomic rejection/capacity/budget rollback and zero allocations\n";
}
