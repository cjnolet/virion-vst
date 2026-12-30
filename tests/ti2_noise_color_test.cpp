#include "virion/ti2_shared_noise_owner.hpp"
#include "virion/ti2_noise_control_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace ns=virion::ti2::shared_noise;namespace nc=virion::ti2::noise_color;
namespace receiver=virion::ti2::noise_control;
static nc::Resources resources() {
 nc::Resources r;r.shape.fill(0x200000);
 for(unsigned i=0;i<32;++i){r.curve[2*i]=0x300000+int(i)*128;r.curve[2*i+1]=0x10000+int(i)*32;}
 for(unsigned i=0;i<33;++i)r.volume.sustain[i]=int(i)*0x20000;
 return r;
}
static auto metadata() {
 namespace c=virion::ti2_control_receivers;
 std::array<std::uint8_t,c::Metadata::byteSize> payload{};
 const auto put=[&](unsigned at,unsigned v){for(unsigned i=0;i<4;++i)payload[at+i]=std::uint8_t(v>>(8*i));};
 for(unsigned i=0;i<8;++i)put(4*i,c::Metadata::header[i]);
 for(unsigned i=0;i<c::count;++i)put(32+8*i,i==153?0x51afb:i==37?0x4fe8d:i==39?0x4fe92:0x101);
 return *c::Metadata::parse(payload.data(),payload.size());
}
int main() {
 const auto r=resources();assert(r.valid());
 assert(!nc::Resources::parse(nullptr,0));
 std::array<std::uint8_t,nc::Resources::byteSize+1> payload{};
 const std::array<unsigned,8> header{{0x53494f4e,1,5,64,33,0x46ac4,0x46cc1,0x46d05}};
 for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)payload[4*i+j]=std::uint8_t(header[i]>>(8*j));
 unsigned offset=32;const auto put=[&](int v){for(unsigned i=0;i<3;++i)payload[offset++]=std::uint8_t(unsigned(v)>>(8*i));};
 for(auto v:r.shape)put(v);for(auto v:r.curve)put(v);for(auto v:r.volume.sustain)put(v);
 assert(nc::Resources::parse(payload.data(),payload.size()-1));
 assert(!nc::Resources::parse(payload.data(),payload.size())&&!nc::Resources::parse(payload.data(),payload.size()-2));
 payload[0]^=1;assert(!nc::Resources::parse(payload.data(),payload.size()-1));
 const auto low=nc::produce(r,0x400000,0),high=nc::produce(r,0x400001,0);
 assert(low&&!low->highpass&&high&&high->highpass);
 assert(!nc::produce(r,-1,0)&&!nc::produce(r,8388608,0)&&!nc::produce(r,1,8388608));
 ns::Buffer input{},seed{};for(unsigned i=0;i<512;++i){input[i]=int(i)*193-40000;seed[i]=int(i)*7919-1000000;}
 const auto original=input;
 auto a=input,b=input;nc::rt::FixedFirstOrder24Q22State first{123,-700000},second{123,500000};
 assert(nc::filter(a.data(),512,*low,first)&&nc::filter(b.data(),512,*low,second)&&a==b);
 a=input;b=input;first={123,-700000};second={123,500000};
 assert(nc::filter(a.data(),512,*high,first)&&nc::filter(b.data(),512,*high,second)&&a!=b);
 auto malformed=*high;malformed.feed=-8388608;const auto saved=a;const auto old=first;
 assert(!nc::filter(a.data(),512,malformed,first)&&a==saved&&first.previousOutput==old.previousOutput);
 ns::Owner owner;assert(owner.initialize(seed,17));ns::Owner::rt_history history{1,2};nc::Scratch scratch{0x741a9,-3,11};
 std::array<int,4> firstFour;std::copy_n(owner.cells().begin(),4,firstFour.begin());
 const auto expectedSeed=virion::ti2::source_owner::randomizeFilterSeed(firstFour);
 const auto originalNoise=owner.cells();const auto generatedSeed=owner.randomizeFilterSeed();
 assert(expectedSeed&&generatedSeed&&*expectedSeed==*generatedSeed&&owner.output46AC3()==*generatedSeed);
 for(unsigned i=0;i<512;++i)assert(owner.cells()[i]==(i<4?firstFour[i]:originalNoise[i]));
 const auto before=owner.cells();auto x=input,y=input;
 assert(owner.mix(r,512,0,0,0,0,0,history,x,y,scratch)&&x==original&&y==original&&owner.cells()==before&&scratch.halfFrames4856E==11);
 // Noise-FM consumes the existing bank and preserves its filter history.
 assert(owner.mix(r,512,0x100000,0,0,0x50201,0x6bc,history,x,y,scratch));
 assert(owner.cells()==before&&x==original&&y!=original&&history.previousInput==1&&history.previousOutput==2&&scratch.halfFrames4856E==11&&scratch.interpolationY4847A==-3);
 // Split generation uses the shared destination; primary X remains untouched.
 y=input;assert(owner.mix(r,512,0x100000,0x300000,0,0x50201,0x685,history,x,y,scratch));
 assert(x==original&&owner.cells()!=before&&y!=original&&scratch.halfFrames4856E==11&&scratch.interpolationY4847A==0x741a9);
 const auto savedOwner=owner.cells();const auto savedX=x;const auto savedY=y;const auto savedHistory=history;const auto savedScratch=scratch;
 auto bad=r;bad.shape[0]=8388608;
 assert(!owner.mix(bad,512,1,0x300000,0,0xa92,0x685,history,x,y,scratch));
 assert(owner.cells()==savedOwner&&x==savedX&&y==savedY&&history.previousOutput==savedHistory.previousOutput&&scratch.interpolationY4847A==savedScratch.interpolationY4847A);
 y[511]=8388608;const auto badY=y;
 assert(!owner.mix(r,512,1,0x500000,0,0xa92,0x685,history,x,y,scratch)&&y==badY&&owner.cells()==savedOwner);
 y=input;scratch.partTargetR4=0x1000000;
 assert(!owner.generateShared(r,512,0,0,history,scratch)&&owner.cells()==savedOwner);
 scratch=savedScratch;receiver::Owner control;const auto map=metadata();virion::ti2::part_control::PartSnapshot part;part.originalR1=0x74040;receiver::Globals global{-5};
 assert(control.receive(37,1,map,part,global)==receiver::Status::uninitialized);
 assert(control.initialize(r));const auto oldPart=part;
 assert(control.receive(39,0x7fffff,map,part,global)==receiver::Status::applied&&part.y[0x53]==0x7fffff&&part.x==oldPart.x&&global.interpolationY4847A==-5);
 assert(control.receive(37,0x7fffff,map,part,global)==receiver::Status::applied&&part.x[0x53]>0&&global.interpolationY4847A==0x741a9);
 const auto qpart=part;const auto qglobal=global;
 assert(control.receive(37,8388608,map,part,global)==receiver::Status::invalidInput&&part.x==qpart.x&&part.y==qpart.y&&global.interpolationY4847A==qglobal.interpolationY4847A);
 x=input;y=input;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<2048;++i) {
  const unsigned frames=64u<<(i%4);const int color=i%3?int((i*7919)%0x800000):0x400000;
  assert(owner.mix(r,frames,0x80000,color,i%2?65536:-65536,i%3?0xa92:0x50201,i%5?0x685:0x6bc,history,x,y,scratch));
  assert(control.receive(i%2?37:39,int((i*15347)%0x800000),map,part,global)==receiver::Status::applied);
 }
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS colored-noise resources, original midpoint/LP-history law, shared/Split/6BC ownership, canonical receivers, atomicity and zero allocations\n";
}
