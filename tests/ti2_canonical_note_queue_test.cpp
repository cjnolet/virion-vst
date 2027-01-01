#include <virion/ti2_canonical_note_queue.hpp>
#include "allocation_probe.hpp"
#include <cassert>
#include <memory>
#include <vector>
#include <iostream>
namespace c=virion::ti2::canonical_note_queue;
static bool same(const c::State&a,const c::State&b){const auto&x=a.registers;const auto&y=b.registers;return x.r==y.r&&x.n==y.n&&x.m==y.m&&x.x0==y.x0&&x.x1==y.x1&&x.y0==y.y0&&x.y1==y.y1&&x.a==y.a&&x.b==y.b&&a.transmitControl==b.transmitControl;}
struct Probe {unsigned*observed=nullptr;template<class R>bool operator()(unsigned,virion::ti2::midi_router::State&,const R&,c::Journal&)noexcept{++*observed;return true;}};
int main(){constexpr unsigned cursor=0x4d000,program=0x79000;std::vector<int>x(0xc0000),y(0x20000);auto w=std::make_unique<c::Journal>();c::State initial;initial.registers.m.fill(0xffffff);initial.registers.r[0]=cursor;initial.registers.n[0]=32;auto state=initial;c::Result out;unsigned observed=0,missing=0xffffffff;Probe probe{&observed};c::ReturnStack stack;stack.size=2;stack.top[0]=0x1ef2;stack.top[1]=0x1eef;
 const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(s,at);if(!key||*key==missing||at>=x.size())return {};return s==c::Space::y&&at<y.size()?y.at(at):x.at(at);};
 const auto setup=[&](){std::fill(x.begin(),x.end(),0);std::fill(y.begin(),y.end(),0);w->clear();state=initial;out={};observed=0;missing=0xffffffff;x.at(0x53c5d)=program;x.at(0x54132)=x.at(0x54133)=program;x.at(0x1f3b)=0x80000;x.at(0x53c69)=0x53d51;x.at(0x53c6a)=0x53d89;x.at(0x53c6b)=0x53db7;x.at(0x53c6c)=0x53dc4;x.at(0x53c6d)=0x53dcd;x.at(0x53c6e)=0x53e07;x.at(0x55868)=0x12345;y.at(0x16)=1;y.at(0x17)=0x7fffff;x.at(0x5ccea)=0x5cceb;x.at(0x53983)=0x80000;x.at(0x53984)=0x10000;x.at(0x53b03)=0x53983;x.at(0x53b04)=0x53985;x.at(0x53b05)=0x53b03;x.at(0x53b06)=0x10000;x.at(cursor)=0x123456;x.at(cursor+32)=0;x.at(cursor+64)=0x3c0000;x.at(cursor+96)=0x450000;x.at(cursor+128)=0x41234;x.at(cursor+160)=0x123457;x.at(cursor+192)=0x3c0000;x.at(cursor+224)=0x320000;x.at(cursor+256)=0;};
 setup();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto applied=c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,4096,&stack,0x12345);allocation_probe::trackAllocations=false;
 if(applied!=c::Status::applied)std::cerr<<"queue status="<<unsigned(applied)<<'\n';
 assert(applied==c::Status::applied&&!allocation_probe::allocations&&!observed&&out.packets==2&&out.onPackets==1&&out.offPackets==1&&out.program.created==1&&out.program.released==1&&!out.physical.noteOns&&!state.transmitControl&&w->latest(0x8000b)==0x3c0000&&w->latest(0x8000d)==0x320000&&w->latest(0x80009)==0x20000&&w->latest(0x54145)==0x12345&&state.registers.r[0]==cursor+288);
 setup();x.at(cursor)=0x123458;x.at(cursor+32)=0x123459;x.at(cursor+64)=0x12345a;x.at(cursor+96)=0;x.at(0x53c5c)=program;
 assert(c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,4096,&stack,0x12345)==c::Status::applied&&!observed&&out.packets==3&&out.clears==1&&w->latest(0x53c5d)==0&&w->latest(0x1f49)==0&&w->latest(0x53c5f)==-0x10000&&w->latest(0x4a004)==0&&w->latest(0x4bff4)==0);
 setup();missing=cursor+192;out.packets=777;
 assert(c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,4096,&stack,0x12345)==c::Status::missingWord&&same(state,initial)&&!w->size()&&!observed&&out.packets==777);
 setup();assert(c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,2,&stack,0x12345)==c::Status::budgetExceeded&&same(state,initial)&&!w->size()&&!observed);
 setup();x.at(cursor)=0x123455;missing=0x53c68;
 assert(c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,4096,&stack,0x12345)==c::Status::applied&&!w->size()&&!observed&&state.registers.r[2]==0x53c68);
 setup();x.at(cursor)=0x12345c;x.at(0x53c6f)=0x654321;
 assert(c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,4096,&stack,0x12345)==c::Status::applied&&!w->size()&&!observed&&state.registers.r[5]==0x654321);
 setup();x.at(cursor)=0x12345c;missing=0x53c6f;
 assert(c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,4096,&stack,0x12345)==c::Status::missingWord&&same(state,initial)&&!w->size()&&!observed);
 setup();x.at(0x53c69)=0x654321;
 assert(c::process(c::Entry::dispatch53CDC,state,read,*w,probe,out,4096,&stack,0x12345)==c::Status::unsupportedCall&&same(state,initial)&&!w->size()&&!observed);
 std::cout<<"PASS native note-queue program on/off and clear/hold/release literals, true tag guard/load order, late rollback, no accepting-policy substitute and zero allocations; independent original reference cohorts retained separately\n";
}
