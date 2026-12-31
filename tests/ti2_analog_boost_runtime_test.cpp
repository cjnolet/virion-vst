#define VIRION_EFFECTS_TEST_COUNTERS
#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/virus_import.hpp"
#include "allocation_probe.hpp"
#include "../desktop/DesktopContent.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <memory>
#include <sstream>

namespace ab=virion::ti2::analog_boost_word;
namespace ch=virion::ti2::character;
static ab::Resources fixture() {
    ab::Resources r;r.filter.curve.fill(0x100000);r.filter.rateWords={1,2};
    r.tuneLow=0x10000;r.tuneHigh=0x20000;
    return r;
}
static virion::EffectsSettings settings(unsigned amount=64,unsigned tune=64) {
    virion::EffectsSettings fx;
    fx.chorusMix=fx.delayMix=fx.reverbMix=fx.distortionMix=0;
    assert(ch::setParameters(fx,amount,tune));return fx;
}
static virion::Stereo signal(unsigned i) {
    return {(int(i*7919u%1048576u)-524288)/8388608.,
            (int(i*1213u%524288u)-262144)/8388608.};
}
static void parameters() {
    virion::VirusSingle single;single.parameters[0]=12;
    single.parameters[225]=57;single.parameters[226]=113;
    auto patch=virion::importVirusSingle(single).patch;
    assert(patch.effects.ti2CharacterRawValid&&ch::parameter(patch.effects,0)==57&&ch::parameter(patch.effects,1)==113);
    for(unsigned axis=0;axis<2;++axis)for(unsigned raw=0;raw<128;++raw) {
        assert(ch::setParameter(patch,axis,raw));
        assert(ch::parameter(patch.effects,axis)==raw&&patch.ti2OriginalParameters.values[ch::parameterOrdinals[axis]]==raw);
        std::ostringstream saved;assert(virion::saveSparsePreset(saved,patch));
        std::istringstream input(saved.str());virion::Patch restored;
        assert(virion::loadPreset(input,restored)&&virion::samePatch(patch,restored));
    }
    const auto held=patch;
    assert(!ch::setParameter(patch,2,0)&&!ch::setParameter(patch,0,128)&&virion::samePatch(patch,held));
    virion::Patch legacy;legacy.effects.characterAmount=.5;legacy.effects.characterTuneHz=100;
    assert(ch::setParameter(legacy,0,17)&&ch::parameter(legacy.effects,1)==52&&!legacy.ti2OriginalParameters.present);
    std::ostringstream saved;assert(virion::savePreset(saved,patch));
    std::istringstream lines(saved.str());std::string line,old,partial;
    while(std::getline(lines,line)) {
        if(line.rfind("effects.ti2Character",0)!=0)old+=line+'\n';
        if(line.rfind("effects.ti2CharacterTuneRaw ",0)!=0)partial+=line+'\n';
    }
    std::istringstream oldInput(old),partialInput(partial);virion::Patch restored;
    assert(virion::loadPreset(oldInput,restored)&&!restored.effects.ti2CharacterRawValid);
    const auto stable=restored;
    assert(!virion::loadPreset(partialInput,restored)&&virion::samePatch(restored,stable));
    for(const auto* field:{"effects.ti2CharacterAmountRaw -1","effects.ti2CharacterTuneRaw 128",
                          "effects.ti2CharacterAmountRaw 1.5","effects.ti2CharacterRawValid 2"}) {
        std::istringstream invalid(std::string("VirionPatch 3\n")+field+'\n');
        assert(!virion::loadPreset(invalid,restored)&&virion::samePatch(restored,stable));
    }
}
static void runtime(const ab::Resources& resource) {
    for(const auto rate:{44100.,48000.}) {
        ab::Runtime stream;stream.prepare(rate);assert(stream.setResource(&resource));
        ab::Owner expected;
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        for(unsigned block=0;block<512;++block) {
            const auto amount=block%7<3?0:block%128,tune=block*37%128;
            auto fx=settings(amount,tune);stream.setBase(fx,false);
            assert(expected.receive(225,int(amount*65536))&&expected.receive(226,int(tune*65536)));
            assert(expected.visit(resource,resource.filter.rateWords[rate==48000.]));
            for(unsigned i=0;i<64;++i) {
                // A mid-vector host update takes effect at the next visit;
                // callback partitioning and repeated snapshots cannot reset it.
                if(i==31)stream.setBase(fx,false);
                const auto input=signal(block*64+i);
                const auto word=expected.process({ab::Runtime::busWord(input.left),ab::Runtime::busWord(input.right)});
                const auto actual=stream.process(input);assert(actual);
                assert(actual->left==word[0]/8388608.&&actual->right==word[1]/8388608.);
            }
            assert(stream.owner().previousAmount()==expected.previousAmount());
            for(unsigned lane=0;lane<2;++lane) {
                assert(stream.owner().history()[lane].previousInput==expected.history()[lane].previousInput);
                assert(stream.owner().history()[lane].previousOutput==expected.history()[lane].previousOutput);
            }
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
        auto copy=stream;
        for(unsigned i=0;i<137;++i) {
            const auto a=stream.process(signal(i)),b=copy.process(signal(i));
            assert(a&&b&&a->left==b->left&&a->right==b->right);
        }
        copy.reset();assert(!copy.started()&&copy.index()==0&&stream.started());
    }
    ab::Runtime stream;auto fx=settings();stream.prepare(48000);stream.setBase(fx,false);
    assert(!stream.process({.5,-.25})); // missing resource cannot become dry
    assert(stream.setResource(&resource));stream.setBase(fx,true);assert(!stream.process({.5,-.25}));
    stream.setBase(fx,true);assert(!stream.process({.5,-.25}));
    stream.prepare(96000);stream.setBase(fx,false);assert(!stream.process({.5,-.25}));
    fx=settings(0);stream.setBase(fx,false);const auto dry=stream.process({.5,-.25});
    assert(dry&&dry->left==.5&&dry->right==-.25);
    // The original null guard never visits the audio kernel. Provisioning a
    // resource alone must not quantize or clamp an otherwise dry float bus.
    stream.prepare(48000);stream.setBase(fx,false);
    const virion::Stereo fractional{.1234567890123,-1.125};
    const auto untouched=stream.process(fractional);
    assert(untouched&&untouched->left==fractional.left&&untouched->right==fractional.right);
}
static void engine(const ab::Resources& resource) {
    auto synth=std::make_unique<virion::Engine>();virion::Patch patch;patch.effects=settings();
    auto stable=synth->patch();assert(!synth->setPatch(patch)&&virion::samePatch(synth->patch(),stable));
    assert(synth->setTI2AnalogBoostWordResource(&resource)&&synth->setPatch(patch));
    assert(!synth->setTI2AnalogBoostWordResource(nullptr));
    assert(!synth->setTI2EffectResearchModels(true));
    stable=synth->patch();patch.effects.expanded=true;
    assert(synth->setPatch(patch)&&synth->patch().effects.expanded);
    assert(synth->setPatch(stable));
    bool rejected=false;try{synth->prepare(96000);}catch(const std::invalid_argument&){rejected=true;}
    assert(rejected&&synth->sampleRate()==48000);
    auto bank=synth->prepareVoiceBank(48000,true,false,false);assert(bank&&bank->setPatch(stable));
    std::array<virion::Stereo,1024> input{};
    std::array<float,1024> left{},right{},splitLeft{},splitRight{};
    for(unsigned i=0;i<input.size();++i)input[i]=signal(i);
    synth->renderEffectsBus(input.data(),left.data(),right.data(),input.size());
    unsigned offset=0;
    for(const auto size:{1u,31u,65u,7u,256u,3u,661u}) {
        bank->renderEffectsBus(input.data()+offset,splitLeft.data()+offset,splitRight.data()+offset,size);
        offset+=size;
    }
    assert(offset==input.size()&&left==splitLeft&&right==splitRight);
    auto neutral=stable;assert(ch::setParameter(neutral,0,0)&&synth->setPatch(neutral));
    synth->renderEffectsBus(input.data(),left.data(),right.data(),128);
    neutral.effects.expanded=true;assert(synth->setPatch(neutral));
    synth->renderEffectsBus(input.data(),left.data(),right.data(),128);
    assert(!synth->setTI2AnalogBoostWordResource(nullptr));
    assert(!synth->setTI2EffectResearchModels(true));
    virion::Effects effects;effects.prepare(48000);assert(effects.setTI2AnalogBoostWordResource(&resource));
    auto fx=settings();fx.characterEnabled=false;effects.setSettings(fx,120,true,true);
    ab::Runtime expected;expected.prepare(48000);assert(expected.setResource(&resource));expected.setBase(fx,false);
    // Isolate the ordinary Effects path: no other effects, identity high-pass.
    for(unsigned i=0;i<1024;++i) {
        const auto actual=effects.process(signal(i));const auto word=expected.process(signal(i));assert(word);
        assert(actual.left==word->left&&actual.right==word->right);
    }
    assert(effects.wetWorkCounts()[unsigned(virion::EffectModule::character)]==1024);
    fx.expanded=true;effects.setSettings(fx,120,true,true);
    expected.prepare(48000);expected.setBase(fx,false);
    const auto expanded=effects.process({.5,-.25});const auto sample=expected.process({.5,-.25});
    assert(sample&&expanded.left==sample->left&&expanded.right==sample->right);
}
static void ordering(const ab::Resources& resource) {
    for(bool expanded:{false,true})for(bool imported:{false,true})for(unsigned scene=0;scene<3;++scene) {
        auto fx=settings(97,85);fx.expanded=expanded;fx.characterEnabled=false;
        if(scene==0){fx.chorusMix=.4;fx.chorusDepthMs=1.7;}
        if(scene==1){fx.delayMix=.4;fx.delaySeconds=.002;fx.delayFeedback=.2;}
        if(scene==2){fx.reverbMix=.4;fx.reverbSize=.3;}
        auto without=fx;without.ti2CharacterRawValid=false;without.characterAmount=0;
        virion::Effects chain,preceding;
        chain.prepare(48000);preceding.prepare(48000);
        assert(chain.setTI2AnalogBoostWordResource(&resource));
        chain.setSettings(fx,120,true,imported);preceding.setSettings(without,120,true,imported);
        ab::Runtime final;final.prepare(48000);assert(final.setResource(&resource));final.setBase(fx,false);
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        for(unsigned i=0;i<16384;++i) {
            const auto input=i<1024?signal(i):virion::Stereo{};
            const auto expected=final.process(preceding.process(input));assert(expected);
            const auto actual=chain.process(input);
            assert(actual.left==expected->left&&actual.right==expected->right);
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    }
}
static void desktopContent(const char* resourcePath,const char* workspace,const ab::Resources& resource) {
    namespace fs=std::filesystem;
    const fs::path root(workspace);assert(!fs::exists(root));fs::create_directories(root);
    const auto target=root/"ti2-analog-boost-word.bin";fs::copy_file(resourcePath,target);
    virion::desktop::Content content(root);assert(content.needs48k());
    auto actual=std::make_unique<virion::Engine>(),expected=std::make_unique<virion::Engine>();
    content.prepare(*actual,48000);assert(expected->setTI2AnalogBoostWordResource(&resource));
    virion::Patch patch;patch.effects=settings();
    assert(actual->supportsTI2AnalogBoost(patch)&&actual->setPatch(patch)&&expected->setPatch(patch));
    std::array<virion::Stereo,256> input{};for(unsigned i=0;i<input.size();++i)input[i]=signal(i);
    std::array<float,256> left{},right{},expectedLeft{},expectedRight{};
    actual->renderEffectsBus(input.data(),left.data(),right.data(),input.size());
    expected->renderEffectsBus(input.data(),expectedLeft.data(),expectedRight.data(),input.size());
    assert(left==expectedLeft&&right==expectedRight);
    bool rejected=false;try{content.prepare(*actual,44100);}catch(const std::invalid_argument&){rejected=true;}
    assert(rejected&&actual->sampleRate()==48000);
    {std::ofstream malformed(target,std::ios::binary|std::ios::app);malformed.put('x');}
    virion::desktop::Content malformed(root);assert(!malformed.needs48k());
    auto missing=std::make_unique<virion::Engine>();malformed.prepare(*missing,48000);
    assert(!missing->supportsTI2AnalogBoost(patch)&&!missing->setPatch(patch));
}
int main(int argc,char** argv) {
    auto resource=fixture();
    if(argc>=2) {std::ifstream input(argv[1],std::ios::binary);auto parsed=ab::loadResources(input);assert(parsed);resource=*parsed;}
    parameters();runtime(resource);engine(resource);ordering(resource);
    if(argc==3)desktopContent(argv[1],argv[2],resource);
    std::cout<<"PASS native Analog Boost parameters/state, retained word owner, both rates, resource/profile rejection and zero allocations\n";
}
