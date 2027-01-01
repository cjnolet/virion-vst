#include <virion/ti2_canonical_global_programs.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_global_programs;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
struct GraphReject:c::Reject {unsigned visits=0;template<class Read,class Writes>c::Status graph(unsigned,unsigned,c::Registers&,const Read&,Writes&)noexcept{++visits;return c::Status::unsupportedGraph;}};
int main(){
 std::map<unsigned,c::Word> memory;
 for(unsigned at=0x1f38;at<0x1f77;++at)memory[at]=0;
 memory[0x48468]=0x72040;memory[0x72166]=0x70000;memory[0x54133]=0x70000;memory[0x54132]=0;memory[0x545fb]=-1;memory[0x1f3a]=0x100000;memory[0x1f3b]=0x60000;
 memory[0x1f64]=0x76000;memory[0x76000]=0xe1e;memory[0x54147]=1;memory[0x548de]=0;
 memory[0x1000029]=0;memory[0x1000048]=0;memory[0x1000016]=1;
 for(unsigned i=0;i<7;++i)memory[0x4f000+i]=0;
 unsigned missing=0xffffffffu;const auto read=[&](c::Space area,unsigned at)->std::optional<c::Word>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<c::Word>{}:found->second;};
 c::Registers initial;initial.m.fill(0xffffff);initial.n.fill(17);initial.r.fill(0x12345);initial.r[7]=0x4a800;initial.a=123;initial.b=-456;initial.x0=77;initial.x1=88;initial.y0=99;initial.y1=111;
 auto writes=std::make_unique<c::Journal>();assert(writes->stage(7,9));auto registers=initial;c::Reject calls;
 missing=0x4f006;const auto rejected=c::process(c::Entry::selected560D8,registers,read,*writes,calls);
 assert(rejected.status==c::Status::missingWord&&same(registers,initial)&&writes->size()==1);
 missing=0xffffffffu;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::selected560D8,registers,read,*writes,calls);
 allocation_probe::trackAllocations=false;
 assert(status&&!allocation_probe::allocations&&writes->latest(0x54132)==0x70000&&writes->latest(0x54136)==0x100000&&writes->latest(0x1f55)==0&&registers.r[5]==0xe1e&&registers.r[3]==0x76001);
 assert(memory[0x54132]==0&&memory[0x1f64]==0x76000);
 writes->clear();assert(writes->stage(0x1f3b,0x50000));registers=initial;
 assert(c::process(c::Entry::selected560D8,registers,read,*writes,calls)&&!writes->latest(0x1f55)&&registers.x0==0x80000&&registers.a==c::I(0x50000)*0x1000000);
 writes->clear();registers=initial;memory[0x545fb]=0x70000;
 assert(c::process(c::Entry::selected560D8,registers,read,*writes,calls)&&!writes->latest(0x1f55)&&registers.x0==0x70000);memory[0x545fb]=-1;
 writes->clear();registers=initial;memory[0x72166]=0;missing=0x54133;
 assert(c::process(c::Entry::selected560D8,registers,read,*writes,calls)&&registers.a==0&&registers.r[1]==0&&!writes->size());memory[0x72166]=0x70000;missing=0xffffffffu;
 registers=initial;memory[0x76000]=0x12345;GraphReject graph;
 const auto graphResult=c::process(c::Entry::selected560D8,registers,read,*writes,graph);
 assert(graphResult.status==c::Status::unsupportedGraph&&graphResult.endpoint==0x12345&&same(registers,initial)&&!writes->size()&&!graph.visits);memory[0x76000]=0xe1e;
 auto full=std::make_unique<c::Journal>();for(unsigned i=0;i<full->capacity()-3;++i)assert(full->stage(0x90000+i,0));const auto before=full->size();
 assert(c::process(c::Entry::selected560D8,registers,read,*full,calls).status==c::Status::capacity&&same(registers,initial)&&full->size()==before);
 c::ReturnStack stack;stack.size=64;
 assert(c::process(c::Entry::selected560D8,registers,read,*writes,calls,&stack,0).status==c::Status::invalidInput&&same(registers,initial));
 assert(c::process(c::Entry(0),registers,read,*writes,calls).status==c::Status::invalidInput&&same(registers,initial));
 std::cout<<"PASS selected global program actual control/graph-end, mode/retained/null gates, pending mode forwarding, late missing/graph/capacity/context rollback, dependency-state rollback and zero allocation; synthetic contract\n";
}
