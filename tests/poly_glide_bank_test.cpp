#include "../mpc/Virion/src/VoiceWorkers.hpp"
#include "allocation_probe.hpp"
#include <array>
#include <cstdlib>
#include <iostream>

namespace {
void check(bool value,const char* message) {
    if(!value) {std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
void exactDetachedGlide(double rate,unsigned raw,virion::UnisonCount unison) {
    using namespace virion;
    Patch patch;
    patch.oscillator1=patch.oscillator2=Waveform::sine;
    patch.filter1Mode=patch.filter2Mode=FilterMode::bypass;
    patch.amplitude={0,0,1,0};patch.gain=.03;patch.unison=unison;
    patch.tiModulation.portamento=raw;
    auto direct=std::make_unique<Engine>(rate);
    auto primary=std::make_unique<Engine>(rate);
    check(direct->setPatch(patch) && primary->setPatch(patch),"configure exact detached glide fixture");
    VirionVoiceWorkers pool(*primary,44100.,rate);
    for(unsigned bank=1;bank<4;++bank) {
        auto helper=primary->prepareVoiceBank(rate,false,false,false);
        check(helper && helper->syncIdleVoiceBankFrom(*primary),"prepare synchronized glide helper");
        pool.addBank(std::move(helper));
    }
    pool.setCount(4);
    std::size_t previous=0;
    std::array<float,256> expectedL{},expectedR{},actualL{},actualR{};
    const auto render=[&](unsigned frames) {
        direct->render(expectedL.data(),expectedR.data(),frames);
        pool.render(actualL.data(),actualR.data(),frames);
        check(std::equal(expectedL.begin(),expectedL.begin()+frames,actualL.begin()) &&
              std::equal(expectedR.begin(),expectedR.begin()+frames,actualR.begin()),
              "detached static-glide stereo PCM is exact through actual helper dispatch and shared effects");
        check(pool.bank(previous).previousNotePitch()==direct->previousNotePitch(),
              "detached note retains exact single-bank pitch history");
    };
    render(256);
    for(unsigned order=1;order<=12;++order) {
        const int note=48+int((order*19)%43);
        const unsigned target=order%4;
        const double origin=pool.bank(previous).previousNotePitch();
        direct->noteOn(note,100);
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        pool.bank(target).noteOnInVoiceBank(note,100,order,origin);
        allocation_probe::trackAllocations=false;
        check(allocation_probe::allocations==0,"shared-glide note admission allocates nothing");
        previous=target;
        for(unsigned frames:{1u,15u,17u,32u,33u,34u,35u,36u,70u,71u,128u,256u})render(frames);
        direct->noteOff(note);pool.bank(target).noteOffInVoiceBank(note,0);
        for(unsigned i=0;i<8;++i)render(256);
        check(direct->voiceBankIdle() && pool.bank(target).voiceBankIdle(),
              "detached cohort has no overlapping notes or steal fades");
    }
}
}
int main() {
    for(double rate:{44100.,48000.,96000.})for(unsigned raw:{1u,64u,127u})
        for(auto unison:{virion::UnisonCount::one,virion::UnisonCount::two,virion::UnisonCount::eight})
            exactDetachedGlide(rate,raw,unison);
    std::cout<<"PASS: 27 four-bank detached glide recipes, exact stereo PCM, live pitch and allocation\n";
}
