#include <virion/ti2_canonical_post_serial_frame.hpp>
#include "allocation_probe.hpp"

#include <cassert>
#include <iostream>
#include <map>
#include <memory>

namespace frame=virion::ti2::canonical_post_serial_frame;
namespace serial=virion::ti2::canonical_serial_sync;
namespace bus=virion::ti2::canonical_bus;

static bool same(const frame::Registers& a,const frame::Registers& b){
    return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&
           a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;
}

int main(){
    using Status=serial::Status;
    const auto y=[](unsigned at){return *bus::key(frame::Space::y,at);};
    std::map<unsigned,int> memory{{y(0x52059),7},{0x1fae,150},{0x1fab,0},
        {0x54a2c,-1},{0x54a2d,-1},{0x54144,-0x10000},
        {y(0x16),1},{y(0x2a),64},{y(0x2b),6}};
    std::optional<unsigned> missing;
    const auto read=[&](frame::Space space,unsigned at)->std::optional<int>{
        const auto key=bus::key(space,at);
        if(!key||key==missing)return {};
        const auto it=memory.find(*key);
        return it==memory.end()?0:it->second;
    };
    auto writes=std::make_unique<frame::Journal>();
    auto output=std::make_unique<frame::Journal>();
    auto session=std::make_unique<serial::Session<frame::Journal>>();
    frame::Registers initial;
    initial.m.fill(0xffffff);
    initial.r[7]=0x4a800;
    auto registers=initial;
    auto returned=initial;
    assert(output->stage(0x77778,42));
    assert(!frame::prepare(*session,returned,read,*output));
    assert(session->begin(0x5206d,registers,*writes,{})==Status::ready);
    assert(session->resume(registers,*writes,read,32)==Status::blocked);
    assert(!frame::prepare(*session,returned,read,*output));
    assert(same(returned,initial)&&output->size()==1&&output->latest(0x77778)==42);
    assert(session->certifyThrough(32)&&session->resume(registers,*writes,read,32)==Status::applied);
    assert(writes->size()==1&&writes->latest(y(0x52059))==6);

    missing=y(0x2b);
    const auto late=frame::prepare(*session,returned,read,*output);
    assert(!late&&late.status==frame::Status::dependencyRejected&&late.endpoint==0x54ae2);
    assert(same(returned,initial)&&output->size()==1&&output->latest(0x77778)==42);
    assert(writes->size()==1&&writes->latest(y(0x52059))==6);
    missing.reset();

    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    const auto ready=frame::prepare(*session,returned,read,*output);
    allocation_probe::trackAllocations=false;
    if(!ready)std::cerr<<"endpoint "<<std::hex<<ready.endpoint<<" status "<<ready.dependencyStatus<<'\n';
    assert(ready&&ready.continuation==0xde0&&!allocation_probe::allocations);
    assert(output->latest(y(0x52059))==6&&output->latest(0x1fae)==86);
    assert(output->latest(y(0x2a))==128&&output->latest(y(0x2b))==7);
    assert(output->at(0)->address==y(0x52059)&&output->at(1)->address==0x1fae);
    assert(memory[y(0x52059)]==7&&memory[0x1fae]==150&&memory[y(0x2a)]==64);

    // Even a successful other P520xx serial entry is not the frame's P5206D.
    memory[0x4806f]=1;
    memory[*bus::key(frame::Space::x,0xfffffd)]=0xb40095-0x1000000;
    writes->clear();
    assert(session->begin(0x52089,registers,*writes,{})==Status::ready);
    assert(session->certifyThrough(32)&&session->resume(registers,*writes,read,32)==Status::applied);
    const auto oldSize=output->size();
    assert(!frame::prepare(*session,returned,read,*output));
    assert(output->size()==oldSize);
    std::cout<<"PASS native post-serial frame exact session admission, ordered stores, rollback and zero allocations\n";
}
