#include <virion/ti2_canonical_global_input.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_global_input;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 std::map<unsigned,c::Word> memory;
 for(unsigned at=0x4c200;at<=0x4c280;++at)memory[at]=int(at-0x4c200+1)*1000;
 for(unsigned at=0x70000;at<0x70020;++at)memory[at]=0;
 for(unsigned i=0;i<7;++i)memory[0x482a0+i]=i?0:0x400000;
 for(unsigned i=0;i<4;++i)memory[std::array<unsigned,4>{{0x482ab,0x482af,0x482b3,0x482b7}}[i]]=int(0x70000+4*i);
 memory[0x48297]=0x20000;memory[0x48298]=1;memory[0x1000b52]=1;
 unsigned missing=0xffffffffu;const auto read=[&](c::Space area,unsigned at)->std::optional<c::Word>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<c::Word>{}:found->second;};
 c::Registers initial;initial.m.fill(0xffffff);initial.n.fill(17);initial.r.fill(0x12345);initial.a=123;initial.b=-456;initial.x0=77;initial.x1=88;initial.y0=99;initial.y1=111;
 auto writes=std::make_unique<c::Journal>();assert(writes->stage(7,9));auto registers=initial;
 missing=0x482b7;
 assert(c::process(c::Entry::serviceD84,registers,read,*writes)==c::Status::missingWord&&same(registers,initial)&&writes->size()==1);
 missing=0xffffffffu;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::serviceD84,registers,read,*writes);
 allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x4c200)==500&&writes->latest(0x4c201)==500&&writes->latest(0x4c23f)==31500);
 assert(writes->latest(0x4c240)==32500&&writes->latest(0x4c241)==32500&&writes->latest(0x4c27f)==63500&&registers.r[1]==0x4c240&&registers.r[4]==0x4c280);
 assert(memory[0x4c201]==2000&&memory[0x4c241]==66000);
 // Input attenuation retains the final cross-buffer prefetch; no SIMD tail
 // or omitted "unused" read may change the original read contract.
 writes->clear();registers=initial;missing=0x4c23f;
 assert(c::process(c::Entry::attenuate5212B,registers,read,*writes)==c::Status::missingWord&&same(registers,initial)&&!writes->size());
 missing=0xffffffffu;assert(writes->stage(0x482a0,0));registers=initial;
 assert(c::process(c::Entry::filter52231,registers,read,*writes)==c::Status::applied&&writes->latest(0x4c200)==0&&writes->latest(0x4c27f)==0);
 writes->clear();registers=initial;memory[0x48298]=0;memory[0x48297]=0;missing=0x1000b52;
 assert(c::process(c::Entry::serviceD84,registers,read,*writes)==c::Status::applied&&!writes->size()&&registers.a==0);
 // The standalone attenuation body still reads its parallel gain input even
 // when the input flag is zero. Standalone filter does not read that gain.
 missing=0xffffffffu;memory[0x1000b52]=0;memory.erase(0x48297);registers=initial;
 assert(c::process(c::Entry::attenuate5212B,registers,read,*writes)==c::Status::missingWord&&same(registers,initial)&&!writes->size());
 assert(c::process(c::Entry::filter52231,registers,read,*writes)==c::Status::applied&&!writes->size()&&registers.a==0);
 memory[0x48297]=0x20000;memory[0x48298]=1;memory[0x1000b52]=1;registers=initial;
 auto full=std::make_unique<c::Journal>();for(unsigned i=0;i<full->capacity()-4;++i)assert(full->stage(0x90000+i,0));const auto before=full->size();
 assert(c::process(c::Entry::serviceD84,registers,read,*full)==c::Status::capacity&&same(registers,initial)&&full->size()==before);
 memory[0xb52]=-8388608;memory[0xb51]=8388607;memory[0xb53]=-1;
 assert(c::process(c::Entry::scratch530B6,registers,read,*writes)==c::Status::applied&&registers.a==0&&writes->size()==6&&writes->latest(0x1000b52)==-8388608&&writes->latest(0x1000b51)==8388607&&writes->latest(0x1000b53)==-1);
 for(unsigned at:{0xb52u,0xb51u,0xb53u})assert(writes->latest(at)==0);
 for(unsigned i=0;i<writes->size();++i){const auto item=*writes->at(i);memory[item.address]=item.value;}
 assert(memory[0xb52]==0&&memory[0x1000b52]==-8388608);
 writes->clear();registers=initial;
 assert(c::process(c::Entry(0),registers,read,*writes)==c::Status::invalidInput&&same(registers,initial)&&!writes->size());
 registers.m[0]=0x1000000;const auto bad=registers;
 assert(c::process(c::Entry::serviceD84,registers,read,*writes)==c::Status::invalidInput&&same(registers,bad));
 std::cout<<"PASS native global input actual half-scale filter prefetch/history and unity attenuation, late missing/capacity/input rollback, pending coefficient alias, disabled read order, long-word scratch publication and zero allocation; synthetic contract\n";
}
