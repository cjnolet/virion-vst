#include "virion/ti2_canonical_boot_defaults.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace b=virion::ti2::canonical_boot_defaults;
namespace cm=virion::ti2::canonical_memory;
static bool same(const b::Registers&a,const b::Registers&c){return a.r==c.r&&a.m==c.m&&a.n==c.n&&a.x0==c.x0&&a.x1==c.x1&&a.y0==c.y0&&a.y1==c.y1&&a.a==c.a&&a.b==c.b;}
int main(){
 cm::Owner memory;assert(memory.prepare(nullptr,0)==cm::Status::applied);
 const auto seed=[&](cm::Area s,unsigned at,int word){assert(memory.write(s,at,word)==cm::Status::applied);};
 for(unsigned i=0;i<50;++i){seed(cm::Area::x,0x50+i,int(i+1));seed(cm::Area::y,0x50+i,-int(i+1));}
 for(unsigned i=0;i<59;++i)seed(cm::Area::x,0x45c80+i,int(i+2000));
 for(auto row:std::array<std::array<int,3>,5>{{{{0x47b51,0x111100,0x101}},{{0x47b53,0x222200,0x519b1}},{{0x47b55,0x765432,0x52f89}},{{0x47f53,0x333300,0x519b0}},{{0x47f55,-0x10203,0x52f89}}}}){seed(cm::Area::x,unsigned(row[0]),row[1]);seed(cm::Area::x,unsigned(row[0]+1),row[2]);}
 unsigned missing=0xffffffffu;
 const auto read=[&](b::Space s,unsigned at)->std::optional<int>{const auto key=cm::Owner::key(cm::Area(unsigned(s)),at);if(key&&*key==missing)return {};return memory.read(s,at);};
 b::Registers initial;initial.m.fill(0xffffff);initial.r[3]=0x12345;initial.r[5]=0x23456;initial.r[7]=0x4a800;
 auto q=initial;b::Cursor cursor;b::Result result;b::ReturnStack stack;stack.size=1;stack.top[0]=0x1ef2;b::Journal writes;
 missing=0x50;b::Result untouched{99,true};
 assert(b::step(cursor,q,read,writes,untouched,stack,0x34567)==b::Status::missingWord&&same(q,initial)&&cursor.stage==b::Stage::firstPrototype&&!writes.size()&&untouched.callback==99&&untouched.complete);missing=0xffffffffu;
 for(unsigned i=0;i<writes.capacity();++i)assert(writes.stage(0x90000+i,0));
 assert(b::step(cursor,q,read,writes,untouched,stack,0x34567)==b::Status::capacity&&same(q,initial)&&cursor.stage==b::Stage::firstPrototype&&writes.size()==writes.capacity()&&untouched.callback==99);
 writes.clear();unsigned steps=0;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 do{
  assert(b::step(cursor,q,read,writes,result,stack,0x34567)==b::Status::applied);
  assert(memory.publish(writes)==cm::Status::applied);writes.clear();assert(++steps<20);
 }while(!result.complete);
 allocation_probe::trackAllocations=false;
 assert(!allocation_probe::allocations&&steps==9&&cursor.callbacks==3&&cursor.stage==b::Stage::complete);
 assert(q.r[0]==0x50+55*50&&q.r[1]==0x45c80+59&&q.r[2]==0x45c80+55*59&&q.r[3]==initial.r[3]&&q.r[4]==0xc40&&q.r[5]==initial.r[5]&&q.r[7]==initial.r[7]);
 assert(q.n[0]==50&&q.n[1]==59&&q.n[2]==59&&q.n[4]==0x169&&q.x0==2058&&q.x1==50&&q.y0==-0x10203&&q.a==b::I(0x333300)*0x1000000&&q.b==b::I(0x52f89)*0x1000000);
 for(unsigned row=0;row<55;++row){assert(memory.read(cm::Area::x,0x50+50*row+0x2b)==int(0x45c80+59*row));assert(memory.read(cm::Area::x,0x45c80+59*row+0x32)==int(0x50+50*row));}
 assert(memory.read(cm::Area::y,0x48479)==0x47f57&&memory.read(cm::Area::y,0x481a6)==0&&memory.read(cm::Area::y,0x481a8)==0);
 assert(b::step(cursor,q,read,writes,result,stack,0x34567)==b::Status::invalidInput&&!writes.size());
 cursor={b::Stage::firstCatalog,0};q=initial;seed(cm::Area::y,0x48479,0x47b51);seed(cm::Area::y,0x482e6,0xc40);
 const auto before=q;cursor.callbacks=1;assert(b::step(cursor,q,read,writes,untouched,stack,0x34567,1)==b::Status::budgetExceeded&&same(q,before)&&!writes.size()&&cursor.callbacks==1&&untouched.callback==99);
 std::cout<<"PASS staged native cold default catalogs/prototypes, actual sentinel/register outputs, atomic missing/capacity/budget rollback and zero allocations\n";
}
