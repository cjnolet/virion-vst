#include "virion/ti2_canonical_primary_source.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace c=virion::ti2::canonical_primary;
int main(){
 virion::ti2::primary_word::Visit visit{64,6,0xc00,1,virion::ti2::quality_owner::OscillatorCode::ordinary};
 c::Registers entry;entry.r[0]=0x50;entry.r[6]=0xc00;entry.n[0]=0x17;entry.m.fill(0xffffff);entry.m[6]=63;
 const auto missing=[](c::Area,unsigned)->std::optional<c::Word>{return {};};
 c::Journal journal;assert(journal.stage(0x70000,7));c::Result result;result.frames=17;
 assert(c::process(visit,entry,missing,journal,result)==c::Status::missingWord&&journal.size()==1&&result.frames==17);
 const auto synthetic=[](c::Area area,unsigned at)->std::optional<c::Word>{
  if(area==c::Area::x&&at==2)return 0x50;
  if(area==c::Area::y){switch(at){case 0x55fd9:case 0x46a5c:return 64;case 0x55fda:return 6;case 0x16:case 0x46a5d:return 1;case 0x46a50:return 0x559;case 0x46a51:return 0x564;default:break;}}
  return 0;
 };
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto status=c::process(visit,entry,synthetic,journal,result);allocation_probe::trackAllocations=false;
 assert(status==c::Status::applied&&!allocation_probe::allocations&&result.silent&&result.frames==64&&result.registers.r[6]==0xc00);
 for(unsigned i=0;i<64;++i)assert(journal.latest(0x1000c00+i)==0);assert(!journal.latest(0x1000c40));
 c::WordContext context{entry.m,entry.n[6]};c::WordResult data;c::Journal dataWrites;assert(dataWrites.stage(0x70000,7));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;assert(c::processWords(visit,context,synthetic,dataWrites,data)==c::Status::applied);allocation_probe::trackAllocations=false;
 assert(!allocation_probe::allocations&&data.frames==result.frames&&data.silent==result.silent&&dataWrites.size()==journal.size());
 for(unsigned i=0;i<journal.size();++i)assert(journal.at(i)->address==dataWrites.at(i)->address&&journal.at(i)->value==dataWrites.at(i)->value);
 data.frames=17;const auto retained=dataWrites.size();assert(c::processWords(visit,context,missing,dataWrites,data)==c::Status::missingWord&&data.frames==17&&dataWrites.size()==retained);
 auto copy=journal;assert(copy.stage(0x1000c00,3)&&journal.latest(0x1000c00)==0);
 const auto noCode=[&](c::Area a,unsigned at)->std::optional<c::Word>{if(a==c::Area::p&&at==0x5a7)return {};return synthetic(a,at);};
 c::Journal failed;assert(failed.stage(0x70000,7));c::Result untouched;untouched.frames=17;
 assert(c::process(visit,entry,noCode,failed,untouched)==c::Status::missingWord&&failed.size()==1&&untouched.frames==17);
 auto invalid=entry;invalid.n[7]=0x1000000;assert(c::process(visit,invalid,synthetic,failed,untouched)==c::Status::invalidInput&&failed.size()==1);
 auto nonlinear=entry;nonlinear.m[0]=63;assert(c::process(visit,nonlinear,synthetic,failed,untouched)==c::Status::unsupportedAddressing&&failed.size()==1);
 while(failed.size()<failed.capacity()-32)assert(failed.stage(0x70000,7));const auto before=failed.size();assert(c::process(visit,entry,synthetic,failed,untouched)==c::Status::capacity&&failed.size()==before&&untouched.frames==17);
 // Alternate output consumes the actual rate and retained raw sample; a late
 // missing rate must roll back all prior source/history stores.
 visit.qualityCode=virion::ti2::quality_owner::OscillatorCode::alternate;entry.n[6]=2;
 const auto alternate=[&](c::Area area,unsigned at)->std::optional<c::Word>{
  if(area==c::Area::y){if(at==0x46a5c)return 2;if(at==0x46a5d)return 64;if(at==0x46a5e)return 0xc000;if(at==0x73)return 0x100000;}
  return synthetic(area,at);
 };
 dsp_lab::runtime::FixedWriteJournal<c::Word,unsigned,65536> wide;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto alternateStatus=c::process(visit,entry,alternate,wide,result);
 allocation_probe::trackAllocations=false;
 assert(alternateStatus==c::Status::applied&&!result.silent&&!allocation_probe::allocations);
 assert(result.registers.n[0]==31&&result.registers.n[2]==2&&result.registers.r[2]==0xc41);
 const auto noRate=[&](c::Area area,unsigned at)->std::optional<c::Word>{if(area==c::Area::x&&at==0x48167)return {};return alternate(area,at);};
 wide.clear();assert(wide.stage(0x70000,7));untouched.frames=17;
 assert(c::process(visit,entry,noRate,wide,untouched)==c::Status::missingWord&&wide.size()==1&&untouched.frames==17);
 std::cout<<"PASS canonical primary source sparse reads/code epochs, exact silent vector extent, unknown modifier rejection, journal copies, atomic capacity/missing-data and zero allocations\n";
}
