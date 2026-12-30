#include "virion/ti2_filterbank_comb.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>
namespace r=virion::ti2_filterbank::comb;
static r::Resources fixture(){r::Resources r;r.exponential.fill(4194304);r.constants={-1000000,4000000,3000,7000000,32768};r.mix={0,8388607,6000000};r.rateWords={0,1};return r;}
int main(int argc,char** argv){auto resources=fixture();
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t> b((std::istreambuf_iterator<char>(f)),{});const auto r=r::Resources::parse(b.data(),b.size());assert(r);resources=*r;assert(!r::Resources::parse(nullptr,b.size()));assert(!r::Resources::parse(b.data(),b.size()-1));b.push_back(0);assert(!r::Resources::parse(b.data(),b.size()));b.pop_back();b[4]^=1;assert(!r::Resources::parse(b.data(),b.size()));}
 assert(resources.valid());r::RateContext rate{resources.rateWords[1],1840000};virion::ti2_filterbank::StoredControls raw{4*65536,0,0x400000,0x400000,0,0,0};
 const auto baseline=r::controls(resources,raw,rate);assert(baseline);auto ignored=raw;ignored.shapeLeft=-2147483647;ignored.shapeRight=2147483647;const auto same=r::controls(resources,ignored,rate);assert(same&&same->leftDelay==baseline->leftDelay&&same->feedback==baseline->feedback);
 for(auto* axis:{&raw.mix,&raw.frequency,&raw.resonance,&raw.slope}){const auto old=*axis;*axis=0x800000;assert(!r::controls(resources,raw,rate));*axis=old;}
 auto rings=std::make_unique<std::array<r::DelayOwner,2>>();for(auto& owner:*rings){owner.first.count=8192;owner.first.position=7;for(unsigned i=0;i<owner.first.count;++i)owner.first.words[i]=int(i)*257-1000000;}
 r::Owner owner;assert(owner.construct(*rings,{}));r::Owner unchanged=owner;
 std::array<std::array<int,2>,128> input{},output{},expected{};for(unsigned i=0;i<input.size();++i)input[i]={int(i)*1777-100000,-int(i)*899+70000};
 assert(owner.stage(resources,raw,rate,input.data(),output.data(),64,6,3));assert(owner.graph()->buffers()[0].first.position==7);owner.commit();assert(owner.graph()->buffers()[0].first.position==71);
 assert(unchanged.graph()->buffers()[0].first.position==7);
 // A staged visit may be discarded after a later output failure and retried.
 r::Owner retry=owner;raw.mix=0x700000;assert(owner.stage(resources,raw,rate,input.data(),output.data(),64,6,3));const auto staged=output;
 auto bad=raw;bad.slope=-1;assert(!owner.stage(resources,bad,rate,input.data(),output.data(),64,6,3));owner.commit();assert(owner.graph()->buffers()[0].first.position==71);
 assert(retry.stage(resources,raw,rate,input.data(),expected.data(),64,6,3));retry.commit();assert(owner.stage(resources,raw,rate,input.data(),output.data(),64,6,3));owner.commit();assert(output==expected&&output==staged);
 output.fill({17,-19});const auto sentinel=output;input[63][1]=0x800000;assert(!owner.stage(resources,raw,rate,input.data(),output.data(),64,6,3)&&output==sentinel);input[63][1]=0;
 assert(!owner.stage(resources,raw,rate,nullptr,output.data(),64,6,3));assert(!owner.stage(resources,raw,rate,input.data(),output.data(),63,6,3));assert(!owner.stage(resources,raw,rate,input.data(),output.data(),64,6,7));
 auto invalid=std::make_unique<std::array<r::DelayOwner,2>>(*rings);(*invalid)[1].secondPresent=true;(*invalid)[1].second.count=128;assert(!unchanged.construct(*invalid,{}));
 // Empty descriptors are supplied explicitly: original read clears its output,
 // records the current target and leaves its interpolation history unchanged.
 auto absent=std::make_unique<r::DelayOwner>();r::Reader reader{0,27};std::array<int,128> zero;zero.fill(99);assert(r::read(*absent,reader,256,64,6,zero.data(),zero.size()));for(unsigned i=0;i<64;++i)assert(zero[i]==0);assert(reader.previousDelay==256&&reader.previousOutput==27);
 const auto history=reader;zero.fill(99);assert(!r::read(*absent,reader,-1,64,6,zero.data(),zero.size())&&reader.previousOutput==history.previousOutput&&zero[0]==99);
 assert(r::write(*absent,zero.data(),64,zero.size()));
 // Retain the original counterexample: a one-wrap AGU leaves its supplied
 // second bank. A caller must provide the missing memory in a wider adapter.
 auto escaped=std::make_unique<r::DelayOwner>();escaped->first.count=32766;escaped->first.position=15490;escaped->secondPresent=true;escaped->second.count=4096;escaped->second.position=17;r::Reader escapedReader{4311400,-2014465};zero.fill(99);assert(!r::read(*escaped,escapedReader,256,64,6,zero.data(),zero.size())&&escapedReader.previousDelay==4311400&&zero[0]==99);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned test=0;test<1024;++test){raw.mix=test%7?int((test*337777u)&0x7fffff):0;raw.frequency=int((test*199999u)&0x7fffff);raw.resonance=int((test*155553u)&0x7fffff);raw.slope=int((test*777771u)&0x7fffff);rate.y43=resources.rateWords[test%2];assert(owner.stage(resources,raw,rate,input.data(),output.data(),64,6,3));owner.commit();}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS Comb4 resources,controls,recursive subvector scheduler,retained two-bank delays,transaction rollback,independent copies,empty descriptors and zero render allocations; Graph bytes="<<sizeof(r::Graph)<<" Owner bytes="<<sizeof(r::Owner)<<'\n';
}
