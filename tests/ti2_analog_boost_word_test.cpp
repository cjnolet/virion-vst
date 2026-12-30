#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_word_output_plan.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <memory>
namespace wo=virion::ti2::word_output;
namespace pm=virion::ti2::postmix;
static wo::Resources resources() {
    wo::Resources r;r.volume.hasSustainSlope=true;
    for(unsigned i=0;i<33;++i) {
        r.volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);
        r.postmix.master[i]=int(std::int64_t(i)*8388607/32);
    }
    r.postmix.descriptorCount=2;
    r.postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};
    r.postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};
    for(auto& route:r.postmix.route)route={0x451ec4,0,1};
    return r;
}
static wo::Setup setup() {
    wo::Setup s;s.sampleRate=48000;s.owner=32;s.generation=1;
    s.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,
             wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,wo::Branch::absent,0};
    s.highpass={4194304,0,0};
    s.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},
        {false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};
    return s;
}
static wo::Visit visit() {
    wo::Visit v;v.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{0,0,0,0,0};v.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};v.owner=32;v.generation=1;v.commonGain=0x400000;
    v.silence.countdown=1;v.program.voices=1;v.program.deadline=0x33ae;v.program.reload=0x33ae;
    v.patchVolumeCoordinate=0x500000;v.decrement=64;
    v.coefficients.values[0]={0x520b7,0};return v;
}
int main(){
 namespace ab=virion::ti2::analog_boost_word;
 ab::Resources tables;tables.filter.curve.fill(0x100000);tables.shape.fill(0);tables.tuneLow=0x10000;tables.tuneHigh=0x20000;tables.filter.rateWords={1,2};
 assert(tables.valid());assert(!ab::Resources::parse(nullptr,0));
 std::array<std::uint8_t,ab::Resources::byteSize> payload{};const std::array<unsigned,8> header{{0x57424156,1,65,0x46d2c,0x57c8d,0x57cdf,225,226}};
 for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j)payload[4*i+j]=std::uint8_t(header[i]>>(8*j));
 assert(!ab::Resources::parse(payload.data(),payload.size())); // inner HP header must also qualify

 ab::Owner model;assert(model.receive(225,0));assert(model.receive(226,32768));assert(model.visit(tables,2));assert(!model.active());
 assert((model.process({123,-456})==std::array<ab::Word,2>({123,-456})));
 assert(model.receive(225,0x7f0000));assert(model.visit(tables,2));assert(model.active());
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<1024;++i){assert(model.receive(225,i*99));assert(model.visit(tables,2));model.process({123456,-345678});}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 assert(model.receive(225,0)&&model.visit(tables,2)&&model.active());model.process({777,888});
 auto history=model.history();assert(model.visit(tables,2)&&!model.active());assert(model.history()[0].previousInput==history[0].previousInput);
 assert(!model.receive(225,-1)&&!model.receive(225,0x800000)&&!model.receive(224,0));
 assert(model.receive(225,0x7fffff)&&model.receive(226,0x7fffff)&&model.visit(tables,2));
 auto r=resources();auto s=setup();s.graph.character=wo::Branch::present;s.graph.characterSelector=0;s.rateWord=2;s.analogBoost=ab::Controls{0x7f0000,0x400000};
 assert(wo::admit(r,s)==wo::Status::missingResource);r.analogBoost=tables;assert(wo::admit(r,s)==wo::Status::applied);
 auto bad=s;bad.rateWord=3;assert(wo::admit(r,bad)==wo::Status::invalidInput);bad=s;bad.analogBoost.reset();assert(wo::admit(r,bad)==wo::Status::invalidInput);
 wo::Runtime runtime;wo::SingleOutputOwner output;assert(runtime.construct(r,s)==wo::Status::applied&&output.construct(r,s.single,{})==wo::Status::applied);
 wo::Stereo input{};input[0].fill(1000);input[1].fill(-2000);auto v=visit();wo::Result result;v.analogBoost=*s.analogBoost;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(runtime.process(input,v,output,result)==wo::Status::applied);assert(runtime.analogBoostOwner().active());
 const auto previous=runtime.analogBoostOwner().previousAmount();v.analogBoost->amount=-1;assert(runtime.process(input,v,output,result)==wo::Status::invalidInput);assert(runtime.analogBoostOwner().previousAmount()==previous);
 v.analogBoost->amount=0;assert(runtime.process(input,v,output,result)==wo::Status::applied&&runtime.analogBoostOwner().active());assert(runtime.process(input,v,output,result)==wo::Status::applied&&!runtime.analogBoostOwner().active());
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 std::cout<<"PASS Analog Boost continuous controls, retained guard/history, atomic runtime admission and zero allocations\n";
}
