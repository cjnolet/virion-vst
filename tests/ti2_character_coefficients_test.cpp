#include "virion/ti2_character_coefficients.hpp"
#include <array>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <vector>
namespace character=virion::ti2::character;
namespace {
void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
std::vector<std::uint8_t> fixture(unsigned rate=48000){
 std::vector<std::uint8_t> bytes(character::FixedCoefficientBank::byteSize);
 const auto store=[&](std::size_t at,std::uint32_t value,unsigned count){for(unsigned i=0;i<count;++i)bytes[at+i]=std::uint8_t(value>>(8*i));};
 const std::array<unsigned,8> header{{0x43464856,1,rate,1,5,3,5,0}};
 for(unsigned i=0;i<8;++i)store(i*4,header[i],4);
 std::size_t at=32;
 for(unsigned selector:character::FixedCoefficientBank::selectors){
  const auto topology=*character::fixedTopology(selector);
  for(unsigned section=0;section<3;++section)for(unsigned tap=0;tap<5;++tap){const auto word=section<topology.sections && tap==0?0x200000u:0u;store(at,word,3);at+=3;}
  store(at,selector==6?0x400000:0,3);at+=3;
 }
 return bytes;
}
}
int main(int argc,char** argv){
 check(argc==1 || argc==2,"optional private bank path");
 auto bytes=fixture();
 if(argc==2){std::ifstream file(argv[1],std::ios::binary);bytes.assign(std::istreambuf_iterator<char>(file),{});}
 const auto parsed=character::FixedCoefficientBank::parse(bytes.data(),bytes.size());check(bool(parsed),"valid bank parses");
 const auto& bank=*parsed;check(bank.valid(),"parsed bank validates");
 for(unsigned selector:character::FixedCoefficientBank::selectors)check(bank.profile(selector)!=nullptr,"all five fixed profiles accessible");
 for(unsigned selector:{0u,3u,7u,8u,9u,127u})check(bank.profile(selector)==nullptr,"other selectors not substituted");
 check(!character::FixedCoefficientBank::parse(nullptr,bytes.size()),"null data rejected");
 check(!character::FixedCoefficientBank::parse(bytes.data(),bytes.size()-1),"truncation rejected");
 auto trailing=bytes;trailing.push_back(0);check(!character::FixedCoefficientBank::parse(trailing.data(),trailing.size()),"trailing bytes rejected");
 for(unsigned offset:{0u,4u,8u,12u,16u,20u,24u,28u}){
  auto bad=bytes;for(unsigned j=0;j<4;++j)bad[offset+j]=0xff;
  check(!character::FixedCoefficientBank::parse(bad.data(),bad.size()),"invalid header rejected");
 }
 auto unused=bytes;unused[32+2*5*3]=1;check(!character::FixedCoefficientBank::parse(unused.data(),unused.size()),"unused stage data rejected");
 auto unusedFirst=bytes;unusedFirst[32+16*3+5*3+3*3]=1;check(!character::FixedCoefficientBank::parse(unusedFirst.data(),unusedFirst.size()),"unused first-order taps rejected");
 auto unusedGain=bytes;unusedGain[32+15*3]=1;check(!character::FixedCoefficientBank::parse(unusedGain.data(),unusedGain.size()),"unexpected gain rejected");
 std::string contents(bytes.begin(),bytes.end());std::istringstream input(contents);check(bool(character::loadFixedCoefficients(input)),"bounded stream loader");
 std::istringstream extra(contents+"x");check(!character::loadFixedCoefficients(extra),"stream trailing data rejected");
 std::istringstream shortInput(contents.substr(0,contents.size()-1));check(!character::loadFixedCoefficients(shortInput),"stream truncation rejected");
 auto other=fixture(44100);check(bool(character::FixedCoefficientBank::parse(other.data(),other.size())),"independent44100 resource format");
 auto zeroRate=bytes;for(unsigned j=0;j<4;++j)zeroRate[12+j]=0;check(!character::FixedCoefficientBank::parse(zeroRate.data(),zeroRate.size()),"zero rate word rejected");
 auto invalid=bank;invalid.profiles[0].sections[0][0]=0x800000;check(!invalid.valid(),"out-of-range signed word rejected");
 std::cout<<"PASS: fixed Character private bank, selectors, typed words, exact bounds and malformed resources\n";
}
