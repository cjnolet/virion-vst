#pragma once
#include "virion/ti2_distortion_classic_controls.hpp"
#include "virion/ti2_main_graph_plan.hpp"

// Synthetic native contract inputs, never an original TI2 resource or fidelity
// fixture. Explicit command-line resources still run the original-data cohorts.
namespace distortion_native_fixture {
namespace c=virion::ti2::distortion_classic_word;
inline c::Resources legacy() {
    c::Resources r;
    for(unsigned row=0;row<4;++row)for(unsigned i=0;i<1026;++i) {
        r.curve[row][i]=(int(i)-512)*4096;r.initialized[row][i]=1;
    }
    r.drive.fill(0x400000);for(auto& row:r.gain)row.fill(0x400000);
    return r;
}
inline c::ControlResources controls() {
    c::ControlResources r;
    for(unsigned i=0;i<129;++i){r.firstOrder.curve[i]=0x400000;r.firstOrder.curve[i+129]=0x200000;}
    r.firstOrder.rateWords={0,1};r.denominator.rateWords={0,1};
    r.denominator.resonance.fill(-0x100000);r.denominator.frequency.fill(0x200000);
    r.exponential.fill(0x400000);r.half=0x400000;r.frequencyBase=0x200000;r.frequencyScale=0x100000;
    r.highcutLow=0x100000;r.highcutHigh=0x600000;r.resonance=0x100000;
    return r;
}
inline virion::ti2::main_graph::Plan plan(unsigned selector) {
    namespace mg=virion::ti2::main_graph;
    mg::Plan result;result.owner=67;result.generation=1;
    for(unsigned i=0;i<7;++i) {
        auto& s=result.selections[i];s.module=mg::Module(i);s.selector=i==2?selector:i==5?1:0;
        auto& p=s.choice;p.wrapper=0x51000+i*16;p.body=i==2?0x56b80:i==4?0x57346:i==5?0x5de2d:0x52000+i*16;
        p.empty=i==0||i==1||i==3||i==6;p.portCount=i==0||i==6?6:i==2?2:4;
        for(unsigned j=0;j<p.portCount;++j)p.ports[j]=(j<2?0x980000u:0xa80000u)|(p.empty||i==4?0:p.body+j);
    }
    return result;
}
}
