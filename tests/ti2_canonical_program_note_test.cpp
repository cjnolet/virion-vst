#include <virion/ti2_canonical_program_note.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <memory>
#include <vector>
#include <iostream>
namespace c=virion::ti2::canonical_program_note;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.n==b.n&&a.m==b.m&&a.a==b.a&&a.b==b.b&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1;}
int main(){
 constexpr unsigned part=0x72040,work=0x74000,node=0x74300;std::vector<int>x(0xc0000),y(0x20000);auto w=std::make_unique<c::Journal>();c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=part;initial.y1=0x3c0000;initial.y0=0x450000;initial.a=123;initial.b=c::I(0x12345)*0x1000000+7;auto r=initial;c::Result result;unsigned missing=0xffffffff;
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(s,at);if(!key||*key==missing||at>=x.size())return {};return s==c::Space::y&&at<y.size()?y.at(at):x.at(at);};
 const auto setup=[&](){std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);r=initial;w->clear();result={};missing=0xffffffff;x.at(part+0xb)=work;x.at(part+4)=2;x.at(0x54132)=part;x.at(0x54136)=1;x.at(0x55868)=0x1234;x.at(part+0x38)=1;y.at(0x16)=1;y.at(0x4d)=0x456789;x.at(0x53983)=0x80000;x.at(0x53984)=0x10000;x.at(0x53b03)=0x53983;x.at(0x53b04)=0x53985;x.at(0x53b05)=0x53b03;x.at(0x53b06)=0x10000;for(unsigned i=0;i<3;++i){unsigned p=work+0x100*i;x.at(p+2)=i<2?int(p+0x100):0;x.at(p+7)=0x50000;x.at(p+9)=initial.y1;x.at(p+0xa)=0x220000;x.at(p+0xd)=11;}x.at(0x55c62)=0;};
 setup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto off=c::process(c::Entry::body5483F,r,read,*w,result);allocation_probe::trackAllocations=false;
 assert(off==c::Status::applied&&!allocation_probe::allocations&&result.released==3&&w->latest(work+7)==0x20000&&w->latest(work+0xb)==initial.y0&&w->latest(work+0xd)==12&&w->latest(work+0x200+7)==0x20000&&w->latest(part+4)==1&&r.x0==1);
 setup();x.at(0x55c62)=1;assert(c::process(c::Entry::body5483F,r,read,*w,result)==c::Status::applied&&result.released==3&&w->latest(work+7)==0x30000&&w->latest(work+0xd)==11&&!w->latest(part+4));
 setup();x.at(0x55c62)=-1;x.at(work+0x100+9)=0x400000;assert(c::process(c::Entry::body5483F,r,read,*w,result)==c::Status::applied&&result.released==1&&w->latest(work+7)==0x20000&&!w->latest(work+0x100+7)&&!w->latest(work+0x200+7));
 setup();x.at(work+7)=0x30000;x.at(work+0x100+9)=0x400000;assert(c::process(c::Entry::body5483F,r,read,*w,result)==c::Status::applied&&result.released==1&&!w->latest(work+7)&&w->latest(work+0x200+7)==0x20000);
 setup();x.at(0x55c5d)=1;x.at(part+0x1b)=node;x.at(node)=0;x.at(node+1)=0x370000;x.at(node+2)=0x260000;assert(c::process(c::Entry::body5483F,r,read,*w,result)==c::Status::applied&&result.restored==3&&!result.released&&w->latest(work+9)==0x370000&&w->latest(work+0x100+0xa)==0x260000&&w->latest(part+0x1b)==0&&r.y0==3);
 setup();x.at(0x55c5d)=1;x.at(part+0x1b)=node;x.at(work+9)=0x400000;x.at(node)=node+3;x.at(node+1)=0x380000;x.at(node+4)=initial.y1;x.at(node+3)=0;assert(c::process(c::Entry::body5483F,r,read,*w,result)==c::Status::applied&&result.removed==1&&!result.released&&w->latest(node)==0&&!w->latest(part+0x1b)&&!w->latest(work+9));
 setup();x.at(0x55c5d)=1;x.at(part+6)=3;x.at(work+7)=0x20000;x.at(work+2)=0;assert(c::process(c::Entry::body547E5,r,read,*w,result)==c::Status::applied&&result.retargeted==1&&!result.retained&&w->latest(part+0x39)==0x12345&&w->latest(part+4)==1&&w->latest(work+7)==0x40000&&w->latest(work+9)==initial.y1&&w->latest(work+0xa)==initial.y0);
 setup();x.at(0x55c5d)=1;x.at(part+6)=3;x.at(work+0xa)=0x230000;x.at(work+9)=0x310000;assert(c::process(c::Entry::body547E5,r,read,*w,result)==c::Status::applied&&result.retargeted==3&&result.retained==1&&w->latest(part+0x1b)==0x80000&&w->latest(0x80001)==0x310000&&w->latest(0x80002)==0x230000&&w->latest(work+0x200+7)==0x40000);
 setup();x.at(0x1f3b)=0x80000;x.at(0x55c5c)=0x20000;x.at(0x5ccea)=0x5cceb;y.at(0x17)=0x7fffff;
 assert(c::process(c::Entry::body547E5,r,read,*w,result)==c::Status::applied&&result.created==3&&w->latest(part+0x39)==0&&w->latest(0x8000b)==initial.y1&&w->latest(0x8000c)==initial.y0&&w->latest(0x54141)==3);
 setup();x.at(0x1f3b)=0x80000;x.at(0x55c5c)=0x1f0000;x.at(0x5ccea)=0x5cceb;y.at(0x17)=0x7fffff;
 assert(c::process(c::Entry::body547E5,r,read,*w,result)==c::Status::applied&&result.created==32&&w->latest(0x54141)==32);
 setup();x.at(0x1f3b)=0x80000;x.at(0x55c5c)=0x7fffff;x.at(0x5ccea)=0x5cceb;y.at(0x17)=0x7fffff;
 assert(c::process(c::Entry::body547E5,r,read,*w,result)==c::Status::capacity&&same(r,initial)&&!w->size());
 setup();x.at(0x54136)=0;x.at(part+0x38)=0;x.at(0x548d4)=0x400000;x.at(0x53c5c)=part;x.at(0x53c55)=0x4c800;x.at(0x53c57)=0x4cc00;
 assert(c::process(c::Entry::on547DA,r,read,*w,result)==c::Status::applied&&result.queued&&!result.created&&w->latest(0x4c800)==0x123456&&w->latest(0x4c820)==0&&w->latest(0x4c840)==initial.y1&&w->latest(0x4c860)==initial.y0&&w->latest(0x4c880)==0x1234&&w->latest(0x53c5f)==-0x10000&&w->latest(0x53c55)==0x4c8a0);
 setup();x.at(0x53c5c)=part;x.at(0x53c55)=0x4c800;x.at(0x53c57)=0x4cc00;
 assert(c::process(c::Entry::off5483D,r,read,*w,result)==c::Status::applied&&result.queued&&result.released==3&&w->latest(0x4c800)==0x123457&&w->latest(0x4c820)==initial.y1&&w->latest(0x4c840)==initial.y0&&w->latest(0x53c55)==0x4c860);
 setup();x.at(part+0x37)=1;assert(c::process(c::Entry::on547DA,r,read,*w,result)==c::Status::applied&&!result.created&&w->latest(0x54137)==int(part)&&w->latest(0x54145)==0x1234);
 setup();x.at(0x54136)=1;assert(c::process(c::Entry::on547DA,r,read,*w,result)==c::Status::applied&&!result.created&&r.r[5]==0x547e5&&!w->latest(0x547d8));
 setup();x.at(0x53c5d)=part;assert(c::process(c::Entry::off5483D,r,read,*w,result)==c::Status::applied&&!result.released&&!result.queued&&r.r[5]==0x5483f);
 setup();result.created=777;missing=work+2;assert(c::process(c::Entry::body5483F,r,read,*w,result)==c::Status::missingWord&&same(r,initial)&&!w->size()&&result.created==777);
 setup();assert(c::process(c::Entry::body5483F,r,read,*w,result,2)==c::Status::budgetExceeded&&same(r,initial)&&!w->size());
 setup();assert(c::process(c::Entry::body5483F,r,read,*w,result,0)==c::Status::budgetExceeded&&same(r,initial)&&!w->size());
 setup();while(w->size()<w->capacity()-3)assert(w->stage(9,7));const auto count=w->size();assert(c::process(c::Entry::body5483F,r,read,*w,result)==c::Status::capacity&&same(r,initial)&&w->size()==count&&w->latest(9)==7);
 setup();assert(c::process(c::Entry(0),r,read,*w,result)==c::Status::invalidInput&&same(r,initial)&&!w->size());
 std::cout<<"PASS native program-note literal release modes, separated matching groups, retained mono restore/unlink, original odd B store, N+1 real work creation, authentic queued on/off tags, retargeted work links, original guards, complete late rollback and zero allocations\n";
}
