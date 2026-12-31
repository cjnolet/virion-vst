#include "virion/ti2_canonical_cache_workspace.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
#include <memory>
namespace c=virion::ti2::canonical_cache_workspace;
static bool same(const c::Registers&a,const c::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;}
int main(){
 std::map<unsigned,int> memory;
 const auto seed=[&](c::Space area,unsigned at,int value){memory[virion::ti2::wave_cache::key(area,at)]=value;};const auto x=c::Space::x,y=c::Space::y;
 seed(x,0x53b03,0x53983);seed(x,0x53b04,0x53985);seed(x,0x53b06,0x20000);seed(x,0x53983,0x90000);seed(x,0x53984,0x20000);
 for(unsigned at=0x200;at<0xa00;++at){seed(x,at,int(at+100));if(at<0x600||at>=0x800)seed(y,at,int(at+200));}
 for(unsigned i=0;i<0x300;++i)seed(y,0x5f786+i,int(i)*0x1000);
 unsigned missing=0xffffffffu;const auto read=[&](c::Space area,unsigned at)->std::optional<int>{const auto key=virion::ti2::wave_cache::key(area,at);if(key==missing)return {};const auto found=memory.find(key);return found==memory.end()?std::optional<int>{}:found->second;};
 using Journal=dsp_lab::runtime::IndexedWriteJournal<int,unsigned,8192>;auto writes=std::make_unique<Journal>();c::Registers initial;initial.m.fill(0xffffff);auto r=initial;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto result=c::save(r,read,*writes);allocation_probe::trackAllocations=false;
 assert(result==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x5fbaa)==0x90000&&writes->latest(0x53b06)==0x1f200);
 assert(writes->latest(0x90000)==0x200+100&&writes->latest(0x90001)==0x200+200&&writes->latest(0x90800)==0x600+100&&writes->latest(0x90dff)==0x9ff+200);
 assert(writes->latest(0x800)==0x400000&&writes->latest(0x1000800)==0&&r.r[0]==0x5fa86&&r.r[1]==0x5f986&&r.r[2]==0xa00&&r.y0==0xe00&&r.y1==0x90000);
 writes->clear();r=initial;missing=0x5fa85;assert(c::save(r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());missing=0xffffffffu;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,16> small;r=initial;assert(c::save(r,read,small)==c::Status::capacity&&same(r,initial)&&!small.size());
 writes->clear();seed(y,0x5fb9e,3);seed(y,0x5fba4,1);seed(y,0x5fba2,0x80000);seed(y,0x5fba7,0x400000);
 for(auto pair:std::array<std::array<unsigned,2>,4>{{{{0x80000,0x7f8000}},{{0x80001,0x40c020}},{{0x80002,0xff0100}},{{0x80003,0x123456}}}})seed(x,pair[0],c::Word(dsp_lab::sign_extend(pair[1],24)));
 r=initial;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto spectrum=c::decode(r,read,*writes);allocation_probe::trackAllocations=false;
 assert(spectrum==c::Status::applied&&!allocation_probe::allocations&&writes->latest(0x5fdb0)==11&&writes->latest(0x5fdaf)==0x90000&&writes->latest(0x5fba2)==0x90000);
 assert(*writes->latest(0x90000)<*writes->latest(0x90001)&&writes->latest(0x90002)==0&&writes->latest(0x90003)==writes->latest(0x90004)&&writes->latest(0x90006)==writes->latest(0x90007)&&writes->latest(0x90008)==0);
 assert(!writes->latest(0x90009)&&!writes->latest(0x9000a)&&r.r[0]==0x90009&&r.r[1]==0x80004);
 writes->clear();r=initial;missing=0x80003;assert(c::decode(r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());missing=0xffffffffu;
 writes->clear();r=initial;seed(y,0x5fb9e,0);seed(y,0x5fba4,0);assert(c::decode(r,read,*writes)==c::Status::applied&&writes->latest(0x5fdb0)==3&&!writes->latest(0x90000)&&r.r[1]==0x80001);
 writes->clear();seed(y,0x5fb9e,6);seed(y,0x16,1);seed(y,0x5fba4,2);seed(y,0x5fba3,0x5ff2c);seed(y,0x5fba6,9);seed(x,0x5fe52,0x81000);seed(x,0x81000,16);seed(x,0x81001,2);
 for(auto pair:std::array<std::array<unsigned,2>,8>{{{{0x81002,45}},{{0x81003,1}},{{0x81004,2}},{{0x81005,3}},{{0x81006,100}},{{0x81007,4}},{{0x81008,5}},{{0x81009,6}}}})seed(x,pair[0],int(pair[1]));
 r=initial;c::MetadataResult meta;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto built=c::metadata(r,read,*writes,meta);allocation_probe::trackAllocations=false;
 assert(built==c::Status::applied&&!allocation_probe::allocations&&meta.allocated&&meta.nextEntry==0x5fbbd&&writes->latest(0x5ff2c)==0xaffb3&&writes->latest(0xaffb3)==1&&writes->latest(0xaffb4)==77&&writes->latest(0xaffb5)==1&&writes->latest(0x5fba1)==0xaffe0&&writes->latest(0x5fba0)==0x8100a);
 writes->clear();r=initial;meta={7,true};missing=0x81009;assert(c::metadata(r,read,*writes,meta)==c::Status::missingWord&&same(r,initial)&&!writes->size()&&meta.nextEntry==7&&meta.allocated);missing=0xffffffffu;
 writes->clear();r=initial;r.r[4]=0x12345;seed(x,0x53b06,0);assert(c::metadata(r,read,*writes,meta)==c::Status::applied&&!meta.allocated&&meta.nextEntry==0x5fbc5&&writes->latest(0x5fba1)==0x12345&&!writes->latest(0x5fba8));
 seed(x,0x53b06,0x20000);seed(x,0x53984,0x20000);
 for(unsigned row=0;row<=100;++row){seed(x,0x5ff2b+2*row,0x82000);seed(x,0x5ff2c+2*row,0);}
 seed(x,0x5fff4,0x5fb90);seed(x,0x82000,6);seed(x,0x82001,2);seed(x,0x82002,9);seed(x,0x82003,0x400000);
 for(unsigned i=0;i<44;++i)seed(x,0x82004+i,0x40c020);
 writes->clear();r=initial;c::PrepareResult prepared;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto joined=c::prepare(r,read,*writes,prepared);allocation_probe::trackAllocations=false;
 assert(joined==c::Status::applied&&!allocation_probe::allocations&&prepared.selected&&prepared.allocated&&prepared.nextEntry==0x5fbbd&&writes->latest(0x5fba9)==0x5fff4&&writes->latest(0x5fbaa)==0x90000&&writes->latest(0x5fdaf)==0x90e00&&writes->latest(0x5fba8)==0xaffb3);
 writes->clear();r=initial;prepared={7,true,true};missing=0x81009;assert(c::prepare(r,read,*writes,prepared)==c::Status::missingWord&&same(r,initial)&&!writes->size()&&prepared.nextEntry==7&&prepared.selected&&prepared.allocated);missing=0xffffffffu;
 r=initial;assert(c::prepare(r,read,small,prepared)==c::Status::capacity&&same(r,initial)&&!small.size()&&prepared.nextEntry==7);
 seed(x,0x53b06,0xe00+131);seed(x,0x53984,0xe00+131);r=initial;assert(c::prepare(r,read,*writes,prepared)==c::Status::applied&&prepared.selected&&!prepared.allocated&&prepared.nextEntry==0x5fbc5&&writes->latest(0x5fba2)==0x90e00&&!writes->latest(0x5fba8));
 writes->clear();r=initial;seed(x,0x5fff4,0);assert(c::prepare(r,read,*writes,prepared)==c::Status::applied&&!prepared.selected&&!prepared.allocated&&prepared.nextEntry==0x101&&writes->size()==1&&writes->latest(0x5fba9)==0&&r.r[2]==0x5fff5);
 seed(y,0x5fbaa,0x90000);for(unsigned i=0;i<0xe00;++i)seed(x,0x90000+i,int(37*i));
 writes->clear();r=initial;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto restored=c::restorePrefix(r,read,*writes);allocation_probe::trackAllocations=false;
 assert(restored==c::Status::applied&&!allocation_probe::allocations&&writes->size()==0xe00&&writes->latest(0x200)==0&&writes->latest(0x1000200)==37&&writes->latest(0x600)==0x800*37&&writes->latest(0x9ff)==0xdfe*37&&writes->latest(0x10009ff)==0xdff*37&&r.r[2]==0x90e00&&r.r[1]==0xa00&&r.y1==0x90000&&r.y0==0xe00);
 writes->clear();r=initial;missing=0x90dff;assert(c::restorePrefix(r,read,*writes)==c::Status::missingWord&&same(r,initial)&&!writes->size());missing=0xffffffffu;
 r=initial;assert(c::restorePrefix(r,read,small)==c::Status::capacity&&same(r,initial)&&!small.size());
 seed(x,0x55249,0);seed(x,0x5524a,0);seed(y,0x55247,0);seed(y,0x5fba9,1);seed(y,0x5fba8,0);
 auto budgetInput=initial;budgetInput.r[7]=0x800;r=budgetInput;unsigned continuation=7;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto admitted=c::budget(true,r,read,*writes,continuation);allocation_probe::trackAllocations=false;
 assert(admitted==c::Status::applied&&!allocation_probe::allocations&&continuation==0x5fc2a&&writes->latest(0x55249)==0&&r.x0==0x700000&&r.a==c::I(1)*0x1000000&&r.b==0);
 writes->clear();seed(x,0x55249,0x700000);r=budgetInput;assert(c::budget(false,r,read,*writes,continuation)==c::Status::applied&&continuation==0x5fca2);
 writes->clear();seed(x,0x55249,0x700001);r=budgetInput;assert(c::budget(false,r,read,*writes,continuation)==c::Status::applied&&continuation==0x5fbc2);
 writes->clear();r=budgetInput;missing=0x5fba9;assert(c::budget(true,r,read,*writes,continuation)==c::Status::applied&&continuation==0x101);missing=0xffffffffu;
 writes->clear();seed(x,0x55249,0);seed(y,0x5fba9,0);r=budgetInput;continuation=7;missing=0x5fba8;assert(c::budget(true,r,read,*writes,continuation)==c::Status::missingWord&&same(r,budgetInput)&&!writes->size()&&continuation==7);missing=0xffffffffu;
 r=budgetInput;writes->stage(0x55249,0x700001);assert(c::budget(true,r,read,*writes,continuation)==c::Status::applied&&continuation==0x101&&writes->latest(0x55249)==0x700001);
 writes->clear();seed(y,0x5fbd1,1);r=initial;assert(c::age(c::AgeEntry::begin5FBD2,r,read,*writes,continuation)==c::Status::applied&&continuation==0x5fbde&&r.a==c::I(0x5ff2c)*0x1000000&&writes->latest(0x5fbd1)==24);
 writes->clear();seed(y,0x5fbd1,2);r=initial;assert(c::age(c::AgeEntry::begin5FBD2,r,read,*writes,continuation)==c::Status::applied&&continuation==0x101&&r.a==0x1000000&&writes->latest(0x5fbd1)==1);
 auto ageInput=initial;ageInput.a=c::I(0x5ff2c)*0x1000000;seed(x,0x5ff2c,0x83000);seed(x,0x83000,0);seed(x,0x83001,64);
 writes->clear();r=ageInput;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;const auto expired=c::age(c::AgeEntry::row5FBDE,r,read,*writes,continuation);allocation_probe::trackAllocations=false;
 assert(expired==c::Status::applied&&!allocation_probe::allocations&&continuation==0x5fc01&&r.y0==64&&r.y1==0x83000&&r.r[0]==0x83001&&writes->latest(0x5ff2c)==0&&writes->latest(0x83000)==-48&&writes->latest(0x5fba3)==0x5ff2e);
 writes->clear();r=ageInput;continuation=7;missing=0x83001;assert(c::age(c::AgeEntry::row5FBDE,r,read,*writes,continuation)==c::Status::missingWord&&same(r,ageInput)&&!writes->size()&&continuation==7);missing=0xffffffffu;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> tiny;r=ageInput;assert(c::age(c::AgeEntry::row5FBDE,r,read,tiny,continuation)==c::Status::capacity&&same(r,ageInput)&&!tiny.size()&&continuation==7);
 seed(x,0x83000,1);r=ageInput;assert(c::age(c::AgeEntry::row5FBDE,r,read,*writes,continuation)==c::Status::applied&&continuation==0x5fbde&&writes->latest(0x83000)==192&&!writes->latest(0x5ff2c));
 writes->clear();r=ageInput;r.a=c::I(0x5fff4)*0x1000000;assert(c::age(c::AgeEntry::row5FBDE,r,read,*writes,continuation)==c::Status::applied&&continuation==0x101&&!writes->size());
 seed(y,0x5fba3,0x5ff2e);r=initial;assert(c::age(c::AgeEntry::resume5FC03,r,read,*writes,continuation)==c::Status::applied&&continuation==0x5fbde&&r.a==c::I(0x5ff2e)*0x1000000&&!writes->size());
 std::cout<<"PASS native cache workspace, packed decode, joined preparation, restore, actual-ring budget and aging frontiers, full context, padding/lookahead, allocation failure, atomic rollback and zero allocations\n";
}
