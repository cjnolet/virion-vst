#include "virion/ti2_main_highpass_output.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace hp=virion::ti2::main_highpass;
int main() {
 hp::Resources tables;
 tables.curve.fill(0);tables.curve[0]=4194304;tables.curve[1]=2097152;
 tables.curve[129]=1;tables.curve[130]=3;
 tables.loaderCutoff4F0BC=-3000000;tables.loaderUnity1F04=8388607;
 tables.rateWords={{1000000,2000000}};
 const auto low=hp::produce(tables,{-1,8388607,0});assert(low);
 assert(low->tableIndex==0&&low->fractionQ23==0);
 assert(low->coefficients.b0==4194303&&low->coefficients.b1==-4194304&&low->coefficients.feedback==4194303);
 const auto half=hp::produce(tables,{32768,8388607,0});assert(half&&half->tableIndex==0&&half->fractionQ23==4194304);
 assert(half->coefficients.b0==3145727&&half->coefficients.b1==-3145728&&half->coefficients.feedback==3145726);
 hp::Producer owner;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned n=0;n<256;++n)assert(owner.publish(tables,{hp::Word(n*32768),8388607,-2000000}));
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 const auto old=owner.current()->coefficients;
 assert(!owner.publish(tables,{8388608,0,0}));assert(owner.current()->coefficients.b0==old.b0);
 auto setup=virion::ti2::word_output::Setup{};setup.sampleRate=48000;
 auto source=hp::loaderSources(tables,48000);assert(source&&hp::bind(tables,*source,setup));
 assert(setup.highpass.b0==low->coefficients.b0);
 auto wrong=*source;wrong.rate43=1;assert(!hp::bind(tables,wrong,setup)&&setup.highpass.b0==low->coefficients.b0);
 assert(!hp::loaderSources(tables,48001));
 tables.curve[0]=8388608;assert(!owner.publish(tables,*source));
 assert(!hp::Resources::parse(nullptr,0));
 std::array<std::uint8_t,hp::Resources::byteSize> payload{};
 const std::array<unsigned,8> header{{0x50484d56,1,258,2,0x4f0bc,0x1f04,0x594a8,0x594cd}};
 for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)payload[4*i+j]=std::uint8_t(header[i]>>(8*j));
 payload[32]=255;payload[33]=255;payload[34]=127;
 auto parsed=hp::Resources::parse(payload.data(),payload.size());assert(parsed&&parsed->curve[0]==8388607);
 assert(!hp::Resources::parse(payload.data(),payload.size()-1));
 payload[0]^=1;assert(!hp::Resources::parse(payload.data(),payload.size()));
 std::cout<<"PASS MAIN HP raw source law, interpolation/floor asymmetry, atomic publish, typed output binding and no allocation\n";
}
