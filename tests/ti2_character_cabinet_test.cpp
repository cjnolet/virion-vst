#include "virion/ti2_word_output_runtime.hpp"
#include "virion/ti2_word_output_plan.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
#include <fstream>
#include <memory>
#include <vector>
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
int main(int argc,char**argv){
 namespace c=virion::ti2::character::cabinet;
 c::Resources tables;tables.denominator.resonance.fill(-0x100000);tables.denominator.frequency.fill(0x200000);tables.denominator.rateWords={1,2};tables.amountLow=-0x100000;tables.amountHigh=0x400000;tables.gain=0x400000;tables.resonance=0x300000;tables.frequency=0x100000;tables.tuneLow=0x10000;tables.tuneHigh=0x600000;
 if(argc>=2){std::ifstream f(argv[1],std::ios::binary);std::vector<std::uint8_t>b((std::istreambuf_iterator<char>(f)),{});auto r=c::Resources::parse(b.data(),b.size());assert(r);tables=*r;assert(!c::Resources::parse(b.data(),b.size()-1));b.push_back(0);assert(!c::Resources::parse(b.data(),b.size()));b.pop_back();b[4]^=1;assert(!c::Resources::parse(b.data(),b.size()));}
 assert(tables.valid()&&!c::Resources::parse(nullptr,0));
 assert(!c::controls(tables,-1,0,0)&&!c::controls(tables,0,0x800000,0));
 c::Graph graph;assert(!graph.begin({},64,6)&&!graph.step({1,2}));assert(graph.construct());
 auto control=c::controls(tables,0,0,tables.denominator.rateWords[1]);assert(control);assert(!graph.begin(*control,1,6)&&!graph.begin(*control,64,9));
 assert(graph.begin(*control,64,6));assert(!graph.construct()&&!graph.begin(*control,64,6));const auto frozen=graph.firstHistory();assert(!graph.step({1,0x800000}));assert(graph.firstHistory()[0].input1==frozen[0].input1);
 for(unsigned i=0;i<64;++i)assert(graph.step({int(i)*37,-int(i)*71}));assert(!graph.active()&&!graph.step({1,2}));
 auto r=resources();r.characterCabinet=tables;auto s=setup();s.graph.character=wo::Branch::present;s.graph.characterSelector=8;s.characterCabinet=c::ReceiverControls{0x7fffff,0x7fffff};s.rateWord=tables.denominator.rateWords[1];assert(wo::admit(r,s)==wo::Status::applied);
 auto missing=r;missing.characterCabinet.reset();assert(wo::admit(missing,s)==wo::Status::missingResource);auto bad=s;bad.characterCabinet.reset();assert(wo::admit(r,bad)==wo::Status::invalidInput);bad=s;bad.rateWord^=1;assert(wo::admit(r,bad)==wo::Status::invalidInput);
 wo::Runtime runtime;wo::SingleOutputOwner output;assert(runtime.construct(r,s)==wo::Status::applied&&output.construct(r,s.single,{})==wo::Status::applied);
 wo::Stereo input{};input[0].fill(1000);input[1].fill(-2000);auto visit1=visit();visit1.characterCabinet=*s.characterCabinet;wo::Result result;
 assert(runtime.process(input,visit1,output,result)==wo::Status::applied);auto clone=runtime;auto outputClone=output;const auto prior=runtime.cabinetGraph().firstHistory();auto invalid=visit1;invalid.characterCabinet->amount=-1;assert(runtime.process(input,invalid,output,result)==wo::Status::invalidInput&&runtime.cabinetGraph().firstHistory()[0].input1==prior[0].input1);
 // Fail after Cabinet has processed its full vector, then compare retry with
 // an untouched value-copy transaction. No histories/output may commit early.
 invalid=visit1;invalid.coefficients.values[0].address=0;assert(runtime.process(input,invalid,output,result)==wo::Status::missingCoefficient);wo::Result other;assert(runtime.process(input,visit1,output,result)==wo::Status::applied&&clone.process(input,visit1,outputClone,other)==wo::Status::applied&&result.words==other.words);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned j=0;j<1024;++j){visit1.characterCabinet->amount=int((j*7919u)&0x7fffff);visit1.characterCabinet->tune=int((j*133327u)&0x7fffff);assert(runtime.process(input,visit1,output,result)==wo::Status::applied);wo::Stereo main;assert(output.finishEpoch(main)==wo::Status::applied);}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 if(argc==3){namespace mg=virion::ti2::main_graph;std::ifstream f(argv[2],std::ios::binary);std::array<std::uint8_t,mg::Resources::byteSize>b{};assert(f.read(reinterpret_cast<char*>(b.data()),b.size())&&f.peek()==std::char_traits<char>::eof());const auto original=mg::Resources::parse(b.data(),b.size());assert(original);mg::Plan concrete;concrete.owner=32;concrete.generation=1;for(unsigned i=0;i<7;++i){const auto module=mg::Module(i);const unsigned selector=i==1?5:i==5?8:0;concrete.selections[i]={module,selector,original->row(module).choices[selector]};}auto configuration=setup();configuration.filterbank.type=5*65536;assert(wo::bindPlan(concrete,configuration)==wo::Status::applied&&configuration.graph.characterSelector==8);}
 std::cout<<"PASS Speaker Cabinet controls, retained parallel histories, runtime rollback/copy and zero allocations\n";
}
