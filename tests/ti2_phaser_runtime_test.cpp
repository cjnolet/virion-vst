#define VIRION_EFFECTS_TEST_COUNTERS
#define VIRION_PRESET_FEATURE_AUDIT
#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/virus_import.hpp"
#include "virion/ti2_classic_phaser.hpp"
#include "allocation_probe.hpp"
#include "ti2_phaser_fixture.hpp"
#include "ti2_equalizer_fixture.hpp"
#include <fstream>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <limits>
#include <memory>
#include <sstream>
#include <vector>

namespace p=virion::ti2_phaser;
namespace {
void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
virion::EffectsSettings fixture(unsigned frequency=42) {
    virion::VirusSingle source;source.parameters[0]=12;
    source.parameters[212]=5;source.parameters[213]=64;source.parameters[214]=37;
    source.parameters[215]=80;source.parameters[216]=uint8_t(frequency);
    source.parameters[217]=64;source.parameters[218]=64;
    return virion::importVirusSingle(source).patch.effects;
}
virion::Stereo input(unsigned frame) {
    // Short, unequal signed-word fixtures for state and routing assertions.
    return {(int((frame*7919u)%1048576u)-524288)/8388608.,
            (int((frame*1213u)%524288u)-262144)/8388608.};
}
using Audio=std::array<std::vector<double>,2>;
Audio render(const p::words::Tables& tables,virion::EffectsSettings settings) {
    p::Runtime runtime;runtime.setTables(&tables);runtime.prepare(48000);
    runtime.setBase(settings,false,false);
    Audio result{{std::vector<double>(8192),std::vector<double>(8192)}};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<result[0].size();++i) {
        const auto value=runtime.process(input(i));check(bool(value),"configured processor admits native bus");
        result[0][i]=value->left;result[1][i]=value->right;
        check(std::isfinite(value->left)&&std::isfinite(value->right),"Phaser output stays finite");
    }
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"Phaser processing allocates nothing");
    check(runtime.allocated()&&runtime.phase()!=0,"Phaser allocates and clocks on the supplied bus");
    return result;
}
Audio bus(const p::words::Tables& tables,bool expanded) {
    virion::Patch patch;patch.effects=fixture();patch.effects.expanded=expanded;
    auto a=std::make_unique<virion::Engine>(),b=std::make_unique<virion::Engine>(),plain=std::make_unique<virion::Engine>();
    const auto eq=virion::test::equalizerFixture();
    for(auto* engine:{a.get(),b.get(),plain.get()})check(engine->setTI2EqualizerTables(&eq),"fixture's independently selected EQ has its own native resource");
    check(a->setTI2PhaserTables(&tables)&&b->setTI2PhaserTables(&tables),"aggregate owner accepts immutable resource");
    for(auto* engine:{a.get(),b.get()})check(engine->setPatch(patch),"aggregate native patch loads");
    auto dry=patch;p::setParameter(dry,4,0);check(plain->setPatch(dry),"fresh native Mix0 needs no resource");
    std::array<virion::Stereo,8192> signal{};for(unsigned i=0;i<signal.size();++i)signal[i]=input(i);
    std::array<float,8192> al{},ar{},bl{},br{},dl{},dr{};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    a->renderEffectsBus(signal.data(),al.data(),ar.data(),signal.size());
    for(unsigned at=0;at<signal.size();) {
        const unsigned n=std::min(37u,unsigned(signal.size())-at);
        b->renderEffectsBus(signal.data()+at,bl.data()+at,br.data()+at,n);at+=n;
    }
    plain->renderEffectsBus(signal.data(),dl.data(),dr.data(),signal.size());
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"aggregate Phaser bus allocates nothing");
    check(al==bl&&ar==br,"aggregate Phaser retains vector cadence across callback splits");
    check(al!=dl || ar!=dr,"aggregate bus uses Phaser without a voice-activity guess");
    check(a->presetEffectWorkForAudit()[size_t(virion::EffectModule::phaser)]>0,"static Phaser records work without a matrix assignment");
    check(a->setPatch(dry),"allocated Phaser retains its native clock at original Mix0");
    check(!a->setTI2EffectResearchModels(true),"research edit rejects a retained native Phaser clock at Mix0");
    a->noteOn(60,100);check(!a->setTI2PhaserTables(nullptr),"active resource replacement is rejected");a->panic();
    return {{std::vector<double>(al.begin(),al.end()),std::vector<double>(ar.begin(),ar.end())}};
}
}
int main(int argc,char** argv) {
    const auto synthetic=virion::test::phaserFixture();check(bool(synthetic),"synthetic resource validates");auto tables=*synthetic;
    if(argc==2) {
        std::ifstream file(argv[1],std::ios::binary);std::vector<uint8_t> data((std::istreambuf_iterator<char>(file)),{});
        const auto actual=p::words::Tables::parse(data.data(),data.size());check(bool(actual),"supplied local resource validates");tables=*actual;
    } else check(argc==1,"optional argument is a private Phaser resource");
    for(unsigned raw=0;raw<128;++raw) {
        auto fx=fixture(raw);check(fx.ti2PhaserRawValid && fx.ti2PhaserFrequencyRaw==raw,"all original frequency bytes survive import");
        p::Runtime runtime;runtime.setTables(&tables);runtime.setBase(fx,false,false);
        check(runtime.controls().frequency==raw,"all128 source coordinates survive the non-injective UI carrier");
        virion::Patch patch;patch.effects=fx;std::ostringstream saved;check(virion::saveSparsePreset(saved,patch),"Phaser metadata saves");
        std::istringstream source(saved.str());virion::Patch restored;
        check(virion::loadPreset(source,restored)&&virion::samePatch(patch,restored),"Phaser metadata round-trips");
        virion::VirusSingle axes;axes.parameters[0]=12;axes.parameters[212]=uint8_t(raw%6);
        for(unsigned index=213;index<=218;++index)axes.parameters[index]=uint8_t(raw);
        const auto controls=virion::importVirusSingle(axes).patch.effects;
        runtime.setBase(controls,false,false);const auto projected=runtime.controls();
        check(projected.frequency==raw && projected.depth==raw && projected.spread==raw &&
              projected.rate==raw && projected.mix==raw && projected.feedback==raw && projected.stage==raw%6,
              "all128 values of every original Phaser axis survive the native control bridge");
    }
    auto settings=fixture(127);settings.ti2PhaserFrequencyEdited=true;
    p::Runtime edited;edited.setTables(&tables);edited.setBase(settings,false,false);
    check(edited.controls().frequency<127,"explicit native frequency replaces retained high source coordinate");
    edited.setBase(fixture(127),false,false);std::array<double,128> offsets{};offsets[105]=-1;
    edited.setMatrix(offsets,true);check(edited.controls().frequency==0,"matrix frequency reaches its lower endpoint from retained raw127");
    edited.setBase(fixture(0),false,false);offsets[105]=1;edited.setMatrix(offsets,true);
    check(edited.controls().frequency==127,"matrix frequency reaches its upper endpoint beyond the old UI ceiling");
    edited.setMatrix(offsets,false);check(edited.controls().frequency==0,"inactive assignments cannot leak old Phaser offsets");
    for(unsigned destination=102;destination<=107;++destination) {
        for(double offset:{-1.,1.}) {
            edited.setBase(fixture(64),false,false);offsets.fill(0.);offsets[destination]=offset;
            edited.setMatrix(offsets,true);const auto c=edited.controls();
            const std::array<unsigned,6> axes{{c.mix,c.rate,c.depth,c.frequency,c.feedback,c.spread}};
            check(axes[destination-102]==(offset<0?0u:127u),"every Phaser matrix destination reaches both endpoints");
            edited.setMatrix(offsets,false);const auto dry=edited.controls();
            const std::array<unsigned,6> restored{{dry.mix,dry.rate,dry.depth,dry.frequency,dry.feedback,dry.spread}};
            const std::array<unsigned,6> base{{64,37,80,64,64,64}};
            check(restored==base,"disabling a Phaser assignment restores every base axis");
        }
    }
    std::istringstream old("VirionPatch 3\n");virion::Patch restored;
    check(virion::loadPreset(old,restored)&&!restored.effects.ti2PhaserRawValid,"old native states have no original Phaser metadata");
    virion::Patch densePatch;densePatch.effects=fixture();std::ostringstream dense;
    check(virion::savePreset(dense,densePatch),"dense Phaser state saves");
    std::istringstream lines(dense.str());std::string line,legacy,partial;
    while(std::getline(lines,line)) {
        if(line.rfind("effects.ti2Phaser",0)!=0)legacy+=line+'\n';
        if(line.rfind("effects.ti2PhaserStageRaw ",0)!=0)partial+=line+'\n';
    }
    std::istringstream legacyInput(legacy),partialInput(partial);
    check(virion::loadPreset(legacyInput,restored)&&!restored.effects.ti2PhaserRawValid,"dense old state defaults the entire absent metadata group");
    check(!virion::loadPreset(partialInput,restored),"partial dense Phaser metadata is rejected");
    for(const char* field:{"effects.ti2PhaserFrequencyRaw 128","effects.ti2PhaserStageRaw 6","effects.ti2PhaserRawValid 2"}) {
        std::istringstream invalid(std::string("VirionPatch 3\n")+field+"\n");
        check(!virion::loadPreset(invalid,restored),"invalid Phaser metadata is rejected");
    }
    const auto reference=render(tables,fixture());
    auto disabled=fixture();disabled.phaserEnabled=false;
    check(render(tables,disabled)==reference,"Virion bypass metadata cannot disable an authored native Phaser");
    {
        // Isolate Phaser admission from the imported fixture's separate EQ.
        auto wet=fixture();
        check(virion::ti2::equalizer::setParameters(wet,{64,64,64,64,64,64,64}),"isolated Phaser fixture has native neutral EQ");
        virion::Effects missing;missing.prepare(48000);missing.setSettings(wet,120,true);
        const auto unavailable=missing.process({.125,-.0625});
        check(unavailable.left==0&&unavailable.right==0,"direct native wet Phaser rejects missing resources without a dry substitute");
        for(auto modules:{0u,virion::Effects::tiLegacyModuleForMatrixDestination(102)}) {
            virion::Effects direct;direct.prepare(48000);direct.setTI2PhaserTables(&tables);
            auto expanded=wet;expanded.expanded=true;
            direct.setSettings(expanded,120,true);
            p::Runtime oracle;oracle.setTables(&tables);oracle.prepare(48000);oracle.setBase(wet,false,false);
            for(unsigned i=0;i<129;++i) {
                const auto actual=direct.process(input(i));
                const auto expected=oracle.process(input(i));
                check(expected && actual.left==expected->left && actual.right==expected->right,
                      "expanded Phaser uses the original processor at the insert slot");
            }
            direct.reset();
            check(p::setParameter(expanded,4,0),"expanded wake-up fixture starts at dry native Mix");
            direct.setTILegacyModules(modules);direct.setSettings(expanded,120,true);
            std::array<double,128> matrix{};matrix[102]=.25;direct.setTIMatrixModulation(matrix);
            oracle.reset();oracle.setBase(expanded,false,false);oracle.setMatrix(matrix,true);
            const auto actual=direct.process({.125,-.0625});
            const auto expected=oracle.process({.125,-.0625});
            check(expected && actual.left==expected->left && actual.right==expected->right,
                  "expanded Phaser applies native Mix modulation to an initially dry insert");
        }
    }
    for(unsigned axis=0;axis<7;++axis) {
        auto fx=fixture();
        constexpr unsigned edits[]{70,25,0,90,108,37,1};
        check(p::setParameter(fx,axis,edits[axis]),"native axis edit succeeds");
        check(render(tables,fx)!=reference,"every Phaser control changes processor output");
    }
    p::Runtime runtime;runtime.setTables(&tables);auto fx=fixture();p::setParameter(fx,4,0);runtime.setBase(fx,false,false);
    for(unsigned i=0;i<128;++i){const auto x=input(i);const auto y=runtime.process(x);check(y&&y->left==x.left&&y->right==x.right,"fresh Mix0 is exact dry");}
    check(!runtime.allocated()&&runtime.phase()==0,"fresh Mix0 does not allocate or clock");
    p::setParameter(fx,4,64);runtime.setBase(fx,false,false);check(bool(runtime.process({})),"positive Mix admits a zero-valued bus");
    check(runtime.allocated()&&runtime.phase()!=0,"allocation is independent of input amplitude and voices");
    const auto phase=runtime.phase();p::setParameter(fx,4,0);runtime.setBase(fx,false,false);
    for(unsigned i=0;i<128;++i){const auto x=input(i);const auto y=runtime.process(x);check(y&&y->left==x.left&&y->right==x.right,"allocated Mix0 emits exact dry");}
    check(runtime.phase()!=phase,"allocated Mix0 preserves a running clock");runtime.reset();check(!runtime.allocated()&&runtime.phase()==0,"explicit native reset starts a fresh phase0 instance");
    for(double rate:{44100.,96000.}) {runtime.prepare(rate);runtime.setBase(fixture(),false,false);check(!runtime.process({.1,-.2}),"native runtime rejects unsupported engine rates");}
    runtime.prepare(48000);runtime.setBase(fixture(),true,false);
    check(bool(runtime.process({.1,-.2})),"expanded topology admits the original Phaser");
    runtime.setBase(fixture(),true,true);
    check(!runtime.process({.1,-.2}),"research topology cannot substitute for original controls");
    auto approximate=fixture();approximate.ti2PhaserRawValid=false;
    runtime.setBase(approximate,true,false);
    check(!runtime.process({.1,-.2}),"authored expanded controls retain their separate Phaser");
    check(p::Runtime::busWord(-2)==-8388608 && p::Runtime::busWord(2)==8388607,"native float bridge saturates at signed24");
    check(p::Runtime::busWord(std::numeric_limits<double>::quiet_NaN())==0,"nonfinite input has the declared zero fallback");
    {
        auto engine=std::make_unique<virion::Engine>();virion::Patch patch;patch.effects=fixture();
        const auto eq=virion::test::equalizerFixture();
        check(engine->setTI2EqualizerTables(&eq),"Phaser admission fixture provisions its nonneutral EQ independently");
        const auto before=engine->patch();
        check(!engine->setPatch(patch)&&virion::samePatch(before,engine->patch()),"native wet Phaser rejects absent tables atomically");
        auto dry=patch;p::setParameter(dry,4,0);
        check(engine->setPatch(dry),"dry native Phaser admits no-resource playback");
        dry.tiModulation.enabled=true;dry.tiModulation.slots[0].source=24;dry.tiModulation.slots[0].destinations[0]=102;
        check(!engine->setPatch(dry),"zero-base matrix Mix receiver requires native tables");
        dry.tiModulation.enabled=false;dry.matrixMode=virion::MatrixMode::ti;
        check(!engine->setPatch(dry),"explicit TI matrix owns receivers even when fixed modulation is disabled");
        dry.tiModulation.enabled=true;dry.matrixMode=virion::MatrixMode::native;
        dry.tiModulation.slots={};dry.tiModulation.softDestinations[0]=94;
        check(!engine->setPatch(dry),"zero-base Soft Knob Mix receiver requires native tables even with a separate native matrix");
        dry.tiModulation.softDestinations={};dry.tiModulation.lfos[0].destination=102;
        check(!engine->setPatch(dry),"zero-base assignable LFO Mix receiver requires native tables");
        check(engine->setTI2PhaserTables(&tables)&&engine->setPatch(patch),"native Phaser admits a supported resource-backed patch");
        const auto bank=engine->prepareVoiceBank(48000.,false,true,false);
        check(bank && bank->supportsTI2Phaser(patch) && bank->syncIdleVoiceBankFrom(*engine),
              "voice-bank provisioning copies immutable Phaser tables and admits the shared native patch");
        check(!engine->setTI2PhaserTables(nullptr),"required Phaser resource cannot be removed while idle");
        check(!engine->setTI2EffectResearchModels(true),"research profile cannot substitute for authored native Phaser");
        auto expanded=patch;expanded.effects.expanded=true;
        check(engine->setPatch(expanded),"expanded topology admits resource-backed native Phaser");
        bool rejected=false;try{engine->prepare(44100);}catch(const std::invalid_argument&){rejected=true;}
        check(rejected&&engine->sampleRate()==48000.,"unsupported Phaser rate rejects before changing the engine");
    }
    for(unsigned axis=0;axis<7;++axis)for(unsigned raw=0;raw<=(axis==6?5u:127u);++raw) {
        virion::Patch patch;patch.effects=fixture();patch.ti2OriginalParameters.present=true;patch.ti2OriginalParameters.values.fill(17);
        const auto before=patch;
        check(p::setParameter(patch,axis,raw)&&p::parameter(patch.effects,axis)==raw,"native editor preserves every source coordinate");
        check(patch.ti2OriginalParameters.values[p::parameterOrdinals[axis]]==raw,"native editor updates its original byte");
        for(unsigned i=0;i<512;++i)if(i!=p::parameterOrdinals[axis])
            check(patch.ti2OriginalParameters.values[i]==before.ti2OriginalParameters.values[i],"native edit preserves unrelated original bytes");
        const auto valid=patch;
        check(!p::setParameter(patch,axis,axis==6?6:128)&&virion::samePatch(valid,patch),"invalid native axis edit rejects atomically");
    }
    {
        virion::Patch old;old.effects=fixture(127);old.effects.ti2PhaserFrequencyEdited=true;
        old.effects.phaserFrequencyHz=9000.;old.ti2OriginalParameters.present=true;
        const auto migrated=p::parameter(old.effects,0);
        check(p::setParameter(old,4,64)&&!old.effects.ti2PhaserFrequencyEdited &&
              p::parameter(old.effects,0)==migrated && old.ti2OriginalParameters.values[216]==migrated,
              "editing a different axis migrates a historical frequency gesture into native state without resurrecting old bytes");
    }
    check(bus(tables,false)==bus(tables,true),"native Phaser and EQ alone are sample-identical in both chains");
    std::cout<<"PASS: original control metadata, all Phaser axes, aggregate bus, cadence, Mix0 lifecycle, profiles and zero allocations\n";
}
