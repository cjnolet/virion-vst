#include "virion/ti2_canonical_fixed_character.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace g=virion::ti2::canonical_fixed_character;namespace cm=virion::ti2::canonical_memory;
int main(){
 cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
 const auto seed=[&](cm::Area a,unsigned at,int value){assert(memory.write(a,at,value)==cm::Status::applied);};
 g::compiler::Emission emission;emission.sourceCount=1;emission.nodeCount=2;
 emission.sources[0]={g::compiler::noSource,0x5ddfb,0,0x75000,0x7500a,0,2,g::compiler::noSource,true};
 emission.nodes[0]={0x5951f,0x59516,0x75000,0x75001,4,0,0x1200,true,false};
 emission.nodes[1]={0x5af59,0x5af4f,0x75005,0x75006,4,0,0x1300,true,false};
 const std::array<int,11> record{{0x1200,0x76000,0x77000,0,0,0x1300,0x78000,0x77000,0x79000,-8388608,0x1ef2}};
 for(unsigned i=0;i<record.size();++i)seed(cm::Area::x,0x75000+i,record[i]);
 seed(cm::Area::x,0x78000,0x400000);
 seed(cm::Area::x,0x77000,0); // Original discarded destination prefetch.
 for(unsigned i=0;i<4;++i)seed(cm::Area::x,0x76000+i,int(i+1)*124);
 for(unsigned i=0;i<3;++i)seed(cm::Area::y,0x38+i,i?0:0x400000);
 seed(cm::Area::y,0x26,1);seed(cm::Area::y,0x27,0);seed(cm::Area::y,0x24,3);seed(cm::Area::y,0x20,2);
 unsigned missing=0xffffffffu;const auto read=[&](g::Space s,unsigned at)->std::optional<int>{return at==missing?std::nullopt:memory.read(s,at);};
 g::Context context;context.modifiers.fill(0xffffff);g::Journal writes;g::Result output{99,88,77};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=g::process(emission,0,context,read,writes,output);allocation_probe::trackAllocations=false;
 assert(status==g::Status::applied&&!allocation_probe::allocations&&output.r3==0x7500b&&output.nextEntry==0x1ef2&&output.nodes==2);
 for(unsigned i=0;i<4;++i)assert(writes.latest(0x79000+i)==int(i+1)*62);
 writes.clear();assert(writes.stage(0x7a000,17));output={99,88,77};const auto unchanged=[&](){assert(writes.size()==1&&writes.latest(0x7a000)==17&&output.r3==99&&output.nextEntry==88&&output.nodes==77);};
 missing=0x78000;assert(g::process(emission,0,context,read,writes,output)==g::Status::missingWord);unchanged();missing=0xffffffffu;
 auto broken=emission;broken.nodes[1].runtime=0x1400;assert(g::process(broken,0,context,read,writes,output)==g::Status::invalidManifest);unchanged();
 broken=emission;broken.nodes[1].descriptor=0x1234;assert(g::process(broken,0,context,read,writes,output)==g::Status::invalidManifest);unchanged();
 context.modifiers[6]=0;assert(g::process(emission,0,context,read,writes,output)==g::Status::invalidContext);unchanged();context.modifiers.fill(0xffffff);
 while(writes.size()<writes.capacity())assert(writes.stage(0x7a000,17));const auto count=writes.size();assert(g::process(emission,0,context,read,writes,output)==g::Status::capacity&&writes.size()==count&&output.r3==99);
 std::cout<<"PASS compiled fixed Character invocation, filter to gain forwarding, late missing/manifest/capacity rollback, addressing rejection and zero allocations\n";
}
