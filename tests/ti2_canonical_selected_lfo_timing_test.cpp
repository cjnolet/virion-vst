#include <virion/ti2_canonical_selected_lfo_timing.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_selected_lfo_timing;namespace cm=virion::ti2::canonical_memory;namespace bus=virion::ti2::canonical_bus;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 std::map<unsigned,c::Word>memory{{0x48293,0},{0x4806d,0},{0x480b7,0},{0xb10,-1},{0xffff8f,0x2800}};
 unsigned programReads=0;bool missing=false;const auto read=[&](c::Space s,unsigned at)->std::optional<c::Word>{const auto key=bus::key(s,at);if(!key)return {};const auto found=memory.find(*key);return found==memory.end()?std::nullopt:std::optional<c::Word>{found->second};};
 const auto program=[&](unsigned at)->std::optional<c::Word>{++programReads;return missing?std::nullopt:at==0x4f1ba?std::optional<c::Word>{0x12345}:at==0x4f1bc?std::optional<c::Word>{0x23456}:at==0x4f1bd?std::optional<c::Word>{0x34567}:std::nullopt;};
 c::Registers initial;initial.m.fill(0xffffff);initial.a=0;initial.b=123;auto registers=initial;auto writes=std::make_unique<c::Journal>();
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=c::process(c::Entry::first4F13B,registers,read,program,*writes);
 allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&!programReads&&writes->size()==1&&writes->latest(0xb10)==-1&&registers.b==-c::I(0x1000000));
 writes->clear();registers=initial;memory[0xb10]=0;
 assert(c::process(c::Entry::first4F13B,registers,read,program,*writes)==c::Status::applied&&writes->latest(*cm::Owner::key(cm::Area::p,0x5a))==0x12345&&programReads==1);
 writes->clear();registers=initial;assert(writes->stage(*cm::Owner::key(cm::Area::p,0x4f1ba),0x77777));programReads=0;
 assert(c::process(c::Entry::first4F13B,registers,read,program,*writes)==c::Status::applied&&writes->latest(*cm::Owner::key(cm::Area::p,0x5a))==0x77777&&!programReads);
 writes->clear();registers=initial;assert(c::process(c::Entry::enable4F16D,registers,read,program,*writes)==c::Status::applied&&writes->latest(0xffff8f)==0x2802&&writes->latest(0xb11)==-1&&writes->latest(*cm::Owner::key(cm::Area::p,0x56))==0x34567);
 writes->clear();registers=initial;memory[0xffff8f]=0x302800;
 assert(c::process(c::Entry::enable4F16D,registers,read,program,*writes)==c::Status::applied&&writes->latest(0xffff8f)==0x2802);
 registers=initial;assert(c::process(c::Entry::enable4F16D,registers,read,program,*writes)==c::Status::applied&&writes->latest(0xffff8f)==0x2802);
 writes->clear();registers=initial;missing=true;
 assert(c::process(c::Entry::enable4F16D,registers,read,program,*writes)==c::Status::missingWord&&same(registers,initial)&&!writes->size());missing=false;
 memory.erase(0xffff8f);assert(c::process(c::Entry::enable4F16D,registers,read,program,*writes)==c::Status::missingWord&&same(registers,initial)&&!writes->size());memory[0xffff8f]=0;
 memory[*bus::key(c::Space::y,0xb11)]=0x12345;assert(c::process(c::Entry::indirect25D,registers,read,program,*writes)==c::Status::unsupportedCall&&same(registers,initial)&&!writes->size());
 memory[*bus::key(c::Space::y,0xb11)]=0x4f1dc;memory[0x48468]=0x74040;
 for(int offset:{-0x26,-0x1e,-0x16})memory[0x74040+0x169+offset]=0;
 memory[0xb0e]=0;memory[*bus::key(c::Space::y,0xb0e)]=0;memory[*bus::key(c::Space::y,0xb10)]=0;memory[0xb0f]=0;memory[0x46935]=0;memory[0x46936]=0;
 assert(c::process(c::Entry::indirect25D,registers,read,program,*writes)==c::Status::applied&&registers.r[1]==0x74040&&registers.r[4]==0x741a9&&writes->latest(0xb10)==-1&&writes->latest(0xb11)==-1);
 writes->clear();registers=initial;memory[0x4829a]=memory[0x4829b]=0;
 for(unsigned i=0;i<128;++i)memory[0x4c200+i]=0x710000;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto clipped=c::process(c::Entry::input4F233,registers,read,program,*writes);
 allocation_probe::trackAllocations=false;
 assert(clipped==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x4829a)==0x95c0&&writes->latest(0x4829b)==0x95c0&&registers.r[0]==0x4c280);
 writes->clear();registers=initial;memory.erase(0x4c27f);
 assert(c::process(c::Entry::input4F233,registers,read,program,*writes)==c::Status::missingWord&&same(registers,initial)&&!writes->size());
 writes->clear();registers=initial;memory[0x53ebe]=0x7fffff;memory[0x53eba]=0;
 memory[0x46925]=memory[0x46926]=0x100000;memory[0x4692d]=memory[0x4692e]=0x200000;
 assert(c::process(c::Entry::pulse531E9,registers,read,program,*writes)==c::Status::applied&&registers.a==c::I(0x100000)*0x1000000);
 writes->clear();registers=initial;registers.r[7]=0x4a800;memory[*bus::key(c::Space::y,0xb11)]=0x4f319;memory[0x5524a]=0;memory[0x55247]=0x4a000;memory[0x55249]=0;memory[0x4693e]=0x4f1dc;
 assert(c::process(c::Entry::load4F319,registers,read,program,*writes)==c::Status::applied&&writes->latest(*bus::key(c::Space::y,0xb11))==0x4f1dc&&registers.r[2]==0x4693e&&registers.x0==0x4f1dc);
 writes->clear();registers=initial;while(writes->size()<writes->capacity()-2)assert(writes->stage(9,7));const auto size=writes->size();
 assert(c::process(c::Entry::enable4F16D,registers,read,program,*writes)==c::Status::capacity&&same(registers,initial)&&writes->size()==size);
 writes->clear();assert(c::process(c::Entry(0),registers,read,program,*writes)==c::Status::unsupportedCall&&same(registers,initial)&&!writes->size());
 std::cout<<"PASS native selected LFO timing exact reload/unchanged guards, live program/peripheral/pending words, three selected curves, same-visit clipping countdown, late sample rollback, pulse N/V, load-selector fallthrough and missing code/I-O/capacity/target/input rollback and zero allocation; synthetic contract\n";
}
