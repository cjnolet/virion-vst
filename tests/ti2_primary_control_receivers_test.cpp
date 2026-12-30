#include "virion/ti2_primary_control_receivers.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace pr=virion::ti2::primary_receivers;namespace pc=virion::ti2::part_control;
static virion::ti2_control_receivers::Metadata metadata(bool mismatch=false) {
 using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize> b{};
 const auto put=[&](unsigned index,unsigned value){for(unsigned i=0;i<4;++i)b[4*index+i]=std::uint8_t(value>>(8*i));};
 for(unsigned i=0;i<8;++i)put(i,M::header[i]);
 for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);
 for(auto r:pr::receivers)put(8+2*r.ordinal,r.callback);
 if(mismatch)put(8+2*17,0x4fc53);
 const auto m=M::parse(b.data(),b.size());assert(m);return *m;
}
int main() {
 auto m=metadata();pr::Resources r;
 for(unsigned i=0;i<r.waves.size();++i)r.waves[i]={pr::Word(i*16),pr::Word(i+1)};
 for(unsigned i=0;i<r.fine.size();++i)r.fine[i]=pr::Word(i*0x10000);
 r.mixX[0]=r.mixY[0]=0x400000;assert(r.valid());
 std::array<std::uint8_t,pr::Resources::byteSize> bytes{};
 constexpr std::array<unsigned,8> head{{0x52504356,1,65,13,9,33,3,0}};
 for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)bytes[4*i+j]=std::uint8_t(head[i]>>(8*j));
 assert(pr::Resources::parse(bytes.data(),bytes.size()));assert(!pr::Resources::parse(bytes.data(),bytes.size()-1));bytes[0]^=1;assert(!pr::Resources::parse(bytes.data(),bytes.size()));
 pr::Owner o;pc::PartSnapshot part;part.originalR1=0x74040;pr::Globals g;g.physicalCount=3;pr::Voices voices;
 std::array<pc::PhysicalWorkingCopy,3> physical{};
 for(unsigned i=0;i<3;++i){voices.part[i]=i==2?0x75040:part.originalR1;voices.physical[i]=&physical[i];physical[i].y[0x23]=i?-123:123;}
 assert(o.receive(17,0,m,part,g,voices)==pr::Status::missingResource);assert(o.initialize(r));
 const auto receive=[&](unsigned ordinal,pr::Word q){assert(o.receive(ordinal,q,m,part,g,voices)==pr::Status::applied);};
 receive(17,0x400000);assert(part.readX(1)==0x408100);receive(18,0x7f0000);assert(part.readX(6)==0x7ffffc);
 receive(22,0x7fffff);assert(part.readY(1)==0x7fffff);receive(23,0);assert(part.readY(6)==0);
 receive(19,0x3f0000);assert(part.readX(0x11)==0x3f0000&&part.readX(4)==0x400000+63*16&&part.readX(5)==64);
 receive(19,0x400001);assert(part.readX(0x11)==0x3f0000&&part.readX(4)==0x400000&&part.readX(5)==1);
 receive(19,0x400000);assert(part.readX(4)==0x400000+64*16&&part.readX(5)==65);
 receive(19,0x408000);assert(part.readX(0x11)==0x400000&&part.readX(4)==0x400000+64*16);
 receive(19,0x408001);assert(part.readX(4)==0x400000&&part.readX(5)==1);
 receive(19,0x410000);assert(part.readX(0x11)==0x410000&&part.readX(4)==0x400000&&part.readX(5)==1);
 receive(24,0x7fffff);assert(part.readY(0x11)==0&&part.readY(4)==0x400000&&part.readY(5)==1);
 receive(20,0x400000);assert(part.readX(-4)==0);receive(25,0x4c0000);assert(part.readX(-3)==0x180000);
 receive(21,0x600000);assert(part.readY(-4)==0);receive(31,0x600000);assert(part.readY(-3)==0);
 receive(26,0x200000);assert(part.readX(0x10)==-0x400000&&part.readY(-0xa)==0x20000&&g.interpolationY4847A==0x741a9);
 part.x[0x40-1]=0x400000;part.x[0x40+0xc]=0;part.y[0x40+0xd]=0;
 receive(33,0x400000);assert(part.readX(0)==0x200000&&part.readY(0)==0x200000&&part.readY(0xc)==1);
 assert(physical[0].y[0x23]==1&&physical[1].y[0x23]==-1&&physical[2].y[0x23]==-123&&g.revision55FE4==0x201);
 const auto oldPart=part;const auto oldGlobals=g;const auto oldPhysical=physical;
 voices.physical[1]=nullptr;assert(o.receive(33,0x7fffff,m,part,g,voices)==pr::Status::missingVoiceState);assert(part.x==oldPart.x&&part.y==oldPart.y&&g.revision55FE4==oldGlobals.revision55FE4&&physical[0].y==oldPhysical[0].y);voices.physical[1]=&physical[1];
 assert(o.receive(17,0,metadata(true),part,g,voices)==pr::Status::receiverMismatch);
 assert(o.receive(17,-1,m,part,g,voices)==pr::Status::invalidInput);assert(o.receive(17,0x800000,m,part,g,voices)==pr::Status::invalidInput);
 assert(o.receive(17,0,{},part,g,voices)==pr::Status::missingMetadata);assert(o.receive(16,0,m,part,g,voices)==pr::Status::unsupportedReceiver);
 auto invalid=r;invalid.waves[0][0]=0x800000;assert(!o.initialize(invalid));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned tick=0;tick<1024;++tick)for(auto control:pr::receivers)receive(control.ordinal,pr::Word((tick*7919u)&0x7fffff));
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS original primary raw control bounds, waveform fraction retention/base wrap, physical mix signs, parser/late-owner rejection and zero allocations\n";
}
