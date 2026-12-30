#define VIRION_EFFECTS_TEST_COUNTERS
#define VIRION_PRESET_FEATURE_AUDIT
#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/virus_import.hpp"
#include "virion/ti2_classic_phaser.hpp"
#include "allocation_probe.hpp"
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
p::words::Tables synthetic() {
    // Synthetic stable coefficient axes, not extracted firmware data.
    std::vector<uint8_t> data(p::words::Tables::byteSize);
    const auto store=[&](unsigned at,uint32_t word,unsigned bytes) {
        for(unsigned i=0;i<bytes;++i)data[at+i]=uint8_t(word>>(8*i));
    };
    for(unsigned i=0;i<8;++i)store(i*4,p::words::Tables::header[i],4);
    const auto word=[&](unsigned at,int32_t value){store(32+at*3,uint32_t(value),3);};
    for(unsigned i=0;i<224;++i)word(i,0x100000+int32_t(i)*2048);
    for(unsigned i=0;i<32;++i)word(224+i,-0x200000+int32_t(i)*0x18000);
    for(unsigned i=0;i<128;++i) {
        word(257+i,1000+int32_t(i)*1000);
        const auto mix=virion::ti2::classicPhaserMixWords(i);
        word(385+i,mix[0]);word(513+i,mix[1]);
    }
    word(641,0x300000);word(642,-0x200000);word(643,0x100000);
    for(unsigned i=0;i<10;++i)word(644+i,128+int32_t(i)*16);
    const auto result=p::words::Tables::parse(data.data(),data.size());
    check(bool(result),"synthetic resource validates");return *result;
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
void bus(const p::words::Tables& tables) {
    virion::Patch patch;patch.effects=fixture();
    auto a=std::make_unique<virion::Engine>(),b=std::make_unique<virion::Engine>(),plain=std::make_unique<virion::Engine>();
    for(auto* engine:{a.get(),b.get(),plain.get()}){check(engine->setPatch(patch),"aggregate patch loads");engine->prepare(48000);}
    check(a->setTI2PhaserTables(&tables)&&b->setTI2PhaserTables(&tables),"aggregate owner accepts immutable resource");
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
    a->noteOn(60,100);check(!a->setTI2PhaserTables(nullptr),"active resource replacement is rejected");a->panic();
}
}
int main(int argc,char** argv) {
    auto tables=synthetic();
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
    for(unsigned axis=0;axis<7;++axis) {
        auto fx=fixture();
        if(axis==0)fx.phaserFrequencyHz*=2;
        if(axis==1)fx.phaserDepth=.2;
        if(axis==2)fx.phaserSpread=0;
        if(axis==3)fx.phaserRateHz*=2;
        if(axis==4)fx.phaserMix=.85;
        if(axis==5)fx.phaserFeedback=-.4;
        if(axis==6)fx.phaserStages=2;
        check(render(tables,fx)!=reference,"every Phaser control changes processor output");
    }
    p::Runtime runtime;runtime.setTables(&tables);auto fx=fixture();fx.phaserMix=0;runtime.setBase(fx,false,false);
    for(unsigned i=0;i<128;++i){const auto x=input(i);const auto y=runtime.process(x);check(y&&y->left==x.left&&y->right==x.right,"fresh Mix0 is exact dry");}
    check(!runtime.allocated()&&runtime.phase()==0,"fresh Mix0 does not allocate or clock");
    fx.phaserMix=.5;runtime.setBase(fx,false,false);check(bool(runtime.process({})),"positive Mix admits a zero-valued bus");
    check(runtime.allocated()&&runtime.phase()!=0,"allocation is independent of input amplitude and voices");
    const auto phase=runtime.phase();fx.phaserMix=0;runtime.setBase(fx,false,false);
    for(unsigned i=0;i<128;++i){const auto x=input(i);const auto y=runtime.process(x);check(y&&y->left==x.left&&y->right==x.right,"allocated Mix0 emits exact dry");}
    check(runtime.phase()!=phase,"allocated Mix0 preserves a running clock");runtime.reset();check(!runtime.allocated()&&runtime.phase()==0,"explicit native reset starts a fresh phase0 instance");
    for(double rate:{44100.,96000.}) {runtime.prepare(rate);runtime.setBase(fixture(),false,false);check(!runtime.process({.1,-.2}),"other engine rates retain the existing path");}
    runtime.prepare(48000);for(unsigned profile=0;profile<2;++profile){runtime.setBase(fixture(),profile==0,profile==1);check(!runtime.process({.1,-.2}),"expanded and research profiles retain their existing processors");}
    check(p::Runtime::busWord(-2)==-8388608 && p::Runtime::busWord(2)==8388607,"native float bridge saturates at signed24");
    check(p::Runtime::busWord(std::numeric_limits<double>::quiet_NaN())==0,"nonfinite input has the declared zero fallback");
    bus(tables);
    std::cout<<"PASS: original control metadata, all Phaser axes, aggregate bus, cadence, Mix0 lifecycle, profiles and zero allocations\n";
}
