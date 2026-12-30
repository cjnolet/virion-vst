#pragma once
#include "virion/ti2_work_retirement.hpp"
namespace retirement_test {
namespace r=virion::ti2::work_retirement;
using Owner=r::Owner<4,2,1,4>;
inline Owner::State fixture() {
    Owner::State s;s.y16=1;s.y17=0x7fffff;s.random4A=123;s.random4B=-456;
    s.selected54132=s.loaded54133=0x74000;
    auto& p=s.programs[0];p.identity=0x74000;
    p.x[2]=0x100000;p.x[4]=4;p.x[5]=4;p.x[6]=3;p.x[7]=99;
    p.x[0xb]=0x70000;p.x[0xc]=0x70080;p.x[0xe]=p.x[0xf]=0x700c0;
    p.x[0x23]=0x80000;p.x[0x3e]=0x30000;p.x[0x1a]=1500;
    s.parts[0]={0x30000,0x74000,0x40000,-123};
    s.count5412E=4;s.pending54141=1;s.head54134=0x70000;s.mode5413C=0x123;
    s.scan={virion::ti2::voice_work::PhysicalPool::address(3),4};
    constexpr unsigned previous[3]={1,2,0},next[3]={2,0,1};
    for(unsigned i=0;i<4;++i) {
        auto& e=s.works[i];e.identity=0x70000+64*i;e.generation=10+i;e.occupied=true;
        e.saved=virion::ti2::voice_work::activate(0x74000,0,0,0x7fffff,0);
        e.saved.at(0x1f78)=i?r::pointer(e.identity-64):0;
        e.saved.at(0x1f79)=i<3?r::pointer(e.identity+64):0;
        e.saved.at(0x1f7c)=e.saved.at(0x1f78);e.saved.at(0x1f7d)=e.saved.at(0x1f79);
        if(i<3) {e.saved.at(0x1f7a)=0x70000+64*previous[i];e.saved.at(0x1f7b)=0x70000+64*next[i];e.saved.at(0x1f7f)=0x40000;}
        else {e.saved.at(0x1f7a)=e.saved.at(0x1f7b)=0;e.saved.at(0x1f7f)=0x70000;e.saved.at(0x1f89)=0x20000;}
        e.saved.at(0x1f8b)=virion::ti2::voice_work::PhysicalPool::address(i);
        s.physical.voices[i].part=0x30000;s.physical.voices[i].state=0x10000;
    }
    return s;
}
}
