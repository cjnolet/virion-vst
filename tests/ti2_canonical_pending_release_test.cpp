#include <virion/ti2_canonical_pending_release.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_pending_release;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 constexpr unsigned part=0x74040,partY=part+0x169,physical=0x50,expanded=0x45c80,work=0x72000,program=0x78000;
 std::map<unsigned,c::Word> memory{{0x49236,1},{0x4923c,0},{0x54133,program},{0x54132,0},{0x1f3a,0x100000},{0x1f3c,3},{part+0x126,program},{physical+0x2b,expanded},{physical+0x2c,part},{0x1000000+physical+0x2c,-0x10000},{physical+0x1a,123},{0x1000000+physical+0x20,456},{physical+0x30,0},{expanded+5,789},{expanded+0x33,work},{work+7,0x40000},{0x49a61,5}};
 for(unsigned row=0;row<16;++row)for(unsigned field=0;field<5;++field)memory[0x49a62+5*row+field]=field?0:int(row);
 unsigned missing=0xffffffffu;const auto read=[&](c::Space area,unsigned at)->std::optional<c::Word>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<c::Word>{}:found->second;};
 c::Registers initial;initial.m.fill(0xffffff);initial.n.fill(17);initial.r.fill(0x12345);initial.r[0]=physical;initial.r[1]=part;initial.r[4]=partY;initial.a=123;initial.b=-456;initial.x0=77;initial.x1=88;initial.y0=99;initial.y1=111;
 auto writes=std::make_unique<c::Journal>();assert(writes->stage(7,9));auto registers=initial;c::Result result{77,88};
 missing=expanded+5;
 assert(c::process(c::Entry::service53632,registers,read,*writes,result)==c::Status::missingWord&&same(registers,initial)&&writes->size()==1&&result.releases==77&&result.workDecrements==88);
 missing=0xffffffffu;
 assert(c::process(c::Entry::service53632,registers,read,*writes,result,0)==c::Status::budgetExceeded&&same(registers,initial)&&writes->size()==1&&result.releases==77);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::service53632,registers,read,*writes,result);
 allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&result.releases==1&&result.workDecrements==1);
 assert(writes->latest(0x1000000+physical+0x2c)==-0x20000&&writes->latest(work+7)==0x20000&&writes->latest(0x1f3c)==2);
 assert(writes->latest(0x49a61)==4&&writes->latest(0x49a62)==4&&writes->latest(0x49a63)==int(part)&&writes->latest(0x49a64)==123&&writes->latest(0x49a65)==456&&writes->latest(0x49a66)==789);
 assert(memory[0x1f3c]==3&&memory[work+7]==0x40000&&memory[0x1000000+physical+0x2c]==-0x10000);
 // A pending physical marker is consumed by the real scanner, not inferred
 // from native amplitude/elapsed time. Paired marks are deferred to next visit.
 writes->clear();registers=initial;assert(writes->stage(0x1000000+physical+0x2c,0x10000));memory[0x4923c]=physical;memory[physical+0x30]=0x82;
 assert(c::process(c::Entry::service53632,registers,read,*writes,result)==c::Status::applied&&!result.releases&&!result.workDecrements&&writes->latest(0x4923c)==0&&writes->latest(0x1000000+physical+0x2c)==-0x10000&&writes->latest(0x10000ae)==-0x10000);
 memory[0x4923c]=0;memory[physical+0x30]=0;
 // The work owner's early return intentionally leaves the selected program
 // in R1; only the actual decrement branch restores its saved part.
 writes->clear();registers=initial;memory[work+7]=0x20000;
 assert(c::process(c::Entry::work5650F,registers,read,*writes,result)==c::Status::applied&&!result.workDecrements&&registers.r[1]==0x1f38&&writes->latest(0x1000034)==int(part));memory[work+7]=0x40000;
 // No queue candidate below 7F0000 means the actual incoming R4 survives.
 // It is not replaced by an invented first/oldest record.
 writes->clear();registers=initial;for(unsigned row=0;row<16;++row)memory[0x49a62+5*row]=0x7f0000;
 assert(c::process(c::Entry::queue53045,registers,read,*writes,result)==c::Status::applied&&writes->latest(partY)==4&&writes->latest(partY+1)==int(part)&&!writes->latest(0x49a62));
 auto full=std::make_unique<c::Journal>();for(unsigned i=0;i<full->capacity()-3;++i)assert(full->stage(0x90000+i,0));const auto before=full->size();registers=initial;result={77,88};
 assert(c::process(c::Entry::service53632,registers,read,*full,result)==c::Status::capacity&&same(registers,initial)&&full->size()==before&&result.releases==77&&result.workDecrements==88);
 writes->clear();registers=initial;memory[0x49236]=56;
 assert(c::process(c::Entry::service53632,registers,read,*writes,result)==c::Status::invalidInput&&same(registers,initial)&&!writes->size());
 assert(c::process(c::Entry(0),registers,read,*writes,result)==c::Status::invalidInput&&same(registers,initial));
 std::cout<<"PASS native physical pending-release queue/work stores, deferred pair markers, real early-return R1, no-oldest context retention, pending forwarding, late/capacity/budget/input rollback and zero allocation; synthetic contract\n";
}
