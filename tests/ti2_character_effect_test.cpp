#include "ti2_character_effect_fixture.hpp"
#include "ti2_distortion_spice_fixture.hpp"
#include "virion/effects.hpp"
#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <sstream>
namespace c=virion::ti2::character;
using virion::Stereo;
static void equal(Stereo a,Stereo b){assert(a.left==b.left && a.right==b.right);}
int main(int argc,char** argv) {
    c::Effect::Resource resource=characterEffectFixture();assert(resource->valid());
    if(argc==2){
        std::ifstream f(argv[1],std::ios::binary);
        const std::string bytes((std::istreambuf_iterator<char>(f)),{});
        std::istringstream stream(bytes);resource=c::EffectResources::load(stream);assert(resource);
        for(auto bad:{bytes.substr(0,bytes.size()-1),bytes+"x",std::string(bytes.size(),'x')}) {
            std::istringstream invalid(bad);assert(!c::EffectResources::load(invalid));
        }
    }
    auto fx=std::make_unique<virion::Effects>();
    auto dry=std::make_unique<virion::Effects>();
    c::Effect bridge;assert(bridge.setResource(resource));
    assert(fx->setTI2CharacterResource(resource));
    for(double rate:{44100.,48000.})for(unsigned selector=1;selector<=8;++selector) {
        fx->prepare(rate);dry->prepare(rate);bridge.prepare(rate);
        virion::EffectsSettings s;s.characterType=selector;s.characterAmount=64./127.;
        s.characterTuneHz=20.*std::pow(50.,32./127.);
        s.chorusMix=s.delayMix=s.reverbMix=s.distortionMix=0.;
        fx->setSettings(s,120,true,true);s.characterEnabled=false;dry->setSettings(s,120,true,true);
        bridge.configure(true,selector,64./127.,s.characterTuneHz);
        assert(fx->ti2CharacterStatus()==c::Effect::Status::ready);
        c::FixedRuntime fixed;for(const auto& b:resource->fixed)assert(fixed.setResource(b));
        fixed.prepare(unsigned(rate));if(c::fixedTopology(selector))assert(fixed.construct(selector));
        virion::ti2::character_widener::Graph w;assert(w.construct());
        c::cabinet::Graph cabinet;assert(cabinet.construct());
        unsigned frame=0;
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        for(unsigned block:{1u,36u,28u,127u,3u,61u,256u}) {
            // Ordinary skin/host refreshes must retain all histories and cadence.
            auto refresh=s;refresh.characterEnabled=true;fx->setSettings(refresh,120,false,true);
            for(unsigned n=0;n<block;++n,++frame) {
                const c::WordStereo words{{int(frame*7919%1048576)-524288,int(frame*1213%524288)-262144}};
                const Stereo input{words[0]/8388608.,words[1]/8388608.};
                auto expected=words;
                if(c::fixedTopology(selector))expected=*fixed.process(words);
                else if(selector==7){if(!w.active())assert(w.begin(*virion::ti2::character_widener::controls(resource->widener,{64*65536,32*65536},resource->fixed[rate==48000].rateWord)));expected=*w.step(words);}
                else if(selector==8){if(!cabinet.active())assert(cabinet.begin(*c::cabinet::controls(resource->speaker,64*65536,32*65536,resource->fixed[rate==48000].rateWord),64,6));expected=*cabinet.step(words);}
                equal(bridge.process(input),{expected[0]/8388608.,expected[1]/8388608.});
                equal(dry->process(input),input);
                equal(fx->process(input),{expected[0]/8388608.,expected[1]/8388608.});
            }
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    }
    // Live Amount/Tune edits are latched at the next original vector and do
    // not clear tails. Grid mapping is raw-byte*65536, not normalized Q23.
    for(unsigned selector:{7u,8u})for(double rate:{44100.,48000.}) {
        c::Effect live;assert(live.setResource(resource));live.prepare(rate);
        virion::ti2::character_widener::Graph w;assert(w.construct());
        c::cabinet::Graph cabinet;assert(cabinet.construct());
        int amount=0,tune=0;bool differs=false;
        for(unsigned i=0;i<1024;++i) {
            if(i%37==0){amount=int((i*17)%128);tune=int((i*19)%128);}
            live.configure(true,selector,amount/127.,20.*std::pow(50.,tune/127.));
            if(i%64==0) {
                const auto rateWord=resource->fixed[rate==48000].rateWord;
                if(selector==7)assert(w.begin(*virion::ti2::character_widener::controls(resource->widener,{amount*65536,tune*65536},rateWord)));
                else assert(cabinet.begin(*c::cabinet::controls(resource->speaker,amount*65536,tune*65536,rateWord),64,6));
            }
            const c::WordStereo words{{i<512?int(i*919%1048576):0,i<512?-int(i*713%524288):0}};
            const auto expected=selector==7?*w.step(words):*cabinet.step(words);
            const Stereo input{words[0]/8388608.,words[1]/8388608.};
            const auto actual=live.process(input);
            equal(actual,{expected[0]/8388608.,expected[1]/8388608.});
            differs|=actual.left!=input.left||actual.right!=input.right;
        }
        assert(differs);
        live.reset();live.configure(true,selector,0,20.);
        c::Effect fresh;assert(fresh.setResource(resource));fresh.prepare(rate);fresh.configure(true,selector,0,20.);
        for(unsigned i=0;i<128;++i)equal(live.process({.01,-.02}),fresh.process({.01,-.02}));
        live.configure(false,selector,1,1000.);equal(live.process({.25,-.5}),{.25,-.5});
        assert(live.status()==c::Effect::Status::notSelected);
    }
    // Character follows the entire per-part FX chain, including every early
    // reverb return. Quantization prevents moving it across those processors.
    for(unsigned selector:{1u,2u,4u,5u,6u,7u,8u})for(bool reverb:{false,true}) {
        auto wet=std::make_unique<virion::Effects>();auto before=std::make_unique<virion::Effects>();
        wet->prepare(48000.);before->prepare(48000.);assert(wet->setTI2CharacterResource(resource));
        const auto spice=distortion_native_fixture::spiceTables();assert(wet->setTI2SpiceDistortionTables(&spice)&&before->setTI2SpiceDistortionTables(&spice));
        c::Effect reference;assert(reference.setResource(resource));reference.prepare(48000.);
        virion::EffectsSettings s;s.characterType=selector;s.characterAmount=.6;
        s.characterTuneHz=237.;s.chorusMix=.3;s.delayMix=.25;s.delaySeconds=.002;
        s.reverbMix=reverb?.4:0.;s.distortionType=20;s.distortionMix=.3;s.drive=3.;
        wet->setSettings(s,120,true,false);s.characterEnabled=false;before->setSettings(s,120,true,false);
        reference.configure(true,selector,.6,237.);
        for(unsigned i=0;i<1024;++i) {
            const Stereo input{i<512?.07*std::sin(.3*i):0.,i<512?-.1*std::cos(.21*i):0.};
            equal(wet->process(input),reference.process(before->process(input)));
        }
    }
    // Exercise Engine::render, rather than only an otherwise disconnected API.
    for(unsigned selector=1;selector<=8;++selector) {
        auto wet=std::make_unique<virion::Engine>(48000.);
        auto dryEngine=std::make_unique<virion::Engine>(48000.);
        assert(wet->setTI2CharacterResource(resource));
        virion::Patch patch;patch.oscillator1=patch.oscillator2=virion::Waveform::sine;
        patch.filter1Mode=patch.filter2Mode=virion::FilterMode::bypass;
        patch.effects.chorusMix=patch.effects.delayMix=patch.effects.reverbMix=patch.effects.distortionMix=0.;
        patch.effects.characterType=selector;patch.effects.characterAmount=.7;
        assert(wet->setPatch(patch));patch.effects.characterEnabled=false;assert(dryEngine->setPatch(patch));
        wet->noteOn(60,100);dryEngine->noteOn(60,100);
        std::array<float,512> wl{},wr{},dl{},dr{};
        wet->render(wl.data(),wr.data(),wl.size());dryEngine->render(dl.data(),dr.data(),dl.size());
        bool changed=false;for(unsigned i=0;i<wl.size();++i)changed|=wl[i]!=dl[i]||wr[i]!=dr[i];
        assert(changed==(selector!=3));
        assert(!wet->setTI2CharacterResource(resource)); // setup-only while sounding
    }
    c::Effect unavailable;unavailable.prepare(48000);unavailable.configure(true,8,1,1000.);
    assert(unavailable.status()==c::Effect::Status::missingResource);
    unavailable.prepare(96000);assert(unavailable.status()==c::Effect::Status::unsupportedRate);
    unavailable.configure(true,3,1,1000.);assert(unavailable.status()==c::Effect::Status::ready);
    equal(unavailable.process({.123456,-.234567}),{.123456,-.234567});
    std::cout<<"PASS Character native bridge, production routing, automation, tails/reset, resources and zero allocations\n";
}
