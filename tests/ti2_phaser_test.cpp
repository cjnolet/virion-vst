#include "virion/ti2_phaser.hpp"
#include "virion/ti2_phaser_import.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <vector>
namespace p=virion::ti2_phaser;
static void store(std::vector<std::uint8_t>& b,unsigned at,std::uint32_t w,unsigned n){for(unsigned j=0;j<n;++j)b[at+j]=std::uint8_t(w>>(j*8));}
int main(){
    // Public fixtures are synthetic; no original resource bytes.
    std::vector<std::uint8_t> bytes(p::words::Tables::byteSize);
    for(unsigned i=0;i<8;++i)store(bytes,i*4,p::words::Tables::header[i],4);
    for(unsigned i=0;i<128;++i){store(bytes,32+(257+i)*3,78+i*8,3);store(bytes,32+(385+i)*3,0x200000,3);store(bytes,32+(513+i)*3,0x400000,3);}
    store(bytes,32+641*3,0x400000,3);store(bytes,32+642*3,std::uint32_t(-0x200000),3);
    for(unsigned i=0;i<10;++i)store(bytes,32+(644+i)*3,128+i*16,3);
    auto tables=p::words::Tables::parse(bytes.data(),bytes.size());assert(tables);
    assert(p::eligible(true,false,false,48000,&*tables));
    for(double rate:{44100.,96000.,47999.})assert(!p::eligible(true,false,false,rate,&*tables));
    assert(!p::eligible(false,false,false,48000,&*tables));assert(!p::eligible(true,true,false,48000,&*tables));assert(!p::eligible(true,false,true,48000,&*tables));assert(!p::eligible(true,false,false,48000,nullptr));
    p::State a,b; p::VectorPlan plan,other;
    p::words::RawControls raw{42,80,64,37,127,96,5};
    assert(!p::beginVector(nullptr,true,raw,a,plan));assert(!p::beginVector(&*tables,false,raw,a,plan));assert(a.phase==0);
    std::array<p::words::Vector,2> input{},output{},expected{};
    for(unsigned n=0;n<64;++n){input[0][n]=int(n*7919)-123456;input[1][n]=int(n*1213)-789123;}
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned vector=0;vector<64;++vector){
        raw.feedback=vector%3==0?96:vector%3==1?64:0;raw.stage=vector%6;raw.mix=vector%128;
        assert(p::beginVector(&*tables,true,raw,a,plan));assert(p::beginVector(&*tables,true,raw,b,other));
        p::process(input,output,plan,a);
        // Explicit splits3/17/1/43 retain absolute index, no new phase tick.
        unsigned at=0;for(unsigned count:{3u,17u,1u,43u})for(unsigned i=0;i<count;++i,++at){auto y=p::step({input[0][at],input[1][at]},at,other,b);expected[0][at]=y[0];expected[1][at]=y[1];}
        assert(output==expected && a.phase==b.phase);
    }
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    const auto retained=a.highpass[0];raw.feedback=64;
    assert(p::beginVector(&*tables,true,raw,a,plan));p::process(input,output,plan,a);
    assert(a.highpass[0].previousInput==retained.previousInput && a.highpass[0].previousOutput==retained.previousOutput);
    // Raw Mix0 cannot itself suppress caller-admitted/matrix-controlled work.
    raw.mix=0;auto phase=a.phase;assert(p::beginVector(&*tables,true,raw,a,plan));assert(a.phase!=phase);
    phase=a.phase;assert(!p::beginVector(&*tables,false,raw,a,plan));assert(a.phase==phase);
    a.reset();b.reset();assert(a.phase==0 && a.highpass[0].previousInput==0);
    // Audit all actual importer carriers, including irreversible sanitization.
    // No inverse can recover every raw Frequency from EffectsSettings alone.
    std::array<double,128> frequency{};
    for(unsigned rawValue=0;rawValue<128;++rawValue){
        virion::VirusSingle source;source.parameterCount=512;
        source.parameters[212]=5;source.parameters[213]=rawValue;source.parameters[214]=rawValue;source.parameters[215]=rawValue;source.parameters[216]=rawValue;source.parameters[217]=rawValue;source.parameters[218]=rawValue;
        const auto imported=virion::importVirusSingle(source);
        const auto snapshot=p::rawControls(imported.source);
        assert(snapshot.frequency==rawValue && snapshot.depth==rawValue && snapshot.spread==rawValue && snapshot.rate==rawValue && snapshot.mix==rawValue && snapshot.feedback==rawValue && snapshot.stage==5);
        const auto fx=imported.patch.effects;
        assert(unsigned(std::llround(fx.phaserMix*127))==rawValue);
        assert(unsigned(std::llround(std::log(fx.phaserRateHz/.01)/std::log(2000.)*127))==rawValue);
        assert(unsigned(std::llround(fx.phaserDepth*127))==rawValue);
        assert(unsigned(std::llround(fx.phaserFeedback/.95*64+64))==rawValue);
        assert(unsigned(std::llround(fx.phaserSpread*127))==rawValue);
        frequency[rawValue]=fx.phaserFrequencyHz;
    }
    unsigned unique=0;for(unsigned i=0;i<128;++i){bool once=true;for(unsigned j=0;j<i;++j)if(frequency[j]==frequency[i])once=false;if(once)++unique;}
    assert(unique<128);assert(frequency[127]==18000);
    std::cout<<"PASS caller-admitted word composition, split/rate/profile/reset/allocation/HP-retention; importer128 axes; frequency unique="<<unique<<"/128 (raw snapshot required)\n";
}
