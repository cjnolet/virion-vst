#pragma once
#include "virion/ti2_filterbank_comb_memory.hpp"
#include <cassert>
#include <vector>
namespace comb_memory_fixture {
namespace r=virion::ti2_filterbank::comb;namespace c=r::canonical;
struct Fixture {
 r::Resources resource;c::Snapshot snapshot;c::Context context;c::Audio input{};
 std::vector<int> heap=std::vector<int>(0xc0000-0x6f8bd);
 Fixture(){
  resource.exponential.fill(4194304);resource.constants={-1000000,4000000,3000,7000000,32768};resource.mix={0,8388607,6000000};resource.rateWords={0,1};
  for(unsigned i=0;i<heap.size();++i)heap[i]=int((i*7919u)&0xffffffu)-8388608;
  context.memory={heap.data(),0x6f8bd,heap.size()};context.actualY=context.actualGeometry=true;
  context.y[0x16]=1;context.y[0x17]=0x7fffff;context.y[0x20]=6;context.y[0x21]=13;context.y[0x22]=64;context.y[0x24]=63;context.y[0x25]=32;context.y[0x26]=31;context.y[0x2d]=6;context.y[0x2e]=64;context.y[0x2f]=6;context.y[0x45]=1849688;context.y[0x49]=3;
  for(unsigned e=0;e<8;++e){const unsigned shift=std::max(1u,e),frames=1u<<shift;context.geometry[e]={int(shift),int(shift+7),int(frames),int(frames*128),int(frames-1),int(frames/2),int(frames/2-1)};}
  const auto live=[&](unsigned at,int value){context.liveX[context.liveXCount++]={at,value};};
  live(0xe,0);live(0x1f48,0);live(0x56699,0x300000);live(0x5669a,0x400000);live(0x5669b,0x400000);live(0x5669e,0x200000);
  for(unsigned i=0;i<12;++i)live(0x60000+16*i,0);
  constexpr std::array<unsigned,7> keys{{0x578d6,0x578d7,0x578d8,0x578d9,0x57929,0x57932,0x5790a}};
  for(unsigned i=0;i<7;++i){auto& b=snapshot.buffers[i];b.key=keys[i];b.base=0x7200+0x200*i;b.count=136;for(unsigned j=0;j<b.count;++j)b.words[j]=int(j)*37+int(i);}
  unsigned cursor=0x68000,index=0;
  const auto record=[&](std::initializer_list<int> words){auto& v=snapshot.records[index];v.base=cursor;v.count=unsigned(words.size());unsigned i=0;for(auto w:words)v.words[i++]=w;v.continuation=index+1<c::nodes?int(c::Graph::entry(c::descriptors[index+1])):0x71000;cursor+=v.count+1;++index;};
  record({0x5669a,0x578ca,0x60000});record({0x578cb,0x60000,0x60000});record({0x5669b,0x578ce,0x1f03,0x60010});record({0x60010,0x60000,0x60020});record({0x60010,0x60000,0x60030});
  record({0x60020,0x60040});record({0x60030,0x60050});record({0x5669e,0x578cd,0x60060});record({0x578cc,0x60070});record({0x78000,0x60070,0x60080});record({0x78010,0x60070,0x60090});record({0x7fffff});record({0x60040,0,0,0});record({});
  record({0x60080,0x60040,0,0x7a00,0});record({0x60060,0x7a00,0x7200,0x7e00,-8388608});record({0x60080,0x7e00});record({0x60090,0x60050,0,0x7c00,0});record({0x60060,0x7c00,0x7400,0x7e00,-8388608});record({0x60090,0x7e00});record({});
  record({0x56699,0x1f04,0x1f0d,0x600a0});record({0x56699,0x1f03,0x1f0d,0x600b0});record({0x600b0,0x7a00,0x7a00,-8388608});record({0x600a0,0x7200,0x7a00,0x7600,-8388608});record({0x600b0,0x7c00,0x7c00,-8388608});record({0x600a0,0x7400,0x7c00,0x7800,-8388608});assert(index==c::nodes);
  for(unsigned ch=0;ch<2;++ch){const unsigned descriptor=0x78000+16*ch,first=0x80000+ch*0x10000;const std::array<int,8> values{{int(first+31),8191,int(first),8192,0,0,0,0}};for(unsigned i=0;i<8;++i)context.memory.at(descriptor+i)=values[i];}
  for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<128;++i)input[ch][i]=int(i)*1777-int(ch)*721-100000;
 }
};
} // namespace comb_memory_fixture
