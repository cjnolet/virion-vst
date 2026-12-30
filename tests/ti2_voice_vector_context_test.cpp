#include "virion/ti2_voice_vector_context.hpp"
#include <cassert>
#include <iostream>
namespace vv=virion::ti2::voice_vector;
int main() {
    for(unsigned graph=6;graph<=9;++graph)for(unsigned limit=2;limit<=9;++limit) {
        const auto c=vv::prepare(1u<<graph,graph,limit);assert(c);
        vv::Partition p{123};assert(vv::begin(p,*c)==c->frames-1 && p.sourceOffset==0);
        unsigned visits=1;
        while(vv::advance(p,*c))++visits;
        assert(visits==c->additionalPasses+1 && p.sourceOffset+c->frames==(1u<<graph));
        const auto old=p.sourceOffset;assert(!vv::advance(p,*c) && p.sourceOffset==old);
        const auto offset=vv::ringOffset(1535,p);assert(offset && *offset==(1535+old)%1536);
        assert(c->gainShift==c->envelopeShift+2 && c->frames==(1u<<c->gainShift));
    }
    assert(!vv::prepare(64,9,4) && !vv::prepare(512,9,10));
    assert(!vv::prepare(64,6,1));
    vv::Partition malformed{1};const auto c=*vv::prepare(64,6,4);
    assert(!vv::advance(malformed,c) && malformed.sourceOffset==1);
    assert(!vv::ringOffset(1536,{}) && !vv::ringOffset(0,{1536}));
    const auto global=vv::global64();
    assert(global.frames==64 && global.gainShift==6 && global.envelopeShift==4);
    std::cout<<"PASS original graph partition bounds, no host block clock, transactional exhaustion\n";
}
