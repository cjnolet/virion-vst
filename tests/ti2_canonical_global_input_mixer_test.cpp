#include <virion/ti2_canonical_global_input_mixer.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_global_input_mixer;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 std::map<unsigned,c::Word> memory{{0x71000,0x55452},{0x71001,0},{0x55247,0x4a000},{0x5524c,0},{0x1000016,1},{0x1000027,0},{0x1000b52,1},{0x48293,0}};
 const auto seedRing=[&](){for(unsigned at=0x4a000;at<0x4e000;++at)memory[at]=int(at-0x4a000+1);};seedRing();
 for(unsigned i=0;i<4;++i){const unsigned at=std::array<unsigned,4>{{0x51f00,0x51f03,0x51f42,0x51f45}}[i];memory[at]=0x55452;memory[at+1]=std::array<int,4>{{0,16,6,22}}[i];}
 unsigned missing=0xffffffffu;const auto read=[&](c::Space area,unsigned at)->std::optional<c::Word>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<c::Word>{}:found->second;};
 c::Registers initial;initial.m.fill(0xffffff);initial.n.fill(17);initial.r.fill(0x12345);initial.r[0]=0x4c200;initial.r[1]=0x71000;initial.a=123;initial.b=-456;initial.x0=77;initial.x1=88;initial.y0=99;initial.y1=111;c::Reject calls;
 auto writes=std::make_unique<c::Journal>();assert(writes->stage(7,9));auto registers=initial;missing=0x4a800;
 assert(c::process(c::Entry::copy50580,registers,read,*writes,calls).status==c::Status::missingWord&&same(registers,initial)&&writes->size()==1);
 missing=0xffffffffu;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::copy50580,registers,read,*writes,calls);
 allocation_probe::trackAllocations=false;
 assert(status&&!allocation_probe::allocations&&writes->latest(0x4c200)==1&&writes->latest(0x4c201)==33&&writes->latest(0x4c23e)==1985&&writes->latest(0x4c23f)==2017&&registers.y0==2049&&registers.r[4]==0x4a820&&registers.r[6]==0x4a840&&registers.m[4]==initial.m[0]&&registers.m[6]==initial.m[0]);
 assert(memory[0x4c200]==8705);
 // Preserve the observed X-store then Y-read order for external aliases.
 writes->clear();registers=initial;registers.r[0]=0x4a060;
 assert(c::process(c::Entry::copy50580,registers,read,*writes,calls)&&writes->latest(0x4a063)==1);
 writes->clear();registers=initial;registers.r[0]=0x4a07f;
 assert(c::process(c::Entry::copy50580,registers,read,*writes,calls)&&writes->latest(0x4a083)==33);
 writes->clear();registers=initial;assert(writes->stage(0x71001,16));
 assert(c::process(c::Entry::copy50580,registers,read,*writes,calls)&&writes->latest(0x4c200)==17);
 writes->clear();registers=initial;
 assert(c::process(c::Entry::service50565,registers,read,*writes,calls)&&writes->latest(0x4c200)==1&&writes->latest(0x4c240)==17);
 writes->clear();registers=initial;memory[0x48293]=-1;
 assert(c::process(c::Entry::service50565,registers,read,*writes,calls)&&writes->latest(0x4c200)==7&&writes->latest(0x4c240)==23);
 writes->clear();registers=initial;memory[0x1000b52]=0;missing=0x48293;
 assert(c::process(c::Entry::service50565,registers,read,*writes,calls)&&!writes->size()&&registers.a==0&&registers.r==initial.r);
 missing=0xffffffffu;memory[0x1000b52]=1;registers=initial;memory[0x71000]=0xdead0;
 assert(c::process(c::Entry::copy50580,registers,read,*writes,calls).status==c::Status::unsupportedCall&&same(registers,initial)&&!writes->size());memory[0x71000]=0x55452;
 auto full=std::make_unique<c::Journal>();for(unsigned i=0;i<full->capacity()-3;++i)assert(full->stage(0x90000+i,0));const auto before=full->size();
 assert(c::process(c::Entry::copy50580,registers,read,*full,calls).status==c::Status::capacity&&same(registers,initial)&&full->size()==before);
 assert(c::process(c::Entry(0),registers,read,*writes,calls).status==c::Status::invalidInput&&same(registers,initial));
 std::cout<<"PASS native global input descriptor copies, parallel alias reads, final prefetch and modifier restoration, pending descriptor forwarding, actual primary/alternate/bypass paths, late/capacity/provider/input rollback and zero allocation; synthetic contract\n";
}
