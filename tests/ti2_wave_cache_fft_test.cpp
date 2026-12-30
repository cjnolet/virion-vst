#include "virion/ti2_wave_cache_fft.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <memory>
#include <vector>
#include <iostream>
namespace wc=virion::ti2::wave_cache;namespace f=wc::fft;
int main(){
 std::vector<int> x(0xc0000),y(0x20000);y[0x16]=1;
 const auto read=[&](wc::Space s,unsigned at)->std::optional<int>{if(at>=x.size())return {};return (s==wc::Space::y&&at<0x20000?y:x)[at];};
 const auto commit=[&](const f::Plan& plan){for(unsigned i=0;i<plan.writes.size();++i){const auto* e=plan.writes.at(i);const unsigned at=e->address&0xffffffu;(e->address&0x1000000u?y:x)[at]=e->value;}};
 auto scratch=std::make_unique<f::Scratch>(),copyScratch=std::make_unique<f::Scratch>();auto plan=std::make_unique<f::Plan>(),copy=std::make_unique<f::Plan>();
 f::Registers actual;actual.m.fill(0xffffff);actual.y1=6;actual.r[3]=0x74000;actual.r[7]=0x12345;actual.n[7]=0x54321;actual.m[7]=31;
 x[0x74000]=6;x[0x74001]=5;x[0x74002]=16;x[0x74003]=16;x[0x74004]=4;x[0x74005]=8;x[0x74006]=8;x[0x74007]=0;
 x[0x5fba0]=0x74000;x[0x5fba1]=0x80000;x[0x5fba2]=0x76000;x[0x5fba5]=2;
 auto marker=[&](){plan->writes.clear();assert(plan->writes.stage(0x81234,777));plan->registers.r[7]=888;};
 marker();auto bad=actual;bad.m[2]=0;assert(f::transform(read,bad,0,*scratch,*plan)==wc::Status::invalidInput&&plan->writes.size()==1&&plan->registers.r[7]==888);
 assert(f::transform(read,actual,0x200000,*scratch,*plan)==wc::Status::invalidInput&&plan->writes.size()==1);
 const auto missing=[&](wc::Space s,unsigned at)->std::optional<int>{if(s==wc::Space::y&&at==0x800)return {};return read(s,at);};
 assert(f::transform(missing,actual,0,*scratch,*plan)==wc::Status::missingWord&&plan->writes.size()==1);
 const auto untouched=x;f::FrameResult result;result.outputCursor=977;
 const auto late=[&](wc::Space s,unsigned at)->std::optional<int>{if(at==0x80000+114)return {};return read(s,at);};
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(f::produceFrame(late,actual,0,*scratch,*plan,result)==wc::Status::missingWord&&x==untouched&&plan->writes.size()==1&&plan->writes.at(0)->value==777&&result.outputCursor==977);
 assert(f::transform(read,actual,0,*scratch,*plan)==wc::Status::applied&&x==untouched&&plan->registers.r[7]==actual.r[7]&&plan->registers.n[7]==actual.n[7]&&plan->registers.m[7]==actual.m[7]);
 for(unsigned i=0;i<64;++i){const auto value=plan->writes.latest(wc::key(wc::Space::x,0x600+i));assert(value&&!*value);}
 *copy=*plan;assert(f::transform(read,actual,0,*copyScratch,*plan)==wc::Status::applied&&copy->writes.size()==plan->writes.size());
 assert(f::produceFrame(read,actual,0,*scratch,*plan,result)==wc::Status::applied&&x==untouched&&result.bands==3&&result.decodedCursor==0x76020&&result.outputCursor==0x80000+115&&result.remaining==1&&result.nextEntry==0x5fca1);
 commit(*plan);actual=plan->registers;
 assert(f::produceFrame(read,actual,0,*scratch,*plan,result)==wc::Status::applied&&result.bands==3&&result.decodedCursor==0x76040&&result.outputCursor==0x80000+230&&result.remaining==0&&result.nextEntry==0x5fd06);
 commit(*plan);
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 // A non-authentic oversized recipe exhausts the fixed journal atomically;
 // it must not publish a partial wave or silently choose another FFT path.
 x[0x74000]=9;for(unsigned i=0;i<9;++i){x[0x74001+3*i]=9;x[0x74002+3*i]=0;x[0x74003+3*i]=0;}x[0x7401c]=0;x[0x5fba1]=0x80000;x[0x5fba2]=0x76000;x[0x5fba5]=1;actual.r[3]=0x74000;marker();const auto before=x;
 assert(f::produceFrame(read,actual,0,*scratch,*plan,result)==wc::Status::capacity&&x==before&&plan->writes.size()==1&&plan->writes.at(0)->value==777);
 std::cout<<"PASS literal cache FFT/band transaction, actual register preservation, continuation geometry, canonical aliases, late rollback, capacity failure, copies and zero allocations\n";
}
