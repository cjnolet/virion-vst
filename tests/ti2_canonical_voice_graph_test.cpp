#include "virion/ti2_canonical_voice_graph.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <map>
namespace v=virion::ti2::canonical_voice_chain;
namespace g=virion::ti2::canonical_voice_graph;
int main(){
 const auto advance=[](unsigned at,int n,unsigned m){return dsp_lab::runtime::advanceDsp56300Address24(at,n,m,dsp_lab::runtime::AddressDirection::add);};
 const auto same=[](const v::Registers&a,const v::Registers&b){return a.r==b.r&&a.m==b.m&&a.n==b.n&&a.x0==b.x0&&a.x1==b.x1&&a.y0==b.y0&&a.y1==b.y1&&a.a==b.a&&a.b==b.b;};
 for(auto entry:{v::Entry::preparedSource,v::Entry::firstPass,v::Entry::additionalPass}){
  v::Registers initial;initial.m.fill(0xffffff);initial.m[6]=511;initial.r[6]=0xc00;initial.n[6]=2;
  unsigned reads=0,failAt=0;
  // Explicit synthetic zero-filled fixture; never a production read policy.
  const auto read=[&](v::Space s,unsigned at)->std::optional<v::Word>{
   if(++reads==failAt)return {};if(at>0xbffff)return {};
   if(s==v::Space::x){switch(at){case 0:return 0x72040;case 2:return 0x50;case 6:return 1;
    case 0x7205f:case 0x72061:return 0x50238;case 0x72060:return 0x50201;case 0x72062:return 0x5021d;case 0x72063:return 0x200000;case 0x72064:return 0x502e6;
    case 0x50177:return 0x565a00;case 0x50178:return 0x5e5a00;case 0x1f50:return 0x80000;case 0x1f51:return 0x82000;case 0x46d02:return 0xbe8;case 0x46d04:return 0xbf7;case 0x545fd:return 1;}}
   else{if(at>=0xc00&&at<0xe00)return int(at-0xd00)*12345;switch(at){case 0x721c6:return 0x40000;case 0:return 0x721a9;case 2:return 0x45c80;case 0x721c8:case 0x721ca:return 0x46af4;
    case 0x4856c:return 512;case 0x4856d:return 511;case 0x4856e:return 256;case 0x4856f:return 9;case 0x55fda:return 9;case 0x55fd9:return 512;}}
   return 0;
  };
  // The larger ordered log is a serial-store oracle for journal composition.
  // Firmware differential qualification separately validates the DSP itself.
  dsp_lab::runtime::FixedWriteJournal<v::Word,unsigned,32768> ordered;
  v::Journal writes;
  const auto key=[](v::Space space,unsigned at){return virion::ti2::wave_cache::key(space,at);};
  assert(ordered.stage(key(v::Space::y,0xc00),12345)&&writes.stage(key(v::Space::y,0xc00),12345));
  assert(ordered.stage(0x80000,4321)&&writes.stage(0x80000,4321)); // external X/Y alias
  auto expected=initial;v::Result returned;
  assert(v::process(entry,expected,read,ordered,returned,advance)==v::Status::applied);
  assert(ordered.size()>8192); // the original fixed ordered journal cannot hold this pass
  auto rejected=initial;v::Journal bounded;v::Result preserved{19,true};
  assert(v::process(entry,rejected,read,bounded,preserved,advance)==v::Status::capacity&&same(rejected,initial)&&!bounded.size()&&preserved.nextEntry==19);
  auto q=initial;g::Result result;
  reads=0;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  const auto status=g::audio(g::Entry(unsigned(entry)),q,read,writes,result,advance);
  allocation_probe::trackAllocations=false;
  assert(status==g::Status::applied&&!allocation_probe::allocations&&same(q,expected)&&result.nextEntry==returned.nextEntry);
  const auto total=reads;assert(writes.size()<ordered.size());
  std::cout<<"entry="<<std::hex<<unsigned(entry)<<std::dec<<" ordered_stores="<<ordered.size()<<" final_stores="<<writes.size()<<"\n";
  std::map<unsigned,int> image;
  for(unsigned i=0;i<ordered.size();++i){const auto&e=*ordered.at(i);image[e.address]=e.value;}
  for(const auto&e:image)assert(writes.latest(e.first)==e.second);
  assert(writes.at(0)->address==key(v::Space::y,0xc00)&&writes.at(0)->value==12345&&writes.at(1)->value==4321);
  for(unsigned missing:{1u,total/2,total}){
   q=initial;reads=0;failAt=missing;writes.clear();assert(writes.stage(0x80000,4321));g::Result untouched{17,99,true};
   assert(g::audio(g::Entry(unsigned(entry)),q,read,writes,untouched,advance)==g::Status::missingWord&&same(q,initial)&&writes.size()==1&&writes.at(0)->value==4321&&untouched.nextEntry==17&&untouched.callbacks==99&&untouched.returned);
  }
  failAt=0;writes.clear();for(unsigned i=0;i<8192;++i)assert(writes.stage(0x90000+i,0));q=initial;g::Result untouched{19,77,true};
  assert(g::audio(g::Entry(unsigned(entry)),q,read,writes,untouched,advance)==g::Status::capacity&&same(q,initial)&&writes.size()==8192&&untouched.nextEntry==19&&untouched.callbacks==77&&untouched.returned);
 }
 std::cout<<"PASS 512-frame graph audio RAM image versus complete ordered stores, prefix/alias forwarding, atomic rollback and zero allocations\n";
}
