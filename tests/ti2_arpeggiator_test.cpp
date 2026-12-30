#include "virion/ti2_arpeggiator.hpp"
#include "virion/ti2_canonical_memory.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <memory>
namespace a=virion::ti2::arpeggiator;namespace m=virion::ti2::canonical_memory;
// A synchronous endpoint recorder exercises the consumer transaction contract.
// This is a test double for the downstream note owner, not a synthesizer.
struct Consumer {
 template<class Read> bool operator()(const a::Request& request,const Read& read,a::Journal& writes)const noexcept {
  if(request.entry==a::Endpoint::retireProgram)return request.program==0x1f38;
  const auto get=[&](unsigned at){if(auto v=writes.latest(at))return *v;return read(a::Space::x,at).value_or(-1);};
  const auto count=get(0x72000);if(count<0||count>=128)return false;const unsigned out=0x72001+unsigned(count)*5;
  const a::Word values[]{a::Word(request.entry),request.pitch,request.velocity,get(0x54145),request.control};
  for(unsigned i=0;i<5;++i)if(!writes.stage(out+i,values[i]))return false;
  return writes.stage(0x72000,count+1);
 }
};
static bool equal(const a::Journal& first,const a::Journal& second){
 if(first.size()!=second.size())return false;
 for(std::size_t i=0;i<first.size();++i){const auto x=*first.at(i),y=*second.at(i);if(x.address!=y.address||x.value!=y.value)return false;}return true;
}
int main(){
 auto memory=std::make_unique<m::Owner>();std::vector<m::Seed> seeds;
 const auto seed=[&](m::Area area,unsigned at,a::Word value){seeds.push_back({area,at,value});};
 constexpr unsigned part=0xc40,base=part+0xa1;
 for(unsigned off=0x93;off<=0x130;++off){seed(m::Area::x,part+off,0);seed(m::Area::y,part+off,0);}
 for(unsigned at=0x70000;at<0x70200;++at)seed(m::Area::x,at,0);
 seed(m::Area::x,0,part);seed(m::Area::y,0,part);seed(m::Area::y,0x16,1);seed(m::Area::y,0x17,0x7fffff);
 for(unsigned at:{0x46eaeu,0x46eafu,0x46eb0u,0x46eb1u,0x46eb2u,0x48113u,0x4c000u,0x4c001u,0x53ebau,0x53ebdu,0x54145u,0x54132u,0x54133u,0x54136u,0x1f3au,0x55865u,0x72000u})seed(m::Area::x,at,0);
 for(unsigned at:{0x35u,0x36u,0x37u,0x53eb7u,0x53eb8u,0x53ec0u,0x5586bu})seed(m::Area::y,at,0);
 seed(m::Area::x,part+0x95,0x51608);seed(m::Area::x,part+0x126,0x1f38);
 seed(m::Area::y,part+0x9e,0x70000);seed(m::Area::y,part+0x9c,24*64);seed(m::Area::y,part+0x9f,64*65536);
 seed(m::Area::x,part+0xa0,0x400000);seed(m::Area::y,part+0xa0,0x400000);
 // Synthetic diagnostic pattern in the actual raw format: no private factory
 // data are embedded. Its 12-tick duration and 6-tick gate are exact arithmetic.
 seed(m::Area::x,0x70081,32768);seed(m::Area::x,0x70082,65536);seed(m::Area::x,0x70083,100*65536);seed(m::Area::x,0x70084,-65536);
 assert(memory->prepare(seeds.data(),seeds.size())==m::Status::applied);
 auto writes=std::make_unique<a::Journal>(),saved=std::make_unique<a::Journal>();unsigned blocked=0xffffffffu;
 const auto read=[&](a::Space space,unsigned at)->std::optional<a::Word>{return virion::ti2::wave_cache::key(space,at)==blocked?std::nullopt:memory->read(space,at);};Consumer consume;
 const auto run=[&](a::Operation op,a::Word pitch=0,a::Word velocity=0,a::Word flags=0){writes->clear();assert(a::process(op,{part,part,pitch,velocity},read,consume,*writes,flags)==a::Status::applied);assert(memory->publish(*writes)==m::Status::applied);};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 run(a::Operation::resetKeys);run(a::Operation::compile);
 assert(memory->read(m::Area::x,0x70000)==0x640006&&memory->read(m::Area::x,0x70001)==-6&&memory->read(m::Area::x,0x70002)==-65536);
 run(a::Operation::keyOn,60*65536,100*65536);run(a::Operation::keyOn,64*65536,100*65536);
 run(a::Operation::service);assert(memory->read(m::Area::x,0x72000)==1);
 assert(memory->read(m::Area::x,0x72001)==a::Word(a::Endpoint::noteOn));assert(memory->read(m::Area::x,0x72002)==60*65536);assert(memory->read(m::Area::x,0x72003)==100*65536+6);
 run(a::Operation::keyOff,60*65536);
 for(unsigned tick=1;tick<=12;++tick){assert(memory->write(m::Area::y,0x35,a::Word(tick))==m::Status::applied);run(a::Operation::service);}
 assert(memory->read(m::Area::x,0x72000)==3);assert(memory->read(m::Area::x,0x72006)==a::Word(a::Endpoint::noteOff));assert(memory->read(m::Area::x,0x7200b)==a::Word(a::Endpoint::noteOn));
 assert(memory->read(m::Area::x,0x7200c)==64*65536); // released key is removed before the next sorted choice
 assert(memory->read(m::Area::x,base)==64*65536&&memory->read(m::Area::y,part+0x97)==base+1);
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 // All writes and consumer effects remain provisional until publication.
 writes->clear();assert(writes->stage(0x73000,123));*saved=*writes;blocked=virion::ti2::wave_cache::key(a::Space::y,0x37);
 assert(a::process(a::Operation::service,{part,part},read,consume,*writes)==a::Status::missingWord&&equal(*writes,*saved));blocked=0xffffffffu;
 const auto reject=[](const a::Request&,const auto&,a::Journal& journal)noexcept{assert(journal.stage(0x74000,999));return false;};
 assert(a::process(a::Operation::keyOn,{part,part,67*65536,90*65536},read,reject,*writes)==a::Status::ownerRejected&&equal(*writes,*saved));
 a::Registers output{11,22,33,44};assert(a::process(a::Operation::service,{part,part},[&](a::Space,unsigned)->std::optional<a::Word>{return {};},consume,*writes,0,&output)==a::Status::missingWord&&output.part==11&&equal(*writes,*saved));
 writes->clear();for(unsigned i=0;i<a::Journal::capacity();++i)assert(writes->stage(0x73000,a::Word(i)));*saved=*writes;
 assert(a::process(a::Operation::retrigger,{part,part},read,consume,*writes)==a::Status::capacity&&equal(*writes,*saved));
 // Copying physical state creates an independent continuation; no callback,
 // resource, key-list or pattern pointer is retained by the C++ processor.
 auto copy=std::make_unique<m::Owner>(*memory);assert(copy->read(m::Area::x,base)==memory->read(m::Area::x,base));assert(memory->write(m::Area::x,base,72*65536)==m::Status::applied);assert(copy->read(m::Area::x,base)==64*65536);
 std::cout<<"PASS canonical arp compiler/key/pulse/event publication, retained release compaction, raw velocity/time, missing-memory/consumer/capacity rollback, copy isolation, zero processing allocations\n";
}
