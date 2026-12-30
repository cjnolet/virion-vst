#include "virion/ti2_character_widener.hpp"
#include "virion/ti2_word_output_runtime.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
namespace w=virion::ti2::character_widener;
namespace wo=virion::ti2::word_output;
static w::Resources tables(){w::Resources r;r.denominator.resonance.fill(-0x100000);r.denominator.frequency.fill(0x200000);r.denominator.rateWords={1,2};r.resonance=0x400000;r.tuneBase=0x8691c;r.tuneStep=0x100000;r.gain={0x7fffff,-0x800000};return r;}
static void outputTest(w::Resources r) {
 auto resources=std::make_unique<wo::Resources>();resources->characterWidener=r;resources->volume.hasSustainSlope=true;
 for(unsigned i=0;i<33;++i){resources->volume.sustain[i]=int(std::int64_t(i)*i*8388607/1024);resources->postmix.master[i]=int(std::int64_t(i)*8388607/32);}
 resources->postmix.descriptorCount=2;resources->postmix.descriptor[0]={0x51ec4,0x55440,0x520b7,12};resources->postmix.descriptor[1]={0x51ec9,0x55440,0x520b7,28};for(auto& route:resources->postmix.route)route={0x451ec4,0,1};
 wo::Setup setup;setup.sampleRate=48000;setup.owner=64;setup.generation=1;setup.graph={wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,wo::Branch::present,wo::Branch::absent,wo::Branch::absent,7};setup.rateWord=r.denominator.rateWords[1];setup.highpass={4194304,0,0};
 setup.single={{0x7f0000,0x500000,0x400000,0x7f0000,true},{false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};
 assert(wo::admit(*resources,setup)==wo::Status::invalidInput);setup.characterWidener=w::RawControls{0x400000,0x400000};assert(wo::admit(*resources,setup)==wo::Status::applied);
 auto runtime=std::make_unique<wo::Runtime>();auto out=std::make_unique<wo::SingleOutputOwner>();assert(runtime->construct(*resources,setup)==wo::Status::applied);assert(out->construct(*resources,setup.single,{})==wo::Status::applied);assert(runtime->construct(*resources,setup)==wo::Status::alreadyConstructed);
 wo::Visit visit;visit.classicEqPhaserNull=virion::ti2::classic_eq_phaser::ImmediateNull{0,0,0,0,0};visit.classicReverbNull=virion::ti2::classic_reverb::ImmediateNull{0,0};visit.owner=64;visit.generation=1;visit.commonGain=0x7fffff;visit.silence.countdown=1;visit.program.voices=1;visit.program.deadline=0x33ae;visit.program.reload=0x33ae;visit.patchVolumeCoordinate=0x500000;visit.decrement=64;visit.coefficients.values[0]={0x520b7,0};visit.characterWidener=setup.characterWidener;
 wo::Stereo input{};for(unsigned i=0;i<64;++i){input[0][i]=int(i*9713);input[1][i]=-int(i*3719);}
 wo::Result result;assert(runtime->process(input,visit,*out,result)==wo::Status::applied);wo::Stereo main;assert(out->finishEpoch(main)==wo::Status::applied);
 auto reference=std::make_unique<wo::Runtime>(*runtime);auto refOut=std::make_unique<wo::SingleOutputOwner>(*out);auto bad=visit;bad.coefficients.values[0].address=0;result.words[0][0]=13579;
 assert(runtime->process(input,bad,*out,result)==wo::Status::missingCoefficient);assert(result.words[0][0]==13579);
 wo::Result expected;assert(reference->process(input,visit,*refOut,expected)==wo::Status::applied);assert(runtime->process(input,visit,*out,result)==wo::Status::applied&&result.words==expected.words);
 assert(runtime->characterWidenerGraph().firstHistory().output1==reference->characterWidenerGraph().firstHistory().output1);
 assert(out->finishEpoch(main)==wo::Status::applied);assert(refOut->finishEpoch(main)==wo::Status::applied);
 bad=visit;bad.characterWidener.reset();assert(runtime->process(input,bad,*out,result)==wo::Status::invalidInput);bad=visit;bad.characterWidener->tune=-1;assert(runtime->process(input,bad,*out,result)==wo::Status::invalidInput);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<256;++i){visit.characterWidener=w::RawControls{int((i*65537u)&0x7fffff),int((i*927137u)&0x7fffff)};assert(runtime->process(input,visit,*out,result)==wo::Status::applied);assert(out->finishEpoch(main)==wo::Status::applied);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
}
int main(int argc,char** argv) {
 auto r=tables();assert(r.valid());if(argc==2){std::ifstream input(argv[1],std::ios::binary);std::vector<unsigned char> bytes((std::istreambuf_iterator<char>(input)),{});auto loaded=w::Resources::parse(bytes.data(),bytes.size());assert(loaded);r=*loaded;assert(!w::Resources::parse(bytes.data(),bytes.size()-1));bytes.push_back(0);assert(!w::Resources::parse(bytes.data(),bytes.size()));bytes.pop_back();bytes[0]^=1;assert(!w::Resources::parse(bytes.data(),bytes.size()));}
 assert(!w::Resources::parse(nullptr,w::Resources::byteSize));const auto c=w::controls(r,{0x400000,0x400000},r.denominator.rateWords[1]);assert(c);assert(!w::controls(r,{-1,0},1)&&!w::controls(r,{0,8388608},1));
 w::Graph g;assert(!g.begin(*c));assert(g.construct()&&g.begin(*c));assert(!g.construct()&&!g.begin(*c));auto ref=g;assert(!g.step({0,8388608}));assert(g.step({1,2})==ref.step({1,2}));
 for(unsigned i=1;i<64;++i)assert(g.step({int(i),-int(i)})==ref.step({int(i),-int(i)}));assert(!g.step({0,0}));auto bad=*c;bad.coefficients[3].f2=8388608;assert(!g.begin(bad));assert(g.begin(*c)&&ref.begin(*c));for(unsigned i=0;i<64;++i)assert(g.step({98137,-9371})==ref.step({98137,-9371}));
 assert(!g.begin(*c,0)&&!g.begin(*c,129)&&!g.begin(*c,63));auto zero=w::controls(r,{0,0},r.denominator.rateWords[0]);assert(zero);w::Graph fresh;assert(fresh.construct()&&fresh.begin(*zero));for(unsigned i=0;i<64;++i)assert((*fresh.step({12345,-6789})==std::array<int,2>{{12345,-6789}}));
 outputTest(r);std::cout<<"PASS Stereo Widener resource, control, reset/copy/retained history, invalid input, output late rollback and zero allocations\n";
}
