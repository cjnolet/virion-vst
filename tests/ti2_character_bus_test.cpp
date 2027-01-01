#define VIRION_EFFECTS_TEST_COUNTERS
#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "../desktop/DesktopContent.hpp"
#include <sstream>
#include "allocation_probe.hpp"
#include "ti2_character_fixture.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <vector>

namespace c=virion::ti2::character;
namespace a=virion::ti2::analog_boost_word;
namespace w=virion::ti2::character_widener;
static virion::EffectsSettings settings(unsigned selector,unsigned amount=64,unsigned tune=64) {
    virion::EffectsSettings fx;fx.characterType=std::uint8_t(selector);
    assert(c::setParameters(fx,amount,tune));return fx;
}
static c::WordStereo words(unsigned i) {
    return {int(i*7919u%1048576u)-524288,int(i*1213u%524288u)-262144};
}
static virion::Stereo signal(unsigned i) {const auto x=words(i);return {x[0]/8388608.,x[1]/8388608.};}
static void processors(const c::Tables& t) {
    for(unsigned rate=0;rate<2;++rate)for(unsigned selector=0;selector<9;++selector) {
        const auto hz=rate?48000u:44100u;
        c::Bus bus;bus.prepare(hz);assert(bus.setTables(&t));
        a::Owner analog;c::FixedRuntime fixed;w::Graph wide;c::cabinet::Graph speaker;
        if(c::fixedTopology(selector)) {
            assert(fixed.setResource(t.fixed[rate]));fixed.prepare(hz);assert(fixed.construct(selector));
        }
        if(selector==7)assert(wide.construct());
        if(selector==8)assert(speaker.construct());
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        for(unsigned axis=0;axis<2;++axis)for(unsigned raw=0;raw<128;++raw) {
            const unsigned amount=axis?73:raw,tune=axis?raw:85;
            auto fx=settings(selector,amount,tune);fx.characterEnabled=raw%2!=0;
            // Stale physical carriers cannot replace native raw coordinates.
            fx.characterAmount=0;fx.characterTuneHz=20;
            bus.setBase(fx,false);assert(bus.supports(fx));
            if(selector==0)assert(analog.receive(225,int(amount*65536))&&analog.receive(226,int(tune*65536))&&
                                  analog.visit(t.analogBoost,t.fixed[rate].rateWord));
            if(selector==7) {
                const auto plan=w::controls(t.widener,{int(amount*65536),int(tune*65536)},t.fixed[rate].rateWord);
                assert(plan&&wide.begin(*plan));
            }
            if(selector==8) {
                const auto plan=c::cabinet::controls(t.speaker,int(amount*65536),int(tune*65536),t.fixed[rate].rateWord);
                assert(plan&&speaker.begin(*plan,64,6));
            }
            for(unsigned i=0;i<64;++i) {
                const auto input=words((axis*128+raw)*64+i);
                std::optional<c::WordStereo> expected;
                if(selector==0)expected=analog.process(input);
                else if(selector==3)expected=input;
                else if(selector==7)expected=wide.step(input);
                else if(selector==8)expected=speaker.step(input);
                else expected=fixed.process(input);
                const auto actual=bus.process(signal((axis*128+raw)*64+i));
                assert(actual&&expected&&actual->left==(*expected)[0]/8388608.&&actual->right==(*expected)[1]/8388608.);
            }
            assert(bus.index()==0&&bus.selector()==selector);
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
        auto copy=bus;
        for(unsigned i=0;i<193;++i) {
            const auto first=bus.process(signal(i)),second=copy.process(signal(i));
            assert(first&&second&&first->left==second->left&&first->right==second->right);
        }
        auto invalid=t;invalid.fixed[0].rateWord++;
        assert(!bus.setTables(&invalid));
        const auto first=bus.process(signal(199)),second=copy.process(signal(199));
        assert(first&&second&&first->left==second->left&&first->right==second->right);
    }
}
static void boundaries(const c::Tables& t) {
    c::Bus bus;bus.prepare(48000);assert(bus.setTables(&t));
    auto fx=settings(0);bus.setBase(fx,false);
    for(unsigned i=0;i<63;++i)assert(bus.process(signal(i)));
    fx.characterType=6;bus.setBase(fx,false);
    assert(bus.selector()==0&&bus.process(signal(63))&&bus.selector()==0);
    assert(bus.index()==0&&bus.process(signal(64))&&bus.selector()==6);
    c::FixedRuntime reference;assert(reference.setResource(t.fixed[1]));reference.prepare(48000);assert(reference.construct(6));
    const auto expected=reference.process(words(64));
    bus.reset();bus.setBase(fx,false);const auto actual=bus.process(signal(64));
    assert(expected&&actual&&actual->left==(*expected)[0]/8388608.&&actual->right==(*expected)[1]/8388608.);
    fx=settings(3,127,0);bus.reset();bus.setBase(fx,false);
    const virion::Stereo nonword{.1234567890123,-1.125};
    for(unsigned i=0;i<137;++i) {
        const auto out=bus.process(nonword);assert(out&&out->left==nonword.left&&out->right==nonword.right);
    }
    fx=settings(8);bus.setBase(fx,true);const auto index=bus.index();
    assert(!bus.supports(fx)&&!bus.process(nonword)&&bus.index()==index);
    bus.prepare(96000);bus.setBase(fx,false);assert(!bus.supports(fx)&&!bus.process(nonword));
    c::Bus missing;missing.prepare(48000);
    for(unsigned selector=1;selector<9;++selector) {
        fx=settings(selector);missing.setBase(fx,false);assert(!missing.supports(fx)&&!missing.process(nonword));
    }
    fx=settings(0,0,0);missing.setBase(fx,false);
    for(unsigned i=0;i<137;++i) {
        const auto out=missing.process(nonword);assert(out&&out->left==nonword.left&&out->right==nonword.right);
    }
    assert(missing.setAnalogResource(&t.analogBoost));fx=settings(0);missing.setBase(fx,false);assert(missing.process(signal(0)));
    fx.characterType=6;missing.setBase(fx,false);assert(!missing.supports(fx)&&!missing.process(signal(1)));
    fx=settings(0,0,0);fx.ti2CharacterTuneRaw=255;bus.setBase(fx,false);
    assert(!bus.supports(fx)&&!bus.process(nonword));
    fx=settings(6);fx.ti2CharacterAmountRaw=255;bus.setBase(fx,false);
    assert(!bus.supports(fx)&&!bus.process(nonword));
    fx.characterType=9;bus.prepare(48000);bus.setBase(fx,false);assert(!bus.supports(fx)&&!bus.process(nonword));
}
static void routes(const c::Tables& tables) {
    for(const double rate:{44100.,48000.})for(unsigned selector=0;selector<9;++selector)
        for(bool expanded:{false,true})for(bool imported:{false,true})for(unsigned scene=0;scene<4;++scene) {
            auto fx=settings(selector);fx.expanded=expanded;fx.characterEnabled=false;
            fx.chorusMix=fx.delayMix=fx.reverbMix=fx.distortionMix=0;
            if(scene==0){fx.chorusMix=.4;fx.chorusDepthMs=1.7;}
            if(scene==1){fx.delayMix=.4;fx.delaySeconds=.002;fx.delayFeedback=.2;}
            if(scene==2){fx.reverbMix=.4;fx.reverbSize=.3;}
            if(scene==3){fx.distortionType=1;fx.distortionMix=.6;fx.drive=3.;}
            auto dry=fx;dry.ti2CharacterRawValid=false;dry.characterAmount=0;
            virion::Effects actual,preceding;actual.prepare(rate);preceding.prepare(rate);
            assert(actual.setTI2CharacterTables(&tables));
            actual.setSettings(fx,120,true,imported);preceding.setSettings(dry,120,true,imported);
            c::Bus expected;expected.prepare(rate);assert(expected.setTables(&tables));expected.setBase(fx,false);
            if(c::fixedTopology(selector))assert(actual.ti2FixedCharacterStatus()==virion::Effects::TI2FixedCharacterStatus::ready);
            allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
            for(unsigned i=0;i<4096;++i) {
                const auto input=i<1024?signal(i):virion::Stereo{};
                const auto reference=expected.process(preceding.process(input));const auto output=actual.process(input);
                assert(reference&&output.left==reference->left&&output.right==reference->right);
            }
            allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
        }
    virion::Effects invalid;invalid.prepare(48000);assert(invalid.setTI2CharacterTables(&tables));
    auto fx=settings(9);invalid.setSettings(fx,120,true);
    const auto output=invalid.process({.25,-.5});assert(output.left==0&&output.right==0);
    for(unsigned axis=0;axis<2;++axis) {
        fx=settings(6);(axis?fx.ti2CharacterTuneRaw:fx.ti2CharacterAmountRaw)=255;
        invalid.setSettings(fx,120,true);
        const auto rejected=invalid.process({.25,-.5});assert(rejected.left==0&&rejected.right==0);
    }
}
static void engines(const c::Tables& tables) {
    for(const double rate:{44100.,48000.})for(unsigned selector=0;selector<9;++selector)for(bool expanded:{false,true}) {
        auto engine=std::make_unique<virion::Engine>(rate);virion::Patch patch;
        patch.effects=settings(selector);patch.effects.expanded=expanded;
        patch.effects.chorusMix=patch.effects.delayMix=patch.effects.reverbMix=patch.effects.distortionMix=0;
        patch.ti2OriginalParameters.present=true;assert(c::setSelector(patch,selector));
        // Keep the mirrored envelope bytes coherent before the Character
        // preset round-trip; saving reconciles these unrelated UI controls.
        for(unsigned envelope=0;envelope<patch.modulationEnvelopeSlopes.size();++envelope)
            assert(virion::ti2::setModulationEnvelopeSlope(patch,envelope,patch.modulationEnvelopeSlopes[envelope]));
        const auto stable=engine->patch();
        assert(!engine->setPatch(patch)&&virion::samePatch(stable,engine->patch()));
        assert(engine->setTI2CharacterTables(&tables)&&engine->supportsTI2Character(patch)&&engine->setPatch(patch));
        for(unsigned axis=0;axis<2;++axis) {
            auto invalid=patch;
            (axis?invalid.effects.ti2CharacterTuneRaw:invalid.effects.ti2CharacterAmountRaw)=255;
            assert(!engine->setPatch(invalid)&&virion::samePatch(engine->patch(),patch));
        }
        auto unknown=patch;unknown.ti2OriginalParameters.values[282]=127;
        assert(!engine->setPatch(unknown)&&virion::samePatch(engine->patch(),patch));
        assert(c::setSelector(unknown,selector)&&engine->setPatch(unknown));
        const auto held=unknown;assert(!c::setSelector(unknown,9)&&virion::samePatch(held,unknown));
        std::ostringstream encoded;assert(virion::saveSparsePreset(encoded,patch));
        std::istringstream input(encoded.str());virion::Patch recalled;
        assert(virion::loadPreset(input,recalled)&&virion::samePatch(recalled,patch));
        assert(!engine->setTI2CharacterTables(nullptr)&&!engine->setTI2EffectResearchModels(true));
        bool rejected=false;try{engine->prepare(96000);}catch(const std::invalid_argument&){rejected=true;}
        assert(rejected&&engine->sampleRate()==rate);
        auto bank=engine->prepareVoiceBank(rate,true,false,false);assert(bank&&bank->setPatch(patch));
        std::array<virion::Stereo,1024> signalIn{};std::array<float,1024> left{},right{},splitLeft{},splitRight{};
        for(unsigned i=0;i<signalIn.size();++i)signalIn[i]=signal(i);
        engine->renderEffectsBus(signalIn.data(),left.data(),right.data(),signalIn.size());
        unsigned offset=0;
        for(unsigned size:{1u,31u,65u,7u,256u,3u,661u}) {
            bank->renderEffectsBus(signalIn.data()+offset,splitLeft.data()+offset,splitRight.data()+offset,size);offset+=size;
        }
        assert(offset==1024&&left==splitLeft&&right==splitRight);
    }
}
static void profileCompatibility(const c::Tables& tables) {
    auto profiles=std::make_shared<c::EffectResources>();profiles->fixed=tables.fixed;
    profiles->widener=tables.widener;profiles->speaker=tables.speaker;assert(profiles->valid());
    for(const double rate:{44100.,48000.})for(unsigned selector:{1u,2u,4u,5u,6u,7u,8u})for(bool expanded:{false,true}) {
        virion::Effects actual;actual.prepare(rate);assert(actual.setTI2CharacterResource(profiles));
        auto fx=settings(selector,73,81);fx.expanded=expanded;fx.characterEnabled=false;
        fx.chorusMix=fx.delayMix=fx.reverbMix=fx.distortionMix=0;
        actual.setSettings(fx,120,true,true);
        c::Bus expected;expected.prepare(rate);assert(expected.setTables(&tables));expected.setBase(fx,false);
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        for(unsigned i=0;i<193;++i) {
            const auto output=actual.process(signal(i));const auto reference=expected.process(signal(i));
            assert(reference&&output.left==reference->left&&output.right==reference->right);
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    }
    auto engine=std::make_unique<virion::Engine>();assert(engine->setTI2CharacterResource(profiles));
    virion::Patch patch;patch.effects=settings(3);
    assert(!engine->supportsTI2Character(patch)&&!engine->setPatch(patch));
    assert(engine->setTI2CharacterTables(&tables)&&engine->setPatch(patch));
    assert(!engine->setTI2CharacterResource(profiles)&&engine->supportsTI2Character(patch));
}
static void legacyContent(const char* file,const char* workspace) {
    namespace fs=std::filesystem;const fs::path folder(workspace);assert(!fs::exists(folder));fs::create_directories(folder);
    {std::ifstream input(file,std::ios::binary);const auto loaded=c::loadResources(input);assert(loaded&&!loaded->complete&&loaded->profiles);}
    fs::copy_file(file,folder/"ti2-character.bin");virion::desktop::Content content(folder);assert(content.needs48k());
    auto engine=std::make_unique<virion::Engine>();content.prepare(*engine,48000);
    for(unsigned selector=1;selector<9;++selector) {
        virion::Patch patch;patch.effects.characterType=std::uint8_t(selector);
        assert(engine->setPatch(patch)&&engine->ti2CharacterStatus()==virion::Effects::TI2CharacterStatus::ready);
    }
}
static void desktop(const char* file,const char* workspace,const c::Tables& tables) {
    namespace fs=std::filesystem;const fs::path folder(workspace);assert(!fs::exists(folder));fs::create_directories(folder);
    fs::copy_file(file,folder/"ti2-character.bin");
    virion::desktop::Content content(folder);assert(content.needs48k());
    auto actual=std::make_unique<virion::Engine>(),expected=std::make_unique<virion::Engine>();
    content.prepare(*actual,48000);assert(expected->setTI2CharacterTables(&tables));
    for(unsigned selector=0;selector<9;++selector) {
        virion::Patch patch;patch.effects=settings(selector);
        assert(actual->supportsTI2Character(patch)&&actual->setPatch(patch)&&expected->setPatch(patch));
        actual->panic();expected->panic();
        std::array<virion::Stereo,256> in{};for(unsigned i=0;i<in.size();++i)in[i]=signal(i);
        std::array<float,256> left{},right{},refLeft{},refRight{};
        actual->renderEffectsBus(in.data(),left.data(),right.data(),in.size());expected->renderEffectsBus(in.data(),refLeft.data(),refRight.data(),in.size());
        assert(left==refLeft&&right==refRight);
    }
}
int main(int argc,char** argv) {
    auto tables=virion::test::characterFixture();
    if(argc>=2) {
        std::ifstream stream(argv[1],std::ios::binary);const auto parsed=c::loadTables(stream);assert(parsed);tables=*parsed;
        std::ifstream input(argv[1],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),{});
        assert(!c::Tables::parse(bytes.data(),bytes.size()-1));bytes.push_back(0);assert(!c::Tables::parse(bytes.data(),bytes.size()));
        bytes.pop_back();bytes[0]^=1;assert(!c::Tables::parse(bytes.data(),bytes.size()));
    }
    processors(tables);boundaries(tables);routes(tables);engines(tables);profileCompatibility(tables);
    if(argc>=3)desktop(argv[1],argv[2],tables);
    if(argc==4)legacyContent(argv[3],(std::string(argv[2])+"-legacy").c_str());
    std::cout<<"PASS all9 Character word processors, two rates, raw axes, retained histories, vector-boundary changes, exact empty/dry guards, atomic resource rejection and zero allocations\n";
}
