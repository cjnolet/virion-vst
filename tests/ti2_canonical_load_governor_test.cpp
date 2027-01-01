#include <virion/ti2_canonical_load_governor.hpp>
#include <virion/ti2_canonical_memory.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include <virion/engine.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace c=virion::ti2::canonical_load_governor;
namespace cm=virion::ti2::canonical_memory;
static bool same(const c::Registers& a,const c::Registers& b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
static bool same(const c::Frontier& a,const c::Frontier& b){return a.nextEntry==b.nextEntry&&a.delayNops==b.delayNops&&a.steals==b.steals&&a.loads==b.loads&&a.qualityRequests==b.qualityRequests;}
static bool sameJournal(const c::Journal& a,const c::Journal& b){if(a.size()!=b.size())return false;for(unsigned i=0;i<a.size();++i)if(a.at(i)->address!=b.at(i)->address||a.at(i)->value!=b.at(i)->value)return false;return true;}
int main(){
    cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
    const auto seed=[&](cm::Area area,unsigned at,int value){assert(memory.write(area,at,value)==cm::Status::applied);};
    for(unsigned at:{0x545fcu,0x548ceu,0x548cfu,0x548d0u,0x548d1u,0x548d2u,0x548d3u,0x548d6u,0x548d8u,0x548d9u,0x548dau,0x548dbu,0x548dfu,0x548e0u,0x5413cu,0x54144u,0x54131u,0x54134u,0x55249u,0x5524au})seed(cm::Area::x,at,0);
    seed(cm::Area::x,0x55248,0x100000);seed(cm::Area::x,0x548d4,0x400000);seed(cm::Area::x,0x545fb,-1);
    seed(cm::Area::y,0x55247,0x4a000);seed(cm::Area::y,0x4a,-8388608);seed(cm::Area::y,0x16,1);
    for(unsigned i=0;i<9;++i)seed(cm::Area::y,0x548e1+i,int(i+1));
    unsigned missing=0xffffffffu;std::optional<unsigned> observedMissing;
    const auto read=[&](c::Space area,unsigned at)->std::optional<int>{const auto key=cm::Owner::key(cm::Area(unsigned(area)),at);auto value=key&&*key==missing?std::nullopt:memory.read(area,at);if(!value)observedMissing=key;return value;};
    c::Registers initial;initial.m.fill(0xffffff);initial.r.fill(0x12345);initial.n.fill(17);initial.r[7]=0x4a800;
    initial.a=123;initial.b=-456;initial.x0=789;initial.x1=1011;initial.y0=1213;initial.y1=1415;
    const c::Frontier sentinel{0xabcdef,55,66,77,88};auto frontier=sentinel;auto q=initial;
    auto writes=std::make_unique<c::Journal>();assert(writes->stage(7,9));
    missing=0x548e3;observedMissing.reset();
    assert(c::process(c::Entry::service548EA,q,read,*writes,frontier)==c::Status::missingWord&&observedMissing==missing);
    assert(same(q,initial)&&same(frontier,sentinel)&&writes->size()==1&&!writes->latest(0x548ce)&&memory.read(cm::Area::x,0x548d6)==0);
    missing=0xffffffffu;observedMissing.reset();assert(writes->stage(0x548e2,100));
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(c::process(c::Entry::service548EA,q,read,*writes,frontier)==c::Status::applied);
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&!observedMissing);
    assert(frontier.nextEntry==0&&frontier.delayNops==1562&&!frontier.steals&&!frontier.loads&&!frontier.qualityRequests);
    assert(writes->latest(0x548d6)==100&&writes->latest(0x548ce)==0x100000&&memory.read(cm::Area::x,0x548d6)==0);
    assert(q.r[4]==initial.r[4]&&q.r[7]==initial.r[7]&&q.m==initial.m&&q.n==initial.n);
    // Both public canonical bindings run the same owned native processing.
    auto boundWrites=std::make_unique<c::Journal>();assert(boundWrites->stage(7,9)&&boundWrites->stage(0x548e2,100));auto bound=initial;
    virion::ti2::canonical_frame_utilities::Reject reject;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto utility=virion::ti2::canonical_frame_utilities::process(0x548ea,bound,read,*boundWrites,reject);
    allocation_probe::trackAllocations=false;assert(utility&&!allocation_probe::allocations&&same(bound,q)&&sameJournal(*boundWrites,*writes));
    auto engine=std::make_unique<virion::Engine>();boundWrites->clear();assert(boundWrites->stage(7,9)&&boundWrites->stage(0x548e2,100));bound=initial;c::Frontier boundFrontier;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto boundStatus=engine->processTI2CanonicalLoadGovernor(c::Entry::service548EA,bound,read,*boundWrites,boundFrontier);
    allocation_probe::trackAllocations=false;assert(boundStatus==c::Status::applied&&!allocation_probe::allocations&&same(bound,q)&&sameJournal(*boundWrites,*writes)&&same(boundFrontier,frontier));
    assert(memory.publish(*writes)==cm::Status::applied&&memory.read(cm::Area::x,0x548d6)==100);
    // An earlier measurement store must be consumed by the busy-prefix owner.
    writes->clear();assert(writes->stage(0x55248,0x200000));q=initial;frontier=sentinel;
    assert(c::process(c::Entry::prefix548EA,q,read,*writes,frontier)==c::Status::applied&&frontier.nextEntry==0x54902&&frontier.delayNops==1562&&writes->latest(0x548ce)==0x200000);
    assert(memory.read(cm::Area::x,0x55248)==0x100000);
    // Bounded work retirement rejects without inventing a successful steal.
    seed(cm::Area::x,0x548d0,0x500000);seed(cm::Area::x,0x548d4,0x400000);
    writes->clear();assert(writes->stage(7,9));q=initial;frontier=sentinel;observedMissing.reset();
    assert(c::process(c::Entry::service548EA,q,read,*writes,frontier,0)==c::Status::budgetExceeded&&!observedMissing);
    assert(same(q,initial)&&same(frontier,sentinel)&&writes->size()==1&&!writes->latest(0x548d6));
    seed(cm::Area::x,0x548d0,0);seed(cm::Area::x,0x548cf,0);
    auto full=std::make_unique<c::Journal>();for(unsigned i=0;i<full->capacity()-10;++i)assert(full->stage(0x90000+i,0));
    const auto before=full->size();q=initial;frontier=sentinel;
    assert(c::process(c::Entry::service548EA,q,read,*full,frontier)==c::Status::capacity);
    assert(same(q,initial)&&same(frontier,sentinel)&&full->size()==before);
    q=initial;frontier=sentinel;assert(c::process(c::Entry(999),q,read,*writes,frontier)==c::Status::invalidInput&&same(q,initial)&&same(frontier,sentinel));
    q.r[0]=0x1000000;const auto bad=q;assert(c::process(c::Entry::service548EA,q,read,*writes,frontier)==c::Status::invalidInput&&same(q,bad));
    std::cout<<"PASS native governor atomic late missing/capacity/steal-budget/input rejection, pending aliases/measurement, native frame/Engine binding equality, real busy-delay count, explicit publication and zero processing allocations; synthetic contract fixture\n";
}
