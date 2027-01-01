#include <virion/ti2_canonical_pre_serial_frame.hpp>
#include "allocation_probe.hpp"

#include <cassert>
#include <iostream>
#include <map>
#include <memory>

namespace frame=virion::ti2::canonical_pre_serial_frame;
namespace v=virion::ti2;

struct RejectNotes {
    template<class Read,class Writes>v::canonical_arpeggiator::Status
    operator()(unsigned,frame::Registers&,const Read&,Writes&)noexcept {
        return v::canonical_arpeggiator::Status::unsupportedCall;
    }
};
struct RejectReset {
    unsigned attempted=0;
    template<class Read,class Writes>v::canonical_global_reset::Status
    operator()(unsigned,frame::Registers&,const Read&,Writes&)noexcept {
        ++attempted;
        return v::canonical_global_reset::Status::unsupportedCall;
    }
};

static bool same(const frame::Registers& a,const frame::Registers& b){
    return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&
           a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;
}

int main(){
    std::map<unsigned,int> memory;
    const auto keyY=[](unsigned at){return *v::canonical_bus::key(frame::Space::y,at);};
    const auto x=[&](unsigned at,int value){memory[at]=value;};
    const auto y=[&](unsigned at,int value){memory[keyY(at)]=value;};
    std::optional<unsigned> missing;
    const auto read=[&](frame::Space space,unsigned at)->std::optional<int>{
        const auto key=v::canonical_bus::key(space,at);
        if(!key||key==missing)return {};
        const auto it=memory.find(*key);
        return it==memory.end()?0:it->second;
    };
    const auto program=[](unsigned)->std::optional<int>{return {};};
    x(0x5f54d,0xc);x(0x5f22f,0x500);x(0x48572,0x140000);
    x(0x5586b,0x300);x(0x5413b,0x800);x(0x5595e,0x101);x(0x482c2,0x101);
    y(0x53ecc,0x101);y(0x53eb2,1);y(0x16,1);y(0x2a,0x200);y(0x4a,1);y(0x4b,3);
    x(0x55248,64);y(0x46dca,123);y(0x46d77,-456);y(0x48468,0x72040);
    x(0x4c000,123);x(0x4c001,-321);y(0xb11,0x4f154);y(0xb10,-1);

    frame::Registers initial;
    initial.m.fill(0xffffff);
    frame::ReturnStack frameCaller;
    frameCaller.size=2;
    frameCaller.top[0]=0x1ef2;
    frameCaller.top[1]=0x72000;
    frame::Registers registers=initial;
    auto writes=std::make_unique<frame::Journal>();
    v::canonical_global_frame::Dependencies<v::canonical_global_programs::Reject,RejectNotes,RejectReset> calls{};
    assert(writes->stage(keyY(0x4a),-8));
    assert(writes->stage(keyY(0x4b),3));
    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    const auto ready=frame::prepare(registers,read,program,*writes,calls,frameCaller,0x12345);
    allocation_probe::trackAllocations=false;
    if(!ready)std::cerr<<"endpoint "<<std::hex<<ready.endpoint<<" status "<<ready.dependencyStatus<<'\n';
    assert(ready&&ready.continuation==0x5633f&&!allocation_probe::allocations);
    assert(ready.serialCallerStack.size==3&&ready.serialCallerStack.top[0]==0x5384d&&
           ready.serialCallerStack.top[1]==0x1ef2&&ready.serialCallerStack.top[2]==0x72000);
    assert(writes->latest(keyY(0x4a))==-5&&writes->latest(keyY(0x4b))==-4);
    assert(writes->latest(0x5f22f)==0x29f&&writes->latest(keyY(0x4856b))==4);
    assert(memory[keyY(0x4a)]==1&&memory[0x5f22f]==0x500);
    const auto stores=writes->size()-2;
    writes->clear();
    registers=initial;

    assert(writes->stage(9,7));
    missing=keyY(0xb11);
    const auto late=frame::prepare(registers,read,program,*writes,calls,frameCaller,0x12345);
    assert(!late&&late.status==frame::Status::globalFrameRejected&&late.endpoint==0x25d);
    assert(writes->size()==1&&!writes->latest(keyY(0x4a))&&same(registers,initial)&&!calls.reset.attempted);
    missing.reset();

    x(0x484a0,-2);
    const auto callback=frame::prepare(registers,read,program,*writes,calls,frameCaller,0x12345);
    assert(!callback&&callback.endpoint==0x52f9d&&writes->size()==1&&same(registers,initial)&&!calls.reset.attempted);
    x(0x484a0,0);

    x(0x482c2,0x77777);
    const auto early=frame::prepare(registers,read,program,*writes,calls,frameCaller,0x12345);
    assert(!early&&early.status==frame::Status::sourceClockRejected&&early.endpoint==0xd8f);
    assert(writes->size()==1&&!writes->latest(keyY(0x4a))&&same(registers,initial));
    x(0x482c2,0x101);

    while(writes->size()<writes->capacity()-stores+1)assert(writes->stage(9,7));
    const auto retained=writes->size();
    const auto full=frame::prepare(registers,read,program,*writes,calls,frameCaller,0x12345);
    assert(!full&&full.status==frame::Status::globalFrameRejected&&writes->size()==retained&&same(registers,initial));
    writes->clear();
    frameCaller.size=62;
    const auto stackFull=frame::prepare(registers,read,program,*writes,calls,frameCaller,0x12345);
    assert(!stackFull&&stackFull.status==frame::Status::invalidContext&&!writes->size()&&same(registers,initial));
    std::cout<<"PASS native joined pre-serial frame, actual caller stack, retained writes, rollback and zero allocations\n";
}
