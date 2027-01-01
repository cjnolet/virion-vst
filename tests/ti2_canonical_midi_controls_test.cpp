#include <virion/ti2_canonical_midi_controls.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_midi_controls;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 constexpr unsigned part=0x72040,descriptor=0x47b51+2*17;
 std::map<unsigned,c::Word> memory{{0x4810f,0},{0x48111,0},{descriptor,0},{descriptor+1,0x519b2},{0x47b4d,0},{0x47b4e,0x519b2},{0x47b4f,0},{0x47b50,0x519b2}};
 for(unsigned i=0;i<0x400;++i)memory[part+i]=0;
 for(unsigned i=0;i<6;++i)memory[0x4819b+i]=0x519b0;
 unsigned missing=0xffffffffu;bool missingCode=false;unsigned programReads=0;
 const auto read=[&](c::Space area,unsigned at)->std::optional<c::Word>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<c::Word>{}:found->second;};
 const auto program=[&](unsigned at)->std::optional<c::Word>{++programReads;return at==0x519b2&&!missingCode?std::optional<c::Word>{1}:std::nullopt;};
 c::Registers initial;initial.m.fill(0xffffff);initial.n.fill(17);initial.r.fill(0x12345);initial.r[1]=part;initial.r[4]=part+0x169;initial.a=123;initial.b=-456;initial.y0=0x400000;initial.y1=17*0x10000;
 auto writes=std::make_unique<c::Journal>();auto registers=initial;
 assert(c::process(c::Entry::controller519BA,registers,read,program,*writes)==c::Status::applied&&!writes->size()&&!programReads&&registers.r[2]==descriptor&&registers.r[5]==0x481a1);
 registers=initial;missing=0x481a0;
 assert(c::process(c::Entry::controller519BA,registers,read,program,*writes)==c::Status::missingWord&&same(registers,initial)&&!writes->size()&&!programReads);missing=0xffffffffu;
 assert(writes->stage(0x4819d,0x519b2));registers=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::controller519BA,registers,read,program,*writes);
 allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&programReads==1&&writes->latest(descriptor)==0x400000&&memory[descriptor]==0);
 writes->clear();registers=initial;missingCode=true;memory[0x4810f]=1;
 assert(c::process(c::Entry::controller519BA,registers,read,program,*writes)==c::Status::missingWord&&same(registers,initial)&&!writes->size());missingCode=false;
 writes->clear();registers=initial;programReads=0;missing=0x47c51+2*17;
 assert(c::process(c::Entry::alternate519CE,registers,read,program,*writes)==c::Status::applied&&!writes->size()&&!programReads&&registers.r[2]==missing);missing=0xffffffffu;
 writes->clear();registers=initial;
 assert(c::process(c::Entry::pressure519D6,registers,read,program,*writes)==c::Status::applied&&writes->latest(0x47b4d)==0x400000);
 writes->clear();registers=initial;registers.a=c::I(0x400000)*0x1000000;registers.y1=0;
 assert(c::process(c::Entry::bend519D9,registers,read,program,*writes)==c::Status::applied&&writes->latest(0x47b4f)==0);
 writes->clear();registers=initial;registers.a=0;registers.y1=0;
 assert(c::process(c::Entry::bend519D9,registers,read,program,*writes)==c::Status::applied&&writes->latest(0x47b4f)==-8388608);
 writes->clear();registers=initial;registers.a=c::I(0x7f0000)*0x1000000;registers.y1=0x7f0000;
 assert(c::process(c::Entry::bend519D9,registers,read,program,*writes)==c::Status::applied&&writes->latest(0x47b4f)==0x7ffc00);
 writes->clear();registers=initial;auto full=std::make_unique<c::Journal>();while(full->size()<full->capacity())assert(full->stage(7,9));const auto before=full->size();
 assert(c::process(c::Entry::controller519BA,registers,read,program,*full)==c::Status::capacity&&same(registers,initial)&&full->size()==before);
 c::ReturnStack stack;stack.size=64;
 assert(c::process(c::Entry::controller519BA,registers,read,program,*writes,&stack,0)==c::Status::invalidInput&&same(registers,initial));
 assert(c::process(c::Entry(0),registers,read,program,*writes)==c::Status::invalidInput&&same(registers,initial));
 std::cout<<"PASS native MIDI whitelist/alternate suppression, pending whitelist forwarding, pressure/bend laws, real51A10/CB4 continuation, missing code/read/capacity/context/input rollback and zero allocation; synthetic contract\n";
}
