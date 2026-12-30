#include "virion/ti2_part_control_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace p=virion::ti2::part_control;
static auto metadata(){
 using M=virion::ti2_control_receivers::Metadata;
 std::array<std::uint8_t,M::byteSize> bytes{};
 const auto put=[&](unsigned i,unsigned value){for(unsigned j=0;j<4;++j)bytes[4*i+j]=std::uint8_t(value>>(8*j));};
 for(unsigned i=0;i<8;++i)put(i,M::header[i]);
 for(unsigned i=0;i<512;++i){put(8+2*i,0x101);put(9+2*i,1);}
 put(8+2*153,0x51afb);put(9+2*153,0);
 for(auto r:p::receivers)put(8+2*r.ordinal,r.callback);
 return *M::parse(bytes.data(),bytes.size());
}
int main(){
 std::array<std::uint8_t,p::Resources::byteSize> payload{};
 const std::array<unsigned,8> resourceHeader{{0x4f435056,1,33,37,33,4,6,8}};
 for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)payload[4*i+j]=std::uint8_t(resourceHeader[i]>>(8*j));
 assert(p::Resources::parse(payload.data(),payload.size()));
 assert(!p::Resources::parse(payload.data(),payload.size()-1));payload[0]^=1;assert(!p::Resources::parse(payload.data(),payload.size()));
 const auto map=metadata();p::Resources resources;resources.envelope.hasSustainSlope=true;
 resources.envelope.attack.fill(0x400000);resources.envelope.decay.fill(4096);resources.envelope.sustain.fill(0x200000);
 for(auto& bank:resources.ordinary)for(auto& d:bank)d={128,1024};
 p::EnvelopeOwner owner;assert(owner.initialize(resources,0x74040,17,18));
 p::Globals global;global.rate484B5=0x400000;global.shared=resources.shared;
 p::Voices voices;std::array<virion::ti2::source_owner::State,55> state{};
 for(unsigned i=0;i<55;++i){voices.state[i]=&state[i];voices.part[i]=i&1?0x75040:0x74040;state[i].envelopes[0].envelope.stage=0x74002;}
 assert(owner.receive(59,0,map,global,voices)==p::Status::applied&&owner.ordinary()[0][0].coefficient==0x400000);
 global.revision55FE4=0x7ffffe;
 assert(owner.receive(61,0x7f0000,map,global,voices)==p::Status::applied);
 assert(global.revision55FE4==0x7fffff&&global.notification481AA==256);
 for(unsigned i=0;i<55;++i)assert(state[i].envelopes[0].envelope.stage==(i&1?0x74002u:0xb16u));
 assert(owner.receive(62,0x410000,map,global,voices)==p::Status::applied);
 assert(owner.ordinary()[0][2].target==0x7f0000&&global.shared[4].coefficient==-0x1000);
 const auto target=owner.ordinary()[0][2].target;
 assert(owner.receive(62,0x400000,map,global,voices)==p::Status::applied&&owner.ordinary()[0][2].coefficient==0&&owner.ordinary()[0][2].target==target);
 auto part=virion::ti2::source_owner::Part{};part.originalR1=0x74040;assert(owner.bind(part,global));
 for(unsigned b=0;b<4;++b)assert(part.envelopes[b].internal[4].coefficient==global.shared[4].coefficient);
 p::EnvelopeOwner other;assert(other.initialize(resources,0x75040,0,0));
 assert(other.receive(344,0x3f0000,map,global,voices)==p::Status::applied);
 assert(owner.bind(part,global)&&part.envelopes[0].internal[4].target==other.ordinary()[3][1].target);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<512;++i)assert(owner.receive(p::receivers[i%20].ordinal,p::Word((i*65537u)%0x800000),map,global,voices)==p::Status::applied);
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 const auto oldTarget=owner.ordinary()[0][1].target;const auto oldRevision=global.revision55FE4;
 voices.state[0]=nullptr;assert(owner.receive(61,0x10000,map,global,voices)==p::Status::missingVoiceState);
 assert(owner.ordinary()[0][1].target==oldTarget&&global.revision55FE4==oldRevision);voices.state[0]=&state[0];
 const auto before=owner.ordinary()[0][0].coefficient;
 assert(owner.receive(59,-1,map,global,voices)==p::Status::invalidInput&&owner.ordinary()[0][0].coefficient==before);
 assert(owner.receive(5,0,map,global,voices)==p::Status::unsupportedReceiver);
 p::Expanded original;for(unsigned i=0;i<59;++i)original.at(i)=int(i)-29;
 p::ExpandedPool pool;assert(pool.initialize(original));
 for(unsigned i=0;i<55;++i){assert(p::ExpandedPool::fromAddress(p::ExpandedPool::address(i))==i);assert(pool.slot(i).at(0x32)==int(0x50+i*0x32));}
 pool.slot(3).readX(0x12)=123456;assert(pool.slot(3).readY(0x12)==123456);
 assert(!p::ExpandedPool::fromAddress(0x45c81));
 std::array<p::Word,100> packed{};for(unsigned i=0;i<100;++i)packed[i]=int(i)-50;
 auto working=p::unpackPhysical(packed);assert(working&&working->x[4]==packed[8]&&working->y[4]==packed[9]);
 assert(p::packPhysical(*working)==packed);packed[99]=8388608;assert(!p::unpackPhysical(packed));
 p::PartSnapshot snapshot;snapshot.originalR1=0x74040;
 assert(p::publishEnvelopes(owner,snapshot));auto source=p::sourcePart(snapshot,global.shared);assert(source&&source->envelopes[0].ordinary[0].coefficient==before);
 snapshot.x[0x40+0x14]=11;snapshot.y[0x40+0x14]=22;pool.slot(3).at(0x13)=33;pool.slot(3).at(0x14)=44;
 auto filter=p::filterInputs(snapshot,pool.slot(3),{});assert(filter&&filter->partX14==11&&filter->ownerY14==22&&filter->scale13==33&&filter->offset13==44);
 std::cout<<"PASS actual envelope receivers/shared DSP descriptors/sustain scan, part/expanded distinction, external aliases and physical packing; no allocation\n";
}
