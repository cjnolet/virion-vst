#include "virion/ti2_canonical_memory.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace m=virion::ti2::canonical_memory;
int main(){
    m::Owner owner;assert(!owner.prepared()&&!owner.read(m::Area::x,0));
    const m::Seed seeds[]={{m::Area::x,0,7},{m::Area::y,0,-8},{m::Area::p,0,9},
        {m::Area::p,0x20000,10},{m::Area::y,0x20000,0},{m::Area::x,0xbffff,-8388608}};
    assert(owner.prepare(seeds,6)==m::Status::applied);
    assert(owner.read(m::Area::x,0)==7&&owner.read(m::Area::y,0)==-8&&owner.read(m::Area::p,0)==9);
    for(auto area:{m::Area::x,m::Area::y,m::Area::p}){
        assert(owner.read(area,0x20000)==0&&owner.read(area,0xbffff)==-8388608);
        assert(!owner.read(area,1)&&!owner.read(area,0xc0000));
    }
    assert(!owner.read(m::Area(3),0)&&!owner.readKey(0x1020000));
    const m::Seed bad{m::Area::x,0,8388608};
    assert(owner.prepare(&bad,1)==m::Status::invalidWord&&owner.read(m::Area::x,0)==7);
    assert(owner.prepare(nullptr,1)==m::Status::invalidAddress&&owner.read(m::Area::x,0)==7);
    auto copy=owner;assert(copy.write(m::Area::p,0x20000,123)==m::Status::applied);
    assert(copy.read(m::Area::x,0x20000)==123&&owner.read(m::Area::x,0x20000)==0);
    dsp_lab::runtime::FixedWriteJournal<m::Word,unsigned,8> journal;
    assert(journal.stage(0x20000,11)&&journal.stage(0x1000000,12)&&journal.stage(0x20000,-13));
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto applied=owner.publish(journal);
    const auto written=owner.write(m::Area::p,0x1ffff,8388607);
    allocation_probe::trackAllocations=false;
    assert(!allocation_probe::allocations&&applied==m::Status::applied&&written==m::Status::applied);
    assert(owner.read(m::Area::p,0x20000)==-13&&owner.read(m::Area::y,0)==12&&owner.read(m::Area::x,0)==7);
    assert(owner.read(m::Area::p,0x1ffff)==8388607&&!owner.read(m::Area::x,0x1ffff));
    journal.clear();assert(journal.stage(0,88)&&journal.stage(0x1020000,99));
    assert(owner.publish(journal)==m::Status::invalidAddress&&owner.read(m::Area::x,0)==7);
    journal.clear();assert(journal.stage(0,88)&&journal.stage(1,8388608));
    assert(owner.publish(journal)==m::Status::invalidWord&&owner.read(m::Area::x,0)==7&&!owner.read(m::Area::x,1));
    copy=owner;copy.clear();assert(copy.prepared()&&!copy.read(m::Area::x,0)&&owner.read(m::Area::x,0)==7);
    std::cout<<"PASS TI2 canonical bank aliases, explicit initialization, independent copies, atomic ordered journal publication and zero processing allocations\n";
}
