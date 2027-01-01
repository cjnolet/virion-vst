#include "virion/ti2_canonical_program_supervisor.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
#include <vector>
namespace p=virion::ti2::canonical_program_supervisor;
static bool same(const p::Registers&a,const p::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
struct GraphContext:p::Reject {
 unsigned top,continuation,visits=0;
 GraphContext(unsigned returned,unsigned stop):top(returned),continuation(stop){}
 template<class Read,class Writes>p::Status graph(unsigned entry,unsigned stop,p::Registers&,const Read&,Writes&,const virion::ti2::canonical_registers::ReturnStack* stack,std::optional<unsigned> la)noexcept {
  assert(entry==0x12345&&stop==continuation&&stack&&stack->size==2&&stack->top[0]==top&&stack->top[1]==0x1ef2&&la==0x13579);++visits;return p::Status::unsupportedGraph;
 }
};
int main(){
 std::vector<int>x(0xc0000),y(0x20000);unsigned missing=0xffffffffu;
 const auto read=[&](p::Space area,unsigned at)->std::optional<int>{if(at>=x.size()||virion::ti2::wave_cache::key(area,at)==missing)return {};return area==p::Space::x||at>=y.size()?x[at]:y[at];};
 p::Registers input;input.m.fill(0xffffff);auto r=input;auto writes=std::make_unique<p::Journal>();p::Reject calls;
 x[0x545fb]=-1;x[0x545fc]=123;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto result=p::process(0x545fe,r,read,*writes,calls);allocation_probe::trackAllocations=false;
 assert(result&&result.nextEntry==0x5385f&&!allocation_probe::allocations&&writes->latest(0x545fc)==0);
 writes->clear();r=input;x[0x545fb]=0;assert(p::process(0x545fe,r,read,*writes,calls)&&writes->latest(0x545fb)==0);
 writes->clear();r=input;x[0x54131]=0x70000;missing=0x1f3b;result=p::process(0x545fe,r,read,*writes,calls);assert(result&&result.nextEntry==0x5385f&&writes->latest(0x545fb)==0x70000);missing=0xffffffffu;
 x[0x53b03]=0x76000;x[0x53b04]=0x76002;x[0x53b06]=0x1000;x[0x76000]=0x77000;x[0x76001]=0x1000;
 writes->clear();r=input;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;result=p::process(0x5442f,r,read,*writes,calls);allocation_probe::trackAllocations=false;
 assert(result&&!allocation_probe::allocations&&writes->latest(0x54135)==0x77002&&writes->latest(0x1f8a)==0x77000&&writes->latest(0x1f77)==0&&writes->latest(0x1f8b)==0);
 writes->clear();r=input;x[0x54132]=0x70000;
 result=p::process(0x54667,r,read,*writes,calls);
 assert(result&&writes->latest(0x1f45)==0x77002&&writes->latest(0x1f80)==0x540000&&writes->latest(0x1f81)==0x7f0000&&writes->latest(0x77002)==0x70000&&writes->latest(0x77009)==0x40000&&writes->latest(0x7700a)==0x50000);
 writes->clear();assert(writes->stage(7,9));r=input;x[0x1f3a]=0x100000;
 const auto unavailable=p::process(0x54667,r,read,*writes,calls);assert(unavailable.status==p::Status::missingContext&&unavailable.endpoint==0x56006&&same(r,input)&&writes->size()==1&&writes->latest(7)==9);
 virion::ti2::canonical_registers::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
 assert(p::process(0x54667,r,read,*writes,calls,&stack).status==p::Status::missingContext&&same(r,input)&&writes->size()==1);
 stack.size=63;stack.top.fill(0x1ef2);assert(p::process(0x54667,r,read,*writes,calls,&stack,0x12345).status==p::Status::invalidInput&&same(r,input)&&writes->size()==1);
 stack.size=64;assert(p::process(0x545fe,r,read,*writes,calls,&stack,0x12345).status==p::Status::invalidInput&&same(r,input)&&writes->size()==1);
 assert(p::process(0x545fe,r,read,*writes,calls,nullptr,0x1000000).status==p::Status::invalidInput&&same(r,input)&&writes->size()==1);
 x[0x1f3a]=0;missing=0x76000;const auto late=p::process(0x54667,r,read,*writes,calls);assert(late.status==p::Status::missingWord&&same(r,input)&&writes->size()==1);missing=0xffffffffu;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,5> tiny;assert(p::process(0x5442f,r,read,tiny,calls).status==p::Status::capacity&&same(r,input)&&!tiny.size());
 writes->clear();x[0x1f3b]=0x60000;x[0x1f6f]=1;x[0x1f39]=0x71000;r=input;
 result=p::process(0x54624,r,read,*writes,calls);assert(result&&result.nextEntry==0x5385f&&writes->latest(0x545fb)==0x71000&&!writes->latest(0x545fd));
 writes->clear();assert(writes->stage(7,9));r=input;missing=0x1f3b;assert(p::process(0x54624,r,read,*writes,calls).status==p::Status::missingWord&&same(r,input)&&writes->size()==1);
 missing=0xffffffffu;x[0x545fb]=x[0x54132]=x[0x54133]=0x70000;x[0x1f3b]=0x20000;x[0x1f64]=0x71000;x[0x71000]=0x12345;x[0x1f6a]=0x72000;x[0x72000]=0x12345;
 stack.size=1;stack.top[0]=0x1ef2;GraphContext control{0x54617,0xe1e};r=input;
 assert(p::process(0x545fe,r,read,*writes,control,&stack,0x13579).status==p::Status::unsupportedGraph&&same(r,input)&&writes->size()==1&&control.visits==0);
 GraphContext audio{0x54620,0xe85};assert(p::process(0x54619,r,read,*writes,audio,&stack,0x13579).status==p::Status::unsupportedGraph&&same(r,input)&&writes->size()==1&&audio.visits==0);
 std::cout<<"PASS retained tail selection, actual linked extra-work allocation/publication, native key/velocity/modes, no allocation, late/capacity/physical-dependency rollback\n";
}
