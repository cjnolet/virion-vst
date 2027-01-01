#include <virion/ti2_canonical_system_values.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <memory>
#include <iostream>
namespace c=virion::ti2::canonical_system_values;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 c::Registers initial;initial.m.fill(0xffffff);initial.r.fill(0x12345);initial.n.fill(17);initial.a=3*virion::ti2::canonical_clock::detail::unit+7;initial.b=-123;initial.x0=456;initial.x1=-789;initial.y0=321;initial.y1=-654;auto state=initial;auto writes=std::make_unique<c::Journal>();unsigned reads=0;
 const auto read=[&](c::Space,unsigned)->std::optional<int>{++reads;return {};};
 constexpr std::array<c::Entry,6> entries{{c::Entry::value5197F,c::Entry::value50EEC,c::Entry::value50EF0,c::Entry::input52226,c::Entry::value52557,c::Entry::clock53210}};
 constexpr std::array<unsigned,6> addresses{{0x46ead,0x46d91,0x46d92,0x48298,0x482ed,0x53eb2}};
 for(unsigned i=0;i<entries.size();++i){writes->clear();state=initial;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=c::process(entries[i],state,read,*writes);allocation_probe::trackAllocations=false;const auto key=virion::ti2::canonical_bus::key(i>=4?c::Space::y:c::Space::x,addresses[i]);assert(status==c::Status::applied&&!allocation_probe::allocations&&!reads&&same(state,initial)&&key&&writes->size()==1&&writes->latest(*key)==3);}
 writes->clear();state=initial;state.a=(std::int64_t{1}<<55)-1;const auto positive=state;assert(c::process(c::Entry::value50EEC,state,read,*writes)==c::Status::applied&&same(state,positive)&&writes->latest(0x46d91)==0x7fffff);
 writes->clear();state=initial;state.a=-(std::int64_t{1}<<55);const auto negative=state;assert(c::process(c::Entry::value50EEC,state,read,*writes)==c::Status::applied&&same(state,negative)&&writes->latest(0x46d91)==-0x800000);
 writes->clear();state=initial;state.a=-1;assert(c::process(c::Entry::value50EEC,state,read,*writes)==c::Status::applied&&writes->latest(0x46d91)==-1);
 writes->clear();state=initial;state.x1=0x800000;const auto invalid=state;assert(c::process(c::Entry::value50EEC,state,read,*writes)==c::Status::invalidInput&&same(state,invalid)&&!writes->size());
 state=initial;assert(c::process(c::Entry(0),state,read,*writes)==c::Status::unsupportedEntry&&same(state,initial)&&!writes->size());
 while(writes->size()<writes->capacity())assert(writes->stage(9,7));const auto kept=writes->size();assert(c::process(c::Entry::value50EEC,state,read,*writes)==c::Status::capacity&&same(state,initial)&&writes->size()==kept&&writes->latest(9)==7&&!reads);
 std::cout<<"PASS native system-value leaf literal destinations, limited signed56 transfers, unchanged registers, no memory/code/context reads, atomic invalid/capacity guards and zero allocations; original bodies qualified separately\n";
}
