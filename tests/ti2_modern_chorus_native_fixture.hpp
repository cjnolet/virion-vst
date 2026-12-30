#pragma once
#include "virion/ti2_modern_chorus_runtime.hpp"
#include <cassert>
#include <vector>
namespace modern_chorus_fixture {
namespace c=virion::ti2::modern_chorus;
inline c::Resources controls(){c::Resources r;constexpr std::array<unsigned,5> bodies{{0x5703b,0x56e74,0x56f63,0x56fcf,0x570c4}},counts{{32,55,26,26,148}};for(unsigned j=0;j<5;++j){auto& p=r.programs[j];p.selector=j+2;p.body=bodies[j];p.count=counts[j];for(unsigned i=0;i<p.count;++i)p.nodes[i]={p.body+4+i,0x54dbe,1,{{i,0,0,0,0,0}}};for(unsigned ch=0;ch<2;++ch)p.nodes[ch]={p.body+4+ch,0x5af59,3,{{0x1f04,(0x980000|(p.body+ch)),(0xa80000|(p.body+2+ch)),0,0,0}}};}assert(r.valid());return r;}
inline c::Snapshot snapshot(const c::Program& p){c::Snapshot s;s.recordCount=p.count;s.bufferCount=4;for(unsigned i=0;i<4;++i){s.buffers[i].key=p.body+i;s.buffers[i].base=0x70000+i*128;s.buffers[i].count=128;}for(unsigned i=0;i<p.count;++i){auto& r=s.records[i];r.base=0x72000+i*16;r.continuation=0x1ee4;r.actualContinuation=true;if(i<2){assert(c::initializeRecord(0x5af59,r,{{int(p.nodes[i].args[0]),int(s.buffers[i].base),int(s.buffers[i+2].base),0,0,0}},3));}}if(p.selector==6){s.nestedCount=4;for(unsigned i=0;i<4;++i){s.nested[i].base=0x74000+i*16;s.nested[i].actualContinuation=true;s.nested[i].continuation=0x1ee4;s.nested[i].count=i%2?6:4;}}return s;}
inline c::Context context(std::vector<int>& heap){c::Context x;x.actualY=true;x.actualModifiers=true;x.actualMultirateSaved=true;x.m.fill(0xffffff);x.y[0x16]=1;x.y[0x20]=6;x.y[0x21]=13;x.y[0x22]=64;x.y[0x24]=63;x.y[0x25]=32;x.y[0x26]=31;x.memory={heap.data(),0x70000,heap.size()};x.liveXCount=1;x.liveX[0]={0x1f04,0x400000};return x;}
}
