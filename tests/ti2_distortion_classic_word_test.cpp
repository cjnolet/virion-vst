#include "virion/ti2_distortion_classic_word.hpp"
#include "allocation_probe.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace c=virion::ti2::distortion_classic_word;
int main(int argc,char** argv){
 assert(argc==1||argc==2);
 std::optional<c::Resources> r=distortion_native_fixture::legacy();
 if(argc==2){
  std::ifstream file(argv[1],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(file)),{});
  r=c::Resources::parse(bytes.data(),bytes.size());assert(r&&r->valid());assert(!c::Resources::parse(bytes.data(),bytes.size()-1));
  auto damaged=bytes;damaged[4]=99;assert(!c::Resources::parse(damaged.data(),damaged.size()));
 }
 assert(r&&r->valid());assert(!c::Resources::parse(nullptr,0));
 const c::RawControls raw{0x200000,0x400000};assert(!c::controls(*r,0,raw));assert(!c::controls(*r,5,raw));assert(!c::controls(*r,1,{0x800000,0}));assert(!c::controls(*r,1,{0,-0x800001}));
 assert(c::legacyOwner(0,0,0)->selector==0);for(unsigned i=0;i<4;++i)assert(c::legacyOwner(0x1453e4+4*int(i),1,2)->selector==i+1);assert(!c::legacyOwner(1,0,0)&&!c::legacyOwner(0x3453f4,0,0)&&!c::legacyOwner(0x453e4,0,0));
 std::array<std::array<int,64>,2> words{};for(unsigned i=0;i<64;++i){words[0][i]=int(i)*7777;words[1][i]=-int(i)*17171;}
 const auto before=words;auto copy=*r;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(c::processLegacy(*r,1,raw,words));auto replay=before;assert(c::processLegacy(copy,1,raw,replay)&&replay==words);
 auto failed=before;failed[1][63]=0x800000;const auto invalid=failed;assert(!c::processLegacy(*r,1,raw,failed)&&failed==invalid);
 failed=before;auto missing=*r;missing.initialized[0].fill(0);missing.curve[0].fill(0);assert(!c::processLegacy(missing,1,raw,failed)&&failed==before);
 auto cword=c::controls(*r,1,raw);assert(cword);assert(!c::process(*r,1,{-1,1},0));assert(!c::process(*r,1,{513,1},0));assert(!c::process(*r,1,{1,0x800000},0));
 std::array<std::array<int,128>,2> large{};assert(c::processLegacy(*r,4,raw,large));
 std::array<std::array<int,3>,2> odd{};assert(!c::processLegacy(*r,1,raw,odd));
 for(unsigned i=0;i<1024;++i){replay=before;assert(c::processLegacy(*r,1,raw,replay));}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 assert(c::processLegacy(copy,2,raw,replay));assert(copy.curve==r->curve&&copy.initialized==r->initialized);
 std::cout<<(argc==1?"Synthetic native fixture: ":"Explicit original resource: ")<<"PASS primary distortion loader/validity, exact resource-copy replay, missing-word/invalid-input rollback and zero allocations\n";
}
