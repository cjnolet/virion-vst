#include <virion/ti2_canonical_control_service.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_control_service;
static bool same(const c::Registers& a,const c::Registers& b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
    constexpr unsigned base=0x49951,part=0x72040;
    std::map<unsigned,c::Word> memory;
    for(unsigned i=0;i<112;++i)memory[base+i]=0;
    for(unsigned i=0;i<0x400;++i)memory[part+i]=0;
    for(unsigned at:{0x481a2u,0x481a3u,0x481a4u,0x481a8u,0x4856bu})memory[at]=0;
    memory[0x4856b]=4;memory[part+0xb1]=0x10000;memory[0x71000]=0x519b2;
    for(unsigned row=0;row<2;++row){const auto at=base+7*row;memory[at]=0x10000;memory[at+2]=part;memory[at+3]=0x71000;memory[at+4]=row?0:0x10000;memory[at+5]=row?0x40000:0x20000;memory[at+6]=0x1000;}
    unsigned missing=0xffffffffu;const auto read=[&](c::Space area,unsigned at)->std::optional<c::Word>{const auto key=virion::ti2::canonical_bus::key(area,at);if(!key||*key==missing)return {};const auto found=memory.find(*key);return found==memory.end()?std::optional<c::Word>{}:found->second;};
    c::Registers initial;initial.m.fill(0xffffff);initial.r.fill(0x12345);initial.n.fill(17);initial.r[5]=base;initial.n[5]=2;initial.a=123;initial.b=-456;
    auto writes=std::make_unique<c::Journal>();assert(writes->stage(7,9));auto registers=initial;c::Result result{55};
    missing=base+15*7+2;
    assert(c::process(c::Entry::global51A80,registers,read,*writes,result)==c::Status::missingWord&&same(registers,initial)&&writes->size()==1&&result.callbacks==55);
    missing=0xffffffffu;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto applied=c::process(c::Entry::global51A80,registers,read,*writes,result);
    allocation_probe::trackAllocations=false;
    assert(applied==c::Status::applied&&!allocation_probe::allocations&&result.callbacks==2);
    assert(writes->latest(base)==0&&writes->latest(base+4)==0x20000&&writes->latest(base+7)==0x10000&&writes->latest(base+11)==0x10000&&writes->latest(0x70fff)==0x10000);
    assert(memory[base]==0x10000&&memory[base+4]==0x10000&&!memory.count(0x70fff));
    // Pending state is consumed in actual queue order.
    writes->clear();assert(writes->stage(base+4,0));registers=initial;result={};
    assert(c::process(c::Entry::ordinaryC1C,registers,read,*writes,result)==c::Status::applied&&writes->latest(base+4)==0x10000&&writes->latest(base)==0x10000&&result.callbacks==2);
    // Owner gating and quantized mode skip actual callbacks.
    writes->clear();registers=initial;memory[0x481a3]=part+1;
    assert(c::process(c::Entry::ordinaryC1C,registers,read,*writes,result)==c::Status::applied&&!result.callbacks&&!writes->size());
    memory[0x481a3]=0;memory[part+0xb1]=0x40000;registers=initial;
    assert(c::process(c::Entry::ordinaryC1C,registers,read,*writes,result)==c::Status::applied&&!result.callbacks&&!writes->size());memory[part+0xb1]=0x10000;
    // Missing real callback code never becomes an identity callback.
    memory.erase(0x71000);registers=initial;result={55};
    assert(c::process(c::Entry::global51A80,registers,read,*writes,result)==c::Status::missingWord&&same(registers,initial)&&!writes->size()&&result.callbacks==55);memory[0x71000]=0x519b2;
    memory[0x71000]=0xdead0;
    assert(c::process(c::Entry::global51A80,registers,read,*writes,result)==c::Status::unsupportedCall&&same(registers,initial)&&!writes->size()&&result.callbacks==55);memory[0x71000]=0x519b2;
    auto full=std::make_unique<c::Journal>();for(unsigned i=0;i<full->capacity()-3;++i)assert(full->stage(0x90000+i,0));const auto before=full->size();
    assert(c::process(c::Entry::global51A80,registers,read,*full,result)==c::Status::capacity&&same(registers,initial)&&full->size()==before&&result.callbacks==55);
    c::ReturnStack stack;stack.size=62;
    assert(c::process(c::Entry::global51A80,registers,read,*writes,result,&stack,0)==c::Status::invalidInput&&same(registers,initial));
    assert(c::process(c::Entry(0),registers,read,*writes,result)==c::Status::invalidInput&&same(registers,initial));
    stack.size=61;registers=initial;
    assert(c::process(c::Entry::global51A80,registers,read,*writes,result,&stack,0x12345)==c::Status::invalidInput&&same(registers,initial)&&!writes->size());
    memory[part+0xb1]=0x40000;
    assert(c::process(c::Entry::global51A80,registers,read,*writes,result,&stack,0x12345)==c::Status::applied&&!result.callbacks);memory[part+0xb1]=0x10000;
    // The physical primary/secondary copy is explicit, including actual AGUs.
    writes->clear();registers=initial;memory[0x481a4]=1;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto copied=c::process(c::Entry::snapshotBFB,registers,read,*writes,result);
    allocation_probe::trackAllocations=false;
    assert(copied==c::Status::applied&&!allocation_probe::allocations&&!result.callbacks&&writes->size()==112&&writes->latest(0x499c1+4)==0x10000&&!memory.count(0x499c1));
    for(unsigned i=0;i<writes->size();++i){const auto e=*writes->at(i);memory[e.address]=e.value;}
    writes->clear();registers=initial;memory[0]=part;memory[0x48295]=126;
    assert(c::process(c::Entry::replayC0E,registers,read,*writes,result)==c::Status::applied&&result.callbacks==2&&writes->latest(0x499c1)==0&&writes->latest(0x499c1+4)==0x20000);
    assert(memory[0x499c1]==0x10000&&memory[0x499c1+4]==0x10000);
    // Suppressed wrappers return before touching unavailable downstream input
    // or admitting their DO loop; a near-full caller stack is valid here.
    writes->clear();registers=initial;stack.size=63;memory.erase(0x481a4);memory[0x48295]=127;
    assert(c::process(c::Entry::replayC0E,registers,read,*writes,result,&stack,0)==c::Status::applied&&!result.callbacks&&!writes->size()&&registers.r[5]==initial.r[5]);
    memory[0x48295]=126;memory[0x481a4]=0;memory.erase(0);registers=initial;
    assert(c::process(c::Entry::replayC0E,registers,read,*writes,result,&stack,0)==c::Status::applied&&!result.callbacks&&!writes->size()&&registers.r[5]==0x499c1);
    registers=initial;memory[0x481a4]=1;result={55};
    assert(c::process(c::Entry::replayC0E,registers,read,*writes,result)==c::Status::missingWord&&same(registers,initial)&&!writes->size()&&result.callbacks==55);
    memory[0x481a4]=0;
    assert(c::process(c::Entry::snapshotBFB,registers,read,*writes,result,&stack,0)==c::Status::applied&&!result.callbacks&&same(registers,initial)==false&&registers.r==initial.r&&registers.b==0);
    std::cout<<"PASS native global/ordinary control scheduler late-read/callback/capacity rollback, pending queue forwarding, real CB4 receiver, owner/mode skips, actual DO/callback stack limits, snapshot publication and gated replay and zero allocation; synthetic contract\n";
}
