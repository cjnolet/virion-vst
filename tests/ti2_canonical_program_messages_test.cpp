#include <virion/engine.hpp>
#include <virion/ti2_canonical_boot_defaults.hpp>
#include <virion/ti2_canonical_frame_service.hpp>
#include "allocation_probe.hpp"
#include <map>
#include <memory>
#include <iostream>
#include <cassert>
namespace c=virion::ti2::canonical_program_messages;
struct Calls {unsigned count=0;bool accept=true;template<class Read,class Writes>c::Status operator()(unsigned entry,c::Registers&r,const Read&read,Writes&writes,const c::ReturnStack*stack=nullptr,std::optional<unsigned>la=std::nullopt)noexcept{++count;if(!accept){writes.stage(0x48001,123);return c::Status::unsupportedCall;}if(entry==0x50eec||entry==0x53319){if(!stack)return c::Status::unsupportedCall;namespace b=virion::ti2::canonical_boot_defaults;b::Cursor cursor;b::detail::Machine<Read,Writes> owner{read,writes,r,cursor,*stack,la};return owner.system(entry,*stack)&&owner.status()==b::Status::applied?c::Status::applied:c::Status::unsupportedCall;}if(entry!=0x519b2)return c::Status::unsupportedCall;const auto status=virion::ti2::canonical_frame_service::process(entry,r,read,writes);return status==virion::ti2::canonical_frame_service::Status::applied?c::Status::applied:c::Status::missingWord;}};
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int>memory;const auto read=[&](c::Space s,unsigned at)->std::optional<int>{const auto key=virion::ti2::canonical_bus::key(s,at);if(!key)return {};const auto found=memory.find(*key);return found==memory.end()?std::nullopt:std::optional<int>{found->second};};const auto program=[](unsigned)->std::optional<int>{return {};};
 auto engine=std::make_unique<virion::Engine>();c::Registers initial;initial.m.fill(0xffffff);initial.r[1]=0x79000;auto r=initial;auto writes=std::make_unique<c::Journal>();Calls calls;c::Result result;
 memory[0x54ec5]=0x630000;memory[0x54ec6]=0x640000;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto status=engine->processTI2CanonicalProgramMessage(c::Entry::controller54FF0,r,read,program,*writes,calls,result);
 allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x54ec9)==0x3200&&writes->latest(0x54137)==0x10000&&result.controllerState==1&&!calls.count);
 memory[0x54ec5]=0x620000;memory[0x54ec9]=0x3200;r=initial;writes->clear();
 assert(c::process(c::Entry::controller54FF0,r,read,program,*writes,calls,result)==c::Status::applied&&writes->latest(0x54ec9)==0x3264);
 memory[0x54ec5]=0x260000;r=initial;writes->clear();assert(c::process(c::Entry::controller54FF0,r,read,program,*writes,calls,result)==c::Status::applied&&writes->latest(0x54fef)==0x640000);
 memory[0x54ec5]=0x060000;memory[0x54fef]=-0x10000;memory[0x54ec9]=7;r=initial;writes->clear();result.receivers=987;
 assert(c::process(c::Entry::controller54FF0,r,read,program,*writes,calls,result)==c::Status::missingWord&&same(r,initial)&&!writes->size()&&!calls.count&&result.receivers==987);
 memory[0x54ec5]=0x630000;while(writes->size()<writes->capacity()-1)assert(writes->stage(9,7));const auto retained=writes->size();assert(c::process(c::Entry::controller54FF0,r,read,program,*writes,calls,result)==c::Status::capacity&&same(r,initial)&&writes->size()==retained);
 writes->clear();r=initial;
 constexpr unsigned bank=0x79000,table=0x74000,buffer=0x7c000,record=0x78000;
 memory[0x54148]=0x200000;memory[bank+2]=0x100000;memory[bank+0x2a]=0;memory[bank+0x28]=table;memory[bank+0x29]=table;memory[bank+0x24]=0x20;memory[bank+0x26]=1;memory[bank+0x27]=buffer;
 memory[0x54132]=bank;memory[0x54133]=0;memory[0x559f9]=record;memory[record]=0;
 memory[0x53b06]=0x100;memory[0x53b03]=0x53983;memory[0x53b04]=0x53985;memory[0x53983]=record+9;memory[0x53984]=0x100;
 memory[table]=0;memory[table+1]=16;for(unsigned i=0;i<8;++i){memory[table+2+2*i]=0x20;memory[table+3+2*i]=0x519b2;}memory[buffer+0x20]=0x100000;
 const auto code=[](unsigned at)->std::optional<int>{return at==0x519b2?std::optional<int>{0x566200}:std::nullopt;};
 initial.y1=7;initial.y0=0x200000;r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto made=c::process(c::Entry::value55991,r,read,code,*writes,calls,result);
 allocation_probe::trackAllocations=false;
 assert(made==c::Status::applied&&!allocation_probe::allocations&&result.created==1&&!result.receivers&&!calls.count);
 assert(writes->latest(record)==int(record)&&writes->latest(record+1)==7&&writes->latest(record+2)==0x20&&writes->latest(record+3)==int(buffer)&&writes->latest(record+4)==0x100000&&writes->latest(record+5)==0x200000&&writes->latest(record+6)==0x5f1e&&writes->latest(record+7)==0&&writes->latest(record+8)==0x519b2);
 assert(writes->latest(bank+0x2a)==int(record)&&writes->latest(0x559f9)==int(record+9)&&writes->latest(0x53b06)==0xf7&&writes->latest(0x53983)==int(record+18)&&writes->latest(0x53984)==0xf7&&memory[bank+0x2a]==0);
 writes->clear();r=initial;assert(writes->stage(buffer+0x20,0x200000));
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result)==c::Status::applied&&writes->latest(record+4)==0x200000&&writes->latest(record+6)==0);
 writes->clear();r=initial;memory[0x53984]=0;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result)==c::Status::capacity&&same(r,initial)&&!writes->size()&&!calls.count);memory[0x53984]=0x100;
 assert(c::process(c::Entry::value55991,r,read,program,*writes,calls,result)==c::Status::missingWord&&same(r,initial)&&!writes->size());
 // A literal published record can be retargeted at rest and in progress.
 memory[bank+0x2a]=record;memory[record]=record;memory[record+1]=7;memory[record+4]=0x100000;memory[record+5]=0x200000;memory[record+7]=0;
 initial.y0=0x300000;r=initial;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result)==c::Status::applied&&result.retargeted==1&&!result.created&&writes->latest(record+5)==0x300000&&writes->latest(record+6)==-0x200000);
 writes->clear();r=initial;memory[record+7]=10;memory[0x559fd]=0x400000;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result)==c::Status::applied&&result.retargeted==1&&writes->latest(record+5)==0x300000&&writes->latest(record+7)==0&&r.b==0x100000000000LL);
 writes->clear();r=initial;memory[record+5]=0x300000;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result)==c::Status::applied&&!result.retargeted&&writes->size()==1);
 // Corrupt circular links and cyclic descriptor traversal exhaust a real
 // visit budget and preserve all preexisting state.
 writes->clear();r=initial;memory[record+1]=99;memory[record]=record+0x20;memory[record+0x20]=record+0x20;memory[record+0x21]=98;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result,nullptr,std::nullopt,8)==c::Status::budgetExceeded&&same(r,initial)&&!writes->size());
 memory[bank+0x2a]=0;memory[table+1]=-2;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result,nullptr,std::nullopt,8)==c::Status::budgetExceeded&&same(r,initial)&&!writes->size());memory[table+1]=16;
 // A selected actual receiver commits its policy and duplicate ordered store;
 // rejecting it later must discard the policy's own provisional write too.
 memory[0x54148]=0x100000;memory[0x54147]=bank;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result)==c::Status::applied&&result.receivers==1&&calls.count==1&&writes->latest(buffer+0x20)==0x300000&&memory[buffer+0x20]==0x100000);
 writes->clear();r=initial;calls.count=0;calls.accept=false;
 assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result)==c::Status::unsupportedCall&&!calls.count&&!writes->size()&&same(r,initial));
 c::ReturnStack bad;bad.size=64;assert(c::process(c::Entry::value55991,r,read,code,*writes,calls,result,&bad)==c::Status::invalidInput&&same(r,initial)&&!writes->size());
 assert(c::process(c::Entry(0),r,read,code,*writes,calls,result)==c::Status::invalidInput&&same(r,initial)&&!writes->size());
 // The stock50EEC receiver begins with NOP and stores the quantized A.
 // Both selected and unselected branches must use the exact shift law.
 calls.accept=true;memory[table+17]=0x50eec;memory[0x54ed0]=7;
 const auto zeroCode=[](unsigned at)->std::optional<int>{return at==0x50eec?std::optional<int>{0}:std::nullopt;};
 c::ReturnStack actual;actual.size=1;actual.top[0]=0x1ef2;
 r=initial;assert(c::process(c::Entry::value55991,r,read,zeroCode,*writes,calls,result,&actual,0x12345)==c::Status::applied&&writes->latest(0x46d91)==0x30&&writes->latest(buffer+0x20)==0x30);
 writes->clear();r=initial;memory[0x54148]=0x200000;
 assert(c::process(c::Entry::value55991,r,read,zeroCode,*writes,calls,result,&actual,0x12345)==c::Status::applied&&writes->latest(0x46d91)==0x30&&!result.created&&result.receivers==1);
 writes->clear();r=initial;memory[table+17]=0x53319;memory[0x485a4]=0;memory[0x485a6]=0;
 for(unsigned i=0;i<12;++i){memory[0x49b50+i]=0;memory[0x49b32+i]=100+int(i);}
 const auto keyCode=[](unsigned at)->std::optional<int>{return at==0x53319?std::optional<int>{0}:std::nullopt;};
 assert(c::process(c::Entry::value55991,r,read,keyCode,*writes,calls,result,&actual,0x12345)==c::Status::applied&&writes->latest(0x485a4)==96&&writes->latest(0x49b3d)==111&&result.receivers==1);
 std::cout<<"PASS native program-message controller and record literals, pending RAM, real allocation, retarget/equality, actual store receiver, early/late/downstream/capacity/missing-code/context/budget rollback and zero allocation\n";
}
