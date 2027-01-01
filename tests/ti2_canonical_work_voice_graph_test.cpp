#include "virion/ti2_canonical_work_voice_graph.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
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
static void checkRetainedDispatch(){
 namespace construction=virion::ti2::canonical_graph_construction;
 namespace compiler=virion::ti2::descriptor_compiler;
 constexpr unsigned program=0x71000,master=0x72000,live=0x73000;
 constexpr int identity=0x4455;
 constexpr unsigned control=0x74000,prefix=0x1700,gate=0x1710,copy=0x1720,tail=0x1730;
 constexpr std::array<int,14> records{{prefix,gate,control,0,4,0x56798,0xc00,0x1000,
                                      copy,0x1200,0x1400,tail,0xf60,compiler::terminator}};
 auto plan=std::make_unique<construction::Plan>();
 assert(plan->initialize(program,identity));
 plan->emitted[1]=true;
 auto& manifest=plan->graphs[1];
 manifest.nodeCount=6;
 manifest.sourceCount=1;
 manifest.sources[0]={0,0x567d3,0x74001,master+5,master+8,2,1,compiler::noSource,true};
 manifest.nodes[0]={0,0x563d6,master,master+1,0,compiler::noSource,prefix,true,false};
 manifest.nodes[1]={0,0x54e61,master+1,master+2,3,compiler::noSource,gate,true,false};
 manifest.nodes[2]={0x56792,0x5678c,master+5,master+6,2,0,0x56798,true,false};
 manifest.nodes[3]={0,0x567ab,master+8,master+9,2,compiler::noSource,copy,true,false};
 manifest.nodes[4]={0,0x5641a,master+11,master+12,0,compiler::noSource,tail,true,false};
 manifest.nodes[5]={compiler::terminator,0x54c1b,master+12,master+13,1,compiler::noSource,0xf60,true,true};
 cm::Owner memory;
 assert(memory.prepare(nullptr,0)==cm::Status::applied);
 const auto x=[&](unsigned at,int value){assert(memory.write(cm::Area::x,at,value)==cm::Status::applied);};
 const auto y=[&](unsigned at,int value){assert(memory.write(cm::Area::y,at,value)==cm::Status::applied);};
 for(unsigned i=0;i<records.size();++i){x(master+i,records[i]);x(live+i,records[i]);}
 x(live+7,0x1200);x(control,0);
 x(0x54132,program);x(0x1f3a,identity);x(0x1f66,0x565ba);
 x(0x1f67,master);x(0x1f68,records.size());x(0x1f88,live);
 x(0x1f8a,0x70000);x(0x55249,0);x(0x5524a,0);
 y(0x16,1);y(0x22,4);y(0x25,2);y(0x27,0);y(0x55247,0x4a000);
 for(unsigned i=0;i<6;++i){y(0xc00+i,800+i);x(0x1200+i,0);y(0x1400+i,0);}

 const auto read=[&](g::Space s,unsigned at){return memory.read(s,at);};
 const auto fixed=[&](unsigned entry,auto& q,const auto& memory,auto&,auto& output){
  if(entry==0x563dd){
   assert(q.r[3]==live+1);
   q.r[3]=live+2;q.r[5]=gate;output={q.r[5],0,false};
  }else if(entry==0x56421){
   assert(q.r[3]==live+12&&q.r[5]==tail);
   for(unsigned i=0;i<4;++i)assert(memory(g::Space::y,0x1400+i)==int(800+i));
   q.r[3]=live+13;q.r[5]=0xf60;output={0x56430,0,false};
  }else{
   assert(entry==0x56430&&q.r[3]==live+13&&q.r[5]==0xf60);
   output={q.r[5],0,true};
  }
  return g::Status::applied;
 };
 w::Registers q;q.r[3]=live;q.r[7]=0x4a800;q.m.fill(0xffffff);
 w::Cursor cursor;w::Journal journal;w::Result result;
 const auto step=[&]{return w::stepRetained(*plan,cursor,q,read,journal,result,fixed);};
 const auto publish=[&]{assert(memory.publish(journal)==cm::Status::applied);journal.clear();};
 assert(step()==w::Status::applied&&cursor.retained.live==live&&cursor.nextEntry==prefix);
 publish();
 assert(step()==w::Status::applied&&cursor.nextEntry==gate);
 publish();
 assert(step()==w::Status::applied&&cursor.nextEntry==0x56798);
 publish();
 auto original=q;
 const auto before=cursor;
 result={3,true,2};
 x(0x1f3a,identity+1);
 assert(step()==w::Status::invalidInput&&same(q,original)&&!journal.size());
 x(0x1f3a,identity);
 x(0x1f88,live+8);
 assert(step()==w::Status::invalidInput&&same(q,original)&&!journal.size());
 x(0x1f88,live);
 x(live+8,0x56430);
 assert(step()==w::Status::graphRejected&&same(q,original)&&!journal.size());
 x(live+8,copy);
 assert(result.callbacks==3&&result.complete&&result.compiledSources==2&&cursor.visits==before.visits);

 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=step();
 allocation_probe::trackAllocations=false;
 assert(status==w::Status::applied&&!allocation_probe::allocations&&result.compiledSources==1);
 assert(cursor.nextEntry==copy&&q.r[3]==live+9&&read(g::Space::x,master+7)==0x1000);
 assert(!journal.latest(0x1000)&&journal.latest(0x1200)==800);
 publish();
 assert(step()==w::Status::applied&&cursor.nextEntry==tail&&q.r[3]==live+12&&journal.latest(0x1001400)==800);
 publish();
 assert(step()==w::Status::applied&&cursor.stage==w::Stage::voice&&cursor.nativeTail&&cursor.nextEntry==0x56430);
 publish();
 assert(step()==w::Status::applied&&cursor.stage==w::Stage::finish&&result.compiledSources==0);
 publish();
 assert(step()==w::Status::applied&&result.complete);
 publish();

 // The original nonzero gate jumps over the source to an authenticated
 // record. Its saved control lives in the work copy, never in the master.
 x(control,1);q.r[3]=live;cursor={};
 assert(step()==w::Status::applied);publish();
 assert(step()==w::Status::applied);publish();
 assert(step()==w::Status::applied&&cursor.nextEntry==copy&&result.compiledSources==0);
 assert(journal.latest(live+3)==1&&!journal.latest(master+3));
 journal.clear();

 // P543D0 publishes the real allocation/copy to the same pending journal
 // before the already-entered graph runs. P0F59/P0F60 execute once.
 namespace Supervisor=virion::ti2::canonical_program_supervisor;
 x(0x53b03,0x76000);x(0x53b04,0x76002);x(0x53b06,0x100);
 x(0x76000,live-2);x(0x76001,0x100);x(0x1f88,0x77000);
 x(master+9,0x1000);x(control,0);
 for(unsigned i=0;i<0x100;++i)x(live-2+i,0);
 for(unsigned i=0;i<6;++i)x(0x1000+i,0);
 w::SupervisorWork<decltype(fixed)> service{plan.get(),&fixed};
 q={};q.m.fill(0xffffff);q.r[7]=0x4a800;
 q.a=std::int64_t(0x20000)<<24;q.b=std::int64_t(0x50000)<<24;
 const auto beforeCopy=q;
 cursor=w::Cursor::forTransition(0x543d0);
 assert(step()==w::Status::applied&&cursor.stage==w::Stage::begin&&q.r[3]==live);
 assert(journal.latest(0x1f88)==int(live)&&journal.latest(live)==int(prefix));
 assert(!journal.latest(0x1f02)&&!journal.latest(0x55249));
 journal.clear();q=beforeCopy;
 x(master+8,0x1750);
 assert(Supervisor::process(0x543d0,q,read,journal,service).status==Supervisor::Status::unsupportedGraph);
 assert(same(q,beforeCopy)&&!journal.size()&&read(g::Space::x,0x1f88)==0x77000);
 x(master+8,copy);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto called=Supervisor::process(0x543d0,q,read,journal,service);
 allocation_probe::trackAllocations=false;
 assert(called&&!allocation_probe::allocations&&q.r[5]==0xf60&&q.r[3]==live+13);
 assert(journal.latest(0x1f88)==int(live)&&journal.latest(0x1001400)==800);
 unsigned prefixWrites=0,meterWrites=0;
 for(unsigned i=0;i<journal.size();++i){
  prefixWrites+=journal.at(i)->address==0x1f02;
  meterWrites+=journal.at(i)->address==0x55249;
 }
 assert(prefixWrites==1&&meterWrites==1);
 publish();
 x(control,1);x(0x1f7e,0x40000);
 assert(Supervisor::process(0xf51,q,read,journal,service));
 assert(!journal.latest(0x1f88)&&journal.latest(live+3)==1);
 journal.clear();
 cursor=w::Cursor::forTransition();
 assert(step()==w::Status::applied&&cursor.stage==w::Stage::begin&&q.r[3]==live);
 assert(!journal.latest(0x1f88)&&!journal.latest(live));
 publish();
 assert(step()==w::Status::applied&&cursor.nextEntry==prefix);
 publish();
 assert(step()==w::Status::applied&&cursor.nextEntry==gate);
 publish();
 assert(step()==w::Status::applied&&cursor.nextEntry==copy&&journal.latest(live+3)==1);
}
int main(){
 checkRetainedDispatch();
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
 std::cout<<"PASS staged native work prefix/ring-meter return, retained compiled source dispatch, explicit voice continuation, RAM publication, ordered writes, atomic rejection/capacity/budget rollback and zero allocations\n";
}
