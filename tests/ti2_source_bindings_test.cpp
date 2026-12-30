#include "virion/ti2_source_binding_resources.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace b=virion::ti2::source_bindings;
static std::vector<std::uint8_t> fixture(){
 constexpr std::array<unsigned,8> wrappers{{0x567d3,0x569f9,0x567ea,0x56814,0x5685f,0x568ed,0x568a2,0x56973}},masks{{0x1000,0x1017,0x1f0b,0x1f8f,0x1f4b,0x1feb,0x1f4b,0x1feb}};
 std::vector<std::uint8_t> bytes;const auto put=[&](unsigned v){for(unsigned i=0;i<4;++i)bytes.push_back(std::uint8_t(v>>(8*i)));};for(auto v:std::array<unsigned,8>{{0x42445356,1,8,13,0x567c9,7,0x57da5,0x57dc4}})put(v);
 for(unsigned model=0;model<8;++model){const unsigned body=wrappers[model]+5;put(model);put(wrappers[model]);put(body);for(unsigned i=0;i<13;++i)put((i==12?0xa80000u:i==10?0x980000u:0x900000u)|((masks[model]&(1u<<i))?body+i:0u));}return bytes;
}
static bool same(b::Registers a,b::Registers c){return a.r1==c.r1&&a.r2==c.r2&&a.r3==c.r3&&a.r4==c.r4;}
static bool same(const b::Journal& a,const b::Journal& c){if(a.size()!=c.size())return false;for(std::size_t i=0;i<a.size();++i)if(a.at(i)->address!=c.at(i)->address||a.at(i)->value!=c.at(i)->value)return false;return true;}
int main(int argc,char**argv){assert(argc==1||argc==2);auto bytes=fixture();if(argc==2){std::ifstream f(argv[1],std::ios::binary);bytes.assign(std::istreambuf_iterator<char>(f),{});}const auto resources=b::Resources::parse(bytes.data(),bytes.size());assert(resources&&resources->valid()&&!resources->source(8));
 assert(!b::Resources::parse(nullptr,bytes.size()));for(unsigned i=0;i<bytes.size();++i)assert(!b::Resources::parse(bytes.data(),i));for(unsigned i=0;i<bytes.size();++i){auto bad=bytes;bad[i]^=1;assert(!b::Resources::parse(bad.data(),bad.size()));}auto extended=bytes;extended.push_back(0);assert(!b::Resources::parse(extended.data(),extended.size()));
 constexpr unsigned base=0x57000,end=0x78000;std::vector<b::Word> memory(end-base);const auto read=[&](unsigned at)->std::optional<b::Word>{if(at<base||at>=end)return {};return memory[at-base];};const auto writable=[&](unsigned at){return at>=base&&at<end;};
 const auto put=[&](unsigned at,b::Word value){memory[at-base]=value;};
 for(unsigned model=0;model<8;++model)for(unsigned symbolic=0;symbolic<2;++symbolic){
  std::fill(memory.begin(),memory.end(),0);put(b::pointer57DA3,0x70000);for(unsigned i=0;i<13;++i)put(0x71000+i,b::stored((symbolic?0xa80000u:0)|unsigned(0x75000+i)));
  b::Journal journal;b::Registers r{0,0,0x73000,0x71000};const auto original=memory;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
  assert(b::beginSource(*resources,model,read,writable,journal,r,1)==b::Status::applied&&memory==original&&r.r4==resources->source(model)->body+13);
  auto copied=journal;const auto copiedRegisters=r;assert(b::beginSource(*resources,8,read,writable,journal,r,1)==b::Status::invalidInput&&same(copied,journal)&&same(r,copiedRegisters));
  for(unsigned i=0;i<13;++i)assert(journal.stage(0x73000+i,resources->source(model)->ports[i]));assert(journal.stage(0x7300d,0x1f03));r.r3+=14;
  assert(b::finish(read,writable,journal,r)==b::Status::applied&&r.r4==0x7100d&&memory==original);
  b::Access<decltype(read),decltype(writable)> view(read,writable,journal);assert(*view.read(b::pointer57DA3)==0x70000&&*view.read(0x7300d)==0x1f03);
  for(unsigned i=0;i<13;++i){const auto port=b::bits(resources->source(model)->ports[i]);const auto expected=!(port&0x7ffffu)?b::stored(port):symbolic?b::stored((port&0xf80000u)|(0x75000+i)):b::Word(0x75000+i);assert(*view.read(0x73000+i)==expected);}
  allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 }
 // Missing actual storage, late capacity exhaustion and malformed frames leave
 // both pointer state and every previously staged word intact.
 put(b::pointer57DA3,0x70000);b::Registers r{13,0x70080,0x73000,0x71000};for(unsigned i=0;i<13;++i)put(0x70080+i,b::stored(0x957000+i));b::Journal journal;assert(journal.stage(0x77fff,101));auto held=journal;auto registers=r;
 const auto denied=[&](unsigned at){return writable(at)&&at!=0x70005;};assert(b::push(read,denied,journal,r,1)==b::Status::missingMemory&&same(journal,held)&&same(r,registers));assert(b::push(read,writable,journal,r,0)==b::Status::invalidInput&&same(journal,held));
 b::Journal full;for(unsigned i=0;i<full.capacity()-2;++i)assert(full.stage(0x77000,b::Word(i)));held=full;assert(b::push(read,writable,full,r,1)==b::Status::capacity&&same(full,held)&&same(r,registers));
 put(b::pointer57DA3,0x70004);put(0x70003,0x70000);put(0x70000,0x71000);put(0x70001,0x73000);put(0x70002,65);held=journal;assert(b::finish(read,writable,journal,r)==b::Status::invalidInput&&same(journal,held)&&same(r,registers));
 put(b::pointer57DA3,0x70000);put(0x72000,0x7fffff);put(0x72001,1);put(0x72100,0x72000);put(0x72101,0x72001);put(0x72102,0x567c9);r={0,0,0x73000,0x72100};journal.clear();b::Selection selected;
 assert(b::dispatchSource(*resources,read,writable,journal,r,1,selected)==b::Status::applied&&selected.model==7&&selected.wrapper==0x56973);journal.clear();put(0x72001,0);r={0,0,0x73000,0x72100};assert(b::dispatchSource(*resources,read,writable,journal,r,1,selected)==b::Status::applied&&selected.model==0);journal.clear();put(0x72000,-1);r={0,0,0x73000,0x72100};assert(b::dispatchSource(*resources,read,writable,journal,r,1,selected)==b::Status::applied&&selected.model==0);journal.clear();put(0x72001,1);r={0,0,0x73000,0x72100};const auto beforeSelection=selected;assert(b::dispatchSource(*resources,read,writable,journal,r,1,selected)==b::Status::invalidInput&&journal.size()==0&&selected.model==beforeSelection.model&&r.r4==0x72100);
 for(unsigned value:std::array<unsigned,6>{{0,1,7,8,0xffff,0x10000}}){journal.clear();put(0x72000,b::Word(value));r={0,0,0x73000,0x72100};assert(b::dispatchSource(*resources,read,writable,journal,r,1,selected)==b::Status::applied&&selected.model==std::min(value>=0x10000?value>>16:value,7u));}
 std::cout<<(argc==1?"Synthetic contract fixture; ":"Authenticated resource fixture; ")<<"PASS source model0–7 binding resources, literal positive immediates, symbolic tag rules, atomic failure/copy and zero allocations\n";
}
