#include <virion/ti2_canonical_post_cache_frame.hpp>
#include "allocation_probe.hpp"

#include <cassert>
#include <iostream>
#include <memory>

namespace frame=virion::ti2::canonical_post_cache_frame;
namespace cache=virion::ti2::canonical_cache_service;
namespace supervisor=virion::ti2::canonical_program_supervisor;

int main(){
    cache::Cursor cursor;
    cursor.registers.m.fill(0xffffff);
    cursor.registers.r[7]=0x4a800;
    frame::Registers registers;
    const frame::ReturnStack stack;
    auto writes=std::make_unique<frame::Journal>();
    supervisor::Reject dependencies;
    bool missingTail=false;
    const auto read=[&](frame::Space space,unsigned at)->std::optional<int>{
        if(space!=frame::Space::x)return {};
        if(at==0x55248)return 0x400000;
        if(at==0x5cc3e)return 0x71000;
        if(at==0x545fb&&!missingTail)return -1;
        return {};
    };
    assert(writes->stage(0x72000,17));
    assert(!frame::prepare(cursor,registers,read,*writes,dependencies,stack,0x103));
    cursor.phase=cache::Phase::done;
    assert(!frame::prepare(cursor,registers,read,*writes,dependencies,stack,0x103));
    assert(writes->size()==1&&registers.r[7]==0);
    cursor.completion=cache::Completion::idle;
    missingTail=true;
    const auto failed=frame::prepare(cursor,registers,read,*writes,dependencies,stack,0x103);
    assert(!failed&&failed.status==frame::Status::retainedRejected&&failed.endpoint==0x545fe);
    assert(writes->size()==1&&writes->latest(0x72000)==17&&registers.r[7]==0);
    const auto split=frame::prepareRetained(cursor,registers,read,*writes);
    assert(split&&split.continuation==0x545fe&&registers.r[1]==0x71000
           &&registers.r[7]==0x4a800&&writes->size()==1&&!writes->latest(0x545fc));
    missingTail=false;

    for(const auto reason:{cache::Completion::idle,cache::Completion::budget,cache::Completion::allocationFailure}){
        cursor.completion=reason;
        allocation_probe::allocations=0;
        allocation_probe::trackAllocations=true;
        const auto ready=frame::prepare(cursor,registers,read,*writes,dependencies,stack,0x103);
        allocation_probe::trackAllocations=false;
        if(!ready)std::cerr<<"endpoint "<<std::hex<<ready.endpoint<<" status "<<ready.dependencyStatus<<'\n';
        assert(ready&&ready.continuation==0x5385f&&!allocation_probe::allocations);
        assert(registers.r[1]==0x71000&&registers.r[7]==0x4a800);
        assert(writes->latest(0x545fc)==0&&writes->latest(0x72000)==17);
    }
    std::cout<<"PASS post-cache completion admission, retained rollback and zero allocations\n";
}
