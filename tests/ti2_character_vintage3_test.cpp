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
 namespace mg=virion::ti2::main_graph;namespace c=virion::ti2::character::vintage3;
 mg::Choice choice;choice.wrapper=0x5e6b0;choice.body=0x5e6b6;choice.portCount=4;choice.empty=true;choice.ports={0x980000,0x980000,0xa80000,0xa80000,0,0};assert(c::emptyTemplate(choice));
 auto bad=choice;bad.empty=false;assert(!c::emptyTemplate(bad));bad=choice;bad.wrapper++;assert(!c::emptyTemplate(bad));bad=choice;bad.body++;assert(!c::emptyTemplate(bad));bad=choice;bad.ports[1]++;assert(!c::emptyTemplate(bad));
 auto r=resources();auto s=setup();s.graph.characterSelector=3;assert(wo::admit(r,s)==wo::Status::applied);
 auto rejected=s;rejected.graph.character=wo::Branch::present;assert(wo::admit(r,rejected)==wo::Status::unsupportedCharacter);
 wo::Runtime runtime;wo::SingleOutputOwner output;assert(runtime.construct(r,s)==wo::Status::applied&&output.construct(r,s.single,{})==wo::Status::applied);
 wo::Stereo input{};input[0].fill(1000);input[1].fill(-2000);auto v=visit();wo::Result result;
 auto clone=runtime;auto outputClone=output;auto invalid=v;invalid.coefficients.values[0].address=0;assert(runtime.process(input,invalid,output,result)==wo::Status::missingCoefficient);wo::Result other;assert(runtime.process(input,v,output,result)==wo::Status::applied&&clone.process(input,v,outputClone,other)==wo::Status::applied&&result.words==other.words);
 auto invalidInput=input;invalidInput[1][63]=0x800000;const auto before=result.words;assert(runtime.process(invalidInput,v,output,result)==wo::Status::invalidInput&&result.words==before);auto wrongOwner=v;wrongOwner.generation++;assert(runtime.process(input,wrongOwner,output,result)==wo::Status::ownerMismatch&&result.words==before);
 auto drySetup=setup();wo::Runtime dry;wo::SingleOutputOwner dryOutput;assert(dry.construct(r,drySetup)==wo::Status::applied&&dryOutput.construct(r,drySetup.single,{})==wo::Status::applied);
 // Compare fresh explicit empty Vintage3 against the same established output
 // chain. No controls or resources are required by the original empty body.
 wo::Runtime fresh;wo::SingleOutputOwner freshOutput;assert(fresh.construct(r,s)==wo::Status::applied&&freshOutput.construct(r,s.single,{})==wo::Status::applied);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned j=0;j<1024;++j){for(unsigned i=0;i<64;++i){input[0][i]=int((j*7919u+i*17)&0xffffff)-8388608;input[1][i]=-input[0][i]-1;}assert(fresh.process(input,v,freshOutput,result)==wo::Status::applied&&dry.process(input,v,dryOutput,other)==wo::Status::applied&&result.words==other.words);wo::Stereo a,b;assert(freshOutput.finishEpoch(a)==wo::Status::applied&&dryOutput.finishEpoch(b)==wo::Status::applied&&a==b);}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 if(argc==2){std::ifstream f(argv[1],std::ios::binary);std::array<std::uint8_t,mg::Resources::byteSize>b{};assert(f.read(reinterpret_cast<char*>(b.data()),b.size())&&f.peek()==std::char_traits<char>::eof());auto original=mg::Resources::parse(b.data(),b.size());assert(original);mg::Plan p;p.owner=32;p.generation=1;for(unsigned i=0;i<7;++i){const auto module=mg::Module(i);const unsigned selector=i==1?5:i==5?3:0;p.selections[i]={module,selector,original->row(module).choices[selector]};}auto config=setup();config.filterbank.type=5*65536;assert(wo::bindPlan(p,config)==wo::Status::applied&&config.graph.characterSelector==3&&config.graph.character==wo::Branch::absent);auto saved=config;p.selections[5].choice.empty=false;assert(wo::bindPlan(p,config)!=wo::Status::applied&&config.graph.characterSelector==saved.graph.characterSelector);}
 std::cout<<"PASS Vintage3 exact empty template, plan admission, rollback/copy, 1024 retained exact output visits and zero allocations\n";
}
