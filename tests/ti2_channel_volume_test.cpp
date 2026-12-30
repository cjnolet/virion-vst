#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <vector>
#include <cstdlib>
namespace {
void check(bool ok,const char* reason){if(!ok){std::cerr<<"FAIL: "<<reason<<'\n';std::exit(1);}}
virion::ti2::EnvelopeTables synthetic() {
    virion::ti2::EnvelopeTables tables;tables.hasSustainSlope=true;
    tables.attack.fill(16384);tables.decay.fill(8192);
    for(unsigned i=0;i<33;++i)tables.sustain[i]=std::int32_t(std::int64_t(i)*i*0x7fffff/1024);
    return tables;
}
std::vector<float> render(const virion::ti2::EnvelopeTables& tables,bool ti,double volume,
                          bool late=false,unsigned block=256,bool reset=false) {
    auto engine=std::make_unique<virion::Engine>();
    virion::Patch patch;patch.oscillator1=patch.oscillator2=virion::Waveform::sine;
    patch.filter1Mode=patch.filter2Mode=virion::FilterMode::bypass;
    patch.amplitude={0,0,1,0};patch.gain=.01;patch.tiModulation.enabled=ti;
    if(!late)check(engine->setTI2EnvelopeTables(tables),"resource accepted before patch");
    check(engine->setPatch(patch),"test patch accepted");engine->prepare(48000);
    const auto status=engine->setChannelVolume(volume);
    check(status==(ti?(late?virion::ti2::ChannelVolumeStatus::missingResource:
        virion::ti2::ChannelVolumeStatus::originalCoefficientLaw):virion::ti2::ChannelVolumeStatus::nativeAuthored),
        "controller returns the precise resource/native admission status");
    if(late)check(engine->setTI2EnvelopeTables(tables),"late resource resolves stored controller request");
    if(reset)engine->panic();
    std::array<float,256> scratchL{},scratchR{};
    for(unsigned i=0;i<32;++i)engine->render(scratchL.data(),scratchR.data(),scratchL.size());
    engine->noteOn(65,100);std::vector<float> left(4096),right(left.size());
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned at=0;at<left.size();) {
        const auto count=std::min<std::size_t>(block,left.size()-at);
        engine->render(left.data()+at,right.data()+at,count);at+=unsigned(count);
    }
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"controller path/render performs no allocation");
    left.insert(left.end(),right.begin(),right.end());return left;
}
void ratio(const std::vector<float>& base,const std::vector<float>& changed,double gain) {
    check(base.size()==changed.size(),"matching native fixture geometry");
    double peak=0,error=0;
    for(unsigned i=0;i<base.size();++i) {
        peak=std::max(peak,std::abs(double(base[i])));
        error=std::max(error,std::abs(double(changed[i])-double(base[i])*gain));
    }
    check(peak>1e-5,"native fixture is audible");
    check(error<2e-8,"native bus consumes the recovered coefficient ratio without fitted gain");
}
}
int main(int argc,char** argv) {
    auto tables=synthetic();
    if(argc==2){std::ifstream input(argv[1]);check(virion::ti2::loadEnvelopeTables(input,tables),"actual private table parses");}
    else check(argc==1,"optional argument is the private envelope resource");
    using namespace virion::ti2;
    check(!channelVolumeWordAtControl(tables,-1) && !channelVolumeWordAtControl(tables,0x800000),"invalid control words are rejected");
    auto empty=tables;empty.sustain.fill(0);
    check(!channelVolumeGainAtControl(empty,0x400000),"degenerate resources cannot produce a guessed taper");
    check(channelVolumeWord(tables,0)==0,"zero CC7 has zero original coefficient");
    check(*channelVolumeGainAtControl(tables,0x7f0000)==1.,"full CC7 is exact neutral on the normalized native bus");
    std::int32_t previous=-1;
    for(unsigned raw=0;raw<128;++raw) {
        const auto word=channelVolumeWord(tables,raw);
        check(word>=previous,"recovered volume table is monotone");previous=word;
        check(*channelVolumeWordAtControl(tables,std::int32_t(raw*65536))==word,"all raw MIDI coordinates preserve the recovered word");
    }
    const auto base=render(tables,true,1.);
    for(unsigned raw:{0u,1u,32u,64u,96u,127u}) {
        const auto changed=render(tables,true,raw/127.);
        ratio(base,changed,*channelVolumeGainAtControl(tables,std::int32_t(raw*65536)));
        check(changed==render(tables,true,raw/127.,false,37),"controller output is invariant to callback partitions");
        check(changed==render(tables,true,raw/127.,true),"requests survive missing resource until original tables are installed");
        ratio(render(tables,false,1.),render(tables,false,raw/127.),raw/127.);
    }
    check(base==render(tables,true,32./127.,false,256,true),"native panic retains its existing controller-reset contract");
    auto invalid=PartVolumeControls{};invalid.field2aQ16=-1;
    check(!partVolumeWord(tables,invalid),"combined original word rejects invalid inputs");
    std::cout<<"PASS: exact CC7 table words, native consumer, missing-resource retention, native authoring policy, partitions, reset contract and zero allocations\n";
}
