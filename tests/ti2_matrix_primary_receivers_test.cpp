#include "virion/ti2_matrix_primary_receivers.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace mp=virion::ti2::matrix_primary;
namespace mw=virion::ti2::matrix_words;
namespace pr=virion::ti2::primary_receivers;
namespace pc=virion::ti2::part_control;
static virion::ti2_control_receivers::Metadata metadata(bool mismatch=false) {
    using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize> b{};
    const auto put=[&](unsigned index,unsigned value){for(unsigned i=0;i<4;++i)b[4*index+i]=std::uint8_t(value>>(8*i));};
    for(unsigned i=0;i<8;++i)put(i,M::header[i]);
    for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);
    for(auto r:pr::receivers)put(8+2*r.ordinal,r.callback);
    if(mismatch)put(8+2*17,0x4fc53);
    const auto m=M::parse(b.data(),b.size());assert(m);return *m;
}
static mw::Resources sources() {
    mw::Resources r;for(auto& s:r.sources)s={0x481c0,0x51dc0,false};
    r.sources[19]={0x481c2,0x51e0a,true};assert(r.valid());return r;
}
static pc::PartSnapshot part(const virion::ti2_control_receivers::Metadata& meta) {
    pc::PartSnapshot p;p.originalR1=0x72040;p.x[0x40-1]=0x400000;p.x[0x40+0xb2]=1;p.x[0x40+0xb4]=0x51e0a;
    for(unsigned i=0;i<20;++i) {
        p.y[0x40+0xc1+i]=int(3*i);p.x[0x40+0xd5+3*i]=0x481c0;
        virion::ti2::MatrixTarget value(0x400000);p.x[0x40+0xd6+3*i]=value.high();p.x[0x40+0xd7+3*i]=mw::wrap(int(value.low()));
    }
    p.x[0x40+0xd5]=int(meta.binding(17)->descriptor);
    p.x[0x40+0xd8]=int(meta.binding(33)->descriptor);
    return p;
}
static bool same(const mw::Globals& a,const mw::Globals& b) {
    return a.notificationMarks==b.notificationMarks&&a.revision55FE4==b.revision55FE4&&a.activeSource481A9==b.activeSource481A9&&a.oldSourceXB4F==b.oldSourceXB4F&&a.inputX5==b.inputX5&&a.maskedY5==b.maskedY5&&a.savedPartX4==b.savedPartX4&&a.savedPartY4==b.savedPartY4;
}
static bool same(const mp::Physical& a,const mp::Physical& b) {
    if(a.count!=b.count||a.interpolationY4847A!=b.interpolationY4847A)return false;
    for(unsigned i=0;i<55;++i)if(a.rows[i].x!=b.rows[i].x||a.rows[i].y!=b.rows[i].y)return false;
    return true;
}
int main() {
    auto meta=metadata();pr::Resources resource;
    for(unsigned i=0;i<resource.fine.size();++i)resource.fine[i]=int(i)*65536;
    resource.mixX[0]=resource.mixY[0]=0x400000;
    mp::Physical physical;physical.count=3;
    for(unsigned i=0;i<3;++i){physical.rows[i].x[0x2c]=i==2?0x75040:0x72040;physical.rows[i].y[0x23]=i?-123:123;}
    mp::Receiver receiver;assert(receiver.initialize(resource,meta,physical));
    auto p=part(meta);pc::Expanded ex;mw::Globals g;mw::SourceWords current{};
    auto copy=receiver;const auto original=receiver.physical();
    assert(copy({meta.binding(33)->descriptor,0x400000,0},p,ex,g,current));
    assert(copy.physical().rows[0].y[0x23]==1&&copy.physical().rows[1].y[0x23]==-1&&copy.physical().rows[2].y[0x23]==-123);
    assert(same(receiver.physical(),original));
    assert(g.revision55FE4==0x201);
    auto invalid=physical;invalid.rows.back().x.back()=8388608;
    assert(!receiver.initialize(resource,meta,invalid)&&same(receiver.physical(),original));
    mp::Receiver mismatch;assert(mismatch.initialize(resource,metadata(true),physical));
    const auto before=p;assert(!mismatch({meta.binding(17)->descriptor,0x400000,0},p,ex,g,current));
    assert(p.x==before.x&&p.y==before.y&&same(mismatch.physical(),physical));
    p=part(meta);auto r=sources();mw::Inputs in;current[0]=0x500123;
    p.x[0x40+0xdb]=int(meta.binding(91)->descriptor); // Late unsupported receiver.
    const auto savedPart=p;const auto savedEx=ex;const auto savedG=g;const auto savedCurrent=current;
    assert(mw::service(p,ex,g,current,in,r,receiver)==mw::Status::unsupportedReceiver);
    assert(p.x==savedPart.x&&p.y==savedPart.y&&ex.cells==savedEx.cells&&same(g,savedG)&&current==savedCurrent&&same(receiver.physical(),physical));
    p.x[0x40+0xdb]=0x481c0;
    assert(mw::service(p,ex,g,current,in,r,receiver)==mw::Status::applied);
    assert(p.readX(1)==0x408100&&receiver.physical().rows[0].y[0x23]==1&&receiver.physical().rows[1].y[0x23]==-1);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<4096;++i){current[0]=int(i*123);assert(mw::service(p,ex,g,current,in,r,receiver)==mw::Status::applied);}
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    // Source-owner matrix processing preserves the receiver's physical mix
    // history; its envelope/LFO state occupies distinct canonical cells.
    p=part(meta);for(unsigned lane=0;lane<3;++lane)p.x[unsigned(-0x26+int(lane)*8+0x40)]=0x4f51a;
    std::array<virion::ti2::amp_envelope::Descriptor,8> shared{};
    auto sourcePart=pc::sourcePart(p,shared);assert(sourcePart);
    virion::ti2::source_owner::State state;
    assert(virion::ti2::source_owner::initializeEnvelopes(state,*sourcePart,0));
    virion::ti2::lfo_words::Resources lfo;
    assert(receiver.initialize(resource,meta,physical));
    assert(virion::ti2::source_owner::serviceMatrix(state,*sourcePart,2,lfo,p,ex,g,in,r,receiver));
    assert(p.readX(1)==0x408100&&receiver.physical().rows[0].y[0x23]==1&&receiver.physical().rows[1].y[0x23]==-1);
    std::cout<<"PASS actual primary destination policy, value-owned physical state, metadata guards, late rollback, source-owner integration and zero allocations\n";
}
