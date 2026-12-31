#include "virion/ti2_canonical_control_ingress.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_control_ingress;
namespace cm=virion::ti2::canonical_memory;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
 const auto seed=[&](cm::Area area,unsigned at,int v){assert(memory.write(area,at,v)==cm::Status::applied);};
 for(unsigned at=0x72000;at<0x72500;++at)seed(cm::Area::x,at,0);
 for(unsigned at=0x49951;at<0x49951+16*7;++at)seed(cm::Area::x,at,0);
 for(unsigned at=0x481ab;at<0x481bf;++at)seed(cm::Area::x,at,0);
 for(unsigned at:{4u,5u,0xb4fu}){seed(cm::Area::x,at,0);seed(cm::Area::y,at,0);}
 seed(cm::Area::x,0x74000,0);seed(cm::Area::x,0x74001,0x519b5);
 seed(cm::Area::y,0x481a6,0);seed(cm::Area::y,0x481a1,9);seed(cm::Area::y,0x481a5,0x10000);
 // Explicit synthetic callback program word; processing only inspects it.
 seed(cm::Area::p,0x519b5,1);
 bool missing=false;
 const auto read=[&](c::Space s,unsigned at){return memory.read(s,at);};
 const auto program=[&](unsigned at)->std::optional<int>{return missing?std::nullopt:memory.read(cm::Area::p,at);};
 c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=0x72040;initial.r[4]=0x721a9;initial.r[2]=0x74000;initial.y0=0x300000;
 c::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;
 using Journal=dsp_lab::runtime::IndexedWriteJournal<c::Word,unsigned,512>;
 Journal writes;auto q=initial;missing=true;
 assert(c::process(q,read,program,writes,&stack)==c::Status::missingWord&&same(q,initial)&&!writes.size());missing=false;
 for(unsigned i=0;i<writes.capacity();++i)assert(writes.stage(0x80000+i,int(i)));
 assert(c::process(q,read,program,writes,&stack)==c::Status::capacity&&same(q,initial)&&writes.size()==writes.capacity());writes.clear();
 for(unsigned mode=0;mode<6;++mode){
  seed(cm::Area::x,initial.r[1]+0xb1,int(mode*0x10000));q=initial;
  allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto result=c::process(q,read,program,writes,&stack,0x12345);
  allocation_probe::trackAllocations=false;
  assert(result==c::Status::applied&&!allocation_probe::allocations);
  assert(writes.at(0)->address==0x74000&&writes.at(0)->value==initial.y0);
  assert(writes.latest(0x74000)==initial.y0); // Actual CB4 -> 519B5 base store.
  unsigned baseStores=0;for(unsigned i=0;i<writes.size();++i)if(writes.at(i)->address==0x74000)++baseStores;assert(baseStores==2);
  if(mode){assert(writes.latest(0x49951)==0x49951&&writes.latest(0x481a1)==10);assert(writes.latest(0x49951+2)==int(initial.r[1]));}
  else assert(!writes.latest(0x49951));
  writes.clear();
 }
 stack.size=64;q=initial;assert(c::process(q,read,program,writes,&stack)==c::Status::invalidInput&&same(q,initial)&&!writes.size());
 std::cout<<"PASS native control ingress explicit program input, ordered base/queue/receiver stores, modes0..5, missing/capacity/context rollback and zero allocations\n";
}
