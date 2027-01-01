#define VIRION_EFFECTS_TEST_COUNTERS
#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/virus_import.hpp"
#include "allocation_probe.hpp"
#include "ti2_equalizer_fixture.hpp"
#include "ti2_distortion_common_fixture.hpp"
#include "ti2_distortion_legacy_rate_fixture.hpp"
#include "ti2_distortion_legacy_common_fixture.hpp"
#include "../desktop/DesktopParameters.hpp"
#include "../mpc/Virion/src/EqPlot.hpp"
#include <cassert>
#include <complex>
#include <fstream>
#include <iostream>
#include <iterator>
#include <memory>
#include <sstream>
#include <vector>

namespace e=virion::ti2::equalizer;
namespace c=virion::ti2::classic_eq_phaser;
static virion::EffectsSettings settings(){
    virion::EffectsSettings fx;
    assert(e::setParameters(fx,{80,64,80,64,64,80,64}));
    return fx;
}
static virion::Stereo input(unsigned i){
    return {(int(i*7919u%1048576u)-524288)/8388608.,(int(i*1213u%524288u)-262144)/8388608.};
}
static void parameterState(){
    virion::VirusSingle source;source.parameters[0]=12;
    auto patch=virion::importVirusSingle(source).patch;
    assert(patch.effects.ti2EqualizerRawValid);
    for(unsigned axis=0;axis<7;++axis)for(unsigned raw=0;raw<128;++raw){
        assert(e::setParameter(patch,axis,raw));
        assert(e::parameter(patch,axis)==raw && patch.ti2OriginalParameters.values[e::parameterOrdinals[axis]]==raw);
        std::ostringstream saved;assert(virion::saveSparsePreset(saved,patch));
        std::istringstream text(saved.str());virion::Patch restored;
        assert(virion::loadPreset(text,restored)&&virion::samePatch(patch,restored));
        assert(e::parameter(restored,axis)==raw);
    }
    const auto held=patch;
    assert(!e::setParameter(patch,7,0)&&!e::setParameter(patch,0,128)&&virion::samePatch(patch,held));
    virion::Patch portable;assert(!portable.ti2OriginalParameters.present);
    assert(e::setParameter(portable,1,65)&&e::parameter(portable,1)==65&&!portable.ti2OriginalParameters.present);
    const auto odd=portable.effects.eqLowFrequencyHz;
    assert(e::setParameter(portable,1,64)&&portable.effects.eqLowFrequencyHz==odd&&e::parameter(portable,1)==64);
    // Old states recover the exact original odd byte only when their visible
    // carrier still matches. A portable edit must survive migration.
    patch=held;patch.effects.ti2EqualizerRawValid=false;
    patch.ti2OriginalParameters.values[173]=65;patch.effects.eqLowFrequencyHz=e::lowFrequencyDisplay(65);
    assert(e::parameter(patch,1)==65);
    patch.effects.eqLowFrequencyHz=458;assert(e::parameter(patch,1)==126);
    for(const auto id:{84u,85u,86u}) {
        const auto* control=virion::desktop::findParameter(id);assert(control);
        assert(control->minimum==0&&control->maximum==127&&control->steps==127);
        for(unsigned raw=0;raw<128;++raw){
            control->write(patch,control->toPlain(raw/127.));
            assert(control->read(patch)==raw && patch.ti2OriginalParameters.values[unsigned(control->ti2OriginalOrdinal)]==raw);
        }
    }
    std::ostringstream dense;assert(virion::savePreset(dense,held));
    std::istringstream lines(dense.str());std::string line,legacy,partial;
    while(std::getline(lines,line)) {
        if(line.rfind("effects.ti2Eq",0)!=0)legacy+=line+'\n';
        if(line.rfind("effects.ti2EqLowGainRaw ",0)!=0)partial+=line+'\n';
    }
    virion::Patch restored;
    std::istringstream old(legacy),incomplete(partial);
    assert(virion::loadPreset(old,restored)&&!restored.effects.ti2EqualizerRawValid);
    const auto stable=restored;
    assert(!virion::loadPreset(incomplete,restored)&&virion::samePatch(restored,stable));
    for(const auto* field:{"effects.ti2EqLowGainRaw 128","effects.ti2EqLowGainRaw -1",
            "effects.ti2EqLowGainRaw 1.5","effects.ti2EqualizerRawValid 2"}) {
        std::istringstream invalid(std::string("VirionPatch 3\n")+field+'\n');
        assert(!virion::loadPreset(invalid,restored)&&virion::samePatch(restored,stable));
    }
}
static void runtime(const e::Tables& tables){
    auto fx=settings();e::Runtime streaming;streaming.prepare(48000);assert(streaming.setTables(&tables));
    streaming.setBase(fx,false);
    c::State state;state.X(0x37)=state.Y(0x37)=state.Y(0x3d)=0x400000;
    c::Context ctx;ctx.enabled48085=1;ctx.rate484B7=tables.rateOffset;
    c::WriteJournal writes;std::array<double,128> offsets{};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned vector=0;vector<1024;++vector){
        auto raw=std::array<unsigned,7>{{80,64,80,64,64,80,64}};
        raw[vector/128%7]=vector%128;assert(e::setParameters(fx,raw));
        streaming.setBase(fx,false);
        if(vector>=896)for(unsigned i=0;i<3;++i)offsets[117+i]=(int(vector%17)-8)/37.;
        streaming.setMatrix(offsets,vector>=896);
        for(unsigned i=0;i<7;++i)assert(c::receive(state,tables.original,e::parameterOrdinals[i],streaming.controls()[i],writes)==c::Status::applied);
        c::Stereo expected{};
        for(unsigned i=0;i<64;++i){const auto sample=input(64*vector+i);expected[0][i]=e::Runtime::busWord(sample.left);expected[1][i]=e::Runtime::busWord(sample.right);}
        assert(c::equalize(state,tables.original,ctx,expected));
        for(unsigned i=0;i<64;++i){
            const auto actual=streaming.process(input(64*vector+i));assert(actual);
            assert(actual->left==expected[0][i]/8388608.&&actual->right==expected[1][i]/8388608.);
        }
        assert(streaming.state().x==state.x && streaming.state().y==state.y && streaming.scratch().gainXF==ctx.scratch.gainXF);
    }
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    assert(streaming.started()&&streaming.index()==0);
    auto copy=streaming;
    for(unsigned i=0;i<65;++i){const auto a=streaming.process(input(i)),b=copy.process(input(i));assert(a&&b&&a->left==b->left&&a->right==b->right);}
    copy.reset();assert(copy.index()==0&&!copy.started()&&streaming.started());
}
static void displayResponse(const e::Tables& tables){
    // Compare the displayed small-signal response with the independent
    // original block processor's impulse. No fitted gain or alignment.
    // 4096 samples and 0.5dB cover finite truncation and signed-word rounding.
    double maximumError=0;
    for(const auto& raw:{std::array<unsigned,7>{64,64,64,64,64,64,64},
                        std::array<unsigned,7>{112,64,120,72,50,16,64},
                        std::array<unsigned,7>{48,64,48,64,64,48,64}}) {
        virion::Patch patch;assert(e::setParameters(patch.effects,raw));
        const auto curve=virion_visual::equalizerResponse(patch,48000,&tables);
        patch.effects.expanded=true;
        assert(curve==virion_visual::equalizerResponse(patch,48000,&tables));
        c::State state;state.X(0x37)=state.Y(0x37)=state.Y(0x3d)=0x400000;
        c::Context context;context.enabled48085=1;context.rate484B7=tables.rateOffset;
        c::WriteJournal writes;
        for(unsigned axis=0;axis<7;++axis)
            assert(c::receive(state,tables.original,e::parameterOrdinals[axis],int(raw[axis]*65536),writes)==c::Status::applied);
        std::array<std::complex<double>,virion_visual::eqResponsePoints> response{},phase{},stride{};
        phase.fill(1.);
        for(unsigned point=0;point<stride.size();++point)
            stride[point]=std::polar(1.,-2*virion::pi*virion_visual::equalizerFrequency(point)/48000.);
        constexpr int impulse=1<<21;
        for(unsigned block=0;block<64;++block) {
            c::Stereo audio{};if(!block)audio[0][0]=audio[1][0]=impulse;
            assert(c::equalize(state,tables.original,context,audio));
            for(auto sample:audio[0]) {
                assert(sample>-8388608 && sample<8388607);
                for(unsigned point=0;point<response.size();++point) {
                    response[point]+=double(sample)*phase[point];phase[point]*=stride[point];
                }
            }
        }
        for(unsigned point=0;point<response.size();++point) {
            const auto measured=std::clamp(20*std::log10(std::max(std::abs(response[point])/impulse,1e-15)),-36.,36.);
            const auto displayed=(double(curve[point])-.5)*72;
            if(std::abs(measured-displayed)>.5)
                std::cerr<<"EQ display raw="<<raw[0]<<','<<raw[2]<<','<<raw[5]
                         <<" frequency="<<virion_visual::equalizerFrequency(point)
                         <<" measured="<<measured<<" displayed="<<displayed<<'\n';
            maximumError=std::max(maximumError,std::abs(measured-displayed));
        }
    }
    std::cout<<"Native EQ display/original impulse maximum error dB="<<maximumError<<'\n';
    assert(maximumError<.5);
}
static void displaySharpResponse(const e::Tables& tables){
    using namespace virion_visual;
    using namespace virion_editor_plot;
    constexpr int tileSteps=eqTileWidth*coordinateScale;
    constexpr int totalSteps=tileSteps*int(eqTileCount);
    EqualizerPlot plot;
    double maximumError=0.;
    for(const auto gain:{0u,127u})for(unsigned center=0;center<128;++center) {
        virion::Patch patch;
        assert(e::setParameters(patch.effects,{112,90,gain,center,127,16,48}));
        const auto bands=virion::Effects::baseEqualizerCoefficients(patch,48000.,&tables);
        const auto paths=plot.response(bands,48000.);
        int previousX=0,previousY=0;
        for(std::size_t i=0;i<paths.size();++i) {
            if(!paths[i])continue;
            std::string text;
            assert(formatEqualizerPath(paths[i],text) && !text.empty() && text.size()<=31);
            const auto start=readPoint(paths[i],0);
            const auto end=readPoint(paths[i],1);
            const int origin=int(i/eqSegmentsPerTile)*tileSteps;
            assert(origin+start.x==previousX && (!previousX || previousY==start.y));
            assert(start.x<end.x && end.x<=tileSteps);
            for(int x=start.x;x<end.x;++x) {
                const auto position=(origin+x+.5)/totalSteps;
                const auto exact=equalizerLevel(bands,equalizerDelay(equalizerFrequencyAt(position),48000.));
                const auto y=start.y+(end.y-start.y)*(x+.5-start.x)/(end.x-start.x);
                const auto plotted=1.-y/((eqPlotHeight-1)*coordinateScale);
                maximumError=std::max(maximumError,2*eqResponseRangeDb*std::abs(plotted-exact));
            }
            previousX=origin+end.x;previousY=end.y;
        }
        assert(previousX==totalSteps);
    }
    std::cout<<"Adaptive EQ plot, high-Q cuts and boosts across all 128 centers, max error dB="<<maximumError<<'\n';
    assert(maximumError<1.1);
}
static void legacyMasterBypass(const e::Tables& tables){
    constexpr auto eqWork=unsigned(virion::EffectModule::equalizer);
    const auto common=distortion_native_fixture::commonTables();
    const auto legacy=distortion_native_fixture::legacyRateTables();
    const auto legacyCommon=distortion_native_fixture::legacyCommonTables();
    for(bool expanded:{false,true})for(unsigned type:{0u,7u,9u,14u,16u}) {
        auto fx=settings();
        fx.expanded=expanded;
        fx.distortionEnabled=type!=0;
        fx.distortionType=std::uint8_t(type);
        fx.distortionMix=1;fx.drive=type==14?1.:3.;
        fx.chorusEnabled=fx.phaserEnabled=fx.delayEnabled=fx.reverbEnabled=false;
        // This case has no stored gain boost. Only the Mid Gain route can make it wet.
        if(!type)assert(e::setParameters(fx,{64,64,64,64,64,64,64}));
        fx.ti2EqualizerRawValid=false;
        auto off=fx;off.eqEnabled=false;
        auto bandsOff=fx;
        bandsOff.eqLowEnabled=bandsOff.eqMidEnabled=bandsOff.eqHighEnabled=false;
        std::array<double,128> offsets{};
        offsets[117]=.125;
        virion::Effects subject,reference;
        for(auto* effects:{&subject,&reference}) {
            effects->prepare(48000);
            assert(effects->setTI2EqualizerTables(&tables));
            assert(effects->setTI2CommonDistortionTables(&common));
            assert(effects->setTI2LegacyReducerTables(&legacy));
            assert(effects->setTI2LegacyCommonDistortionTables(&legacyCommon));
            effects->setTILegacyModules(virion::Effects::tiLegacyModuleForMatrixDestination(117));
            effects->setSettings(fx,120,true,true);
            effects->setTIMatrixModulation(offsets);
        }
        for(unsigned frame=0;frame<128;++frame) {
            const auto sample=input(frame);
            const auto wet=subject.process(sample),expected=reference.process(sample);
            assert(wet.left==expected.left&&wet.right==expected.right);
        }
        const auto wetWork=subject.wetWorkCounts()[eqWork];
        assert(wetWork>0);
        subject.setSettings(off,120,true,true);
        reference.setSettings(bandsOff,120,true,true);
        // An update to the route while bypassed must not restore wet processing.
        offsets[117]=.25;
        subject.setTIMatrixModulation(offsets);
        reference.setTIMatrixModulation(offsets);
        for(unsigned frame=128;frame<256;++frame) {
            const auto sample=input(frame);
            const auto bypassed=subject.process(sample),expected=reference.process(sample);
            assert(bypassed.left==expected.left&&bypassed.right==expected.right);
            if(!type)assert(bypassed.left==sample.left&&bypassed.right==sample.right);
        }
        assert(subject.wetWorkCounts()[eqWork]==wetWork);
        subject.setSettings(fx,120,true,true);
        reference.setSettings(fx,120,true,true);
        for(unsigned frame=256;frame<384;++frame) {
            const auto sample=input(frame);
            const auto restored=subject.process(sample),expected=reference.process(sample);
            assert(restored.left==expected.left&&restored.right==expected.right);
        }
        assert(subject.wetWorkCounts()[eqWork]>wetWork);

        virion::Patch patch;patch.effects=fx;
        const auto response=virion_visual::equalizerResponse(patch,48000,&tables);
        patch.effects=off;
        const auto flat=virion_visual::equalizerResponse(patch,48000,&tables);
        for(const auto point:flat)assert(point==.5f);
        patch.effects.eqEnabled=true;
        assert(response==virion_visual::equalizerResponse(patch,48000,&tables));
    }
}
static void nativeCoordinatesOwnProcessing(const e::Tables& tables){
    constexpr auto eqWork=unsigned(virion::EffectModule::equalizer);
    unsigned checkedSamples=0;
    for(const bool expanded:{false,true}) {
        auto fx=settings();fx.expanded=expanded;fx.distortionType=0;
        fx.chorusMix=fx.phaserMix=fx.delayMix=fx.reverbMix=0;
        virion::Effects subject,reference;
        e::Runtime stream,original;
        for(auto* effects:{&subject,&reference}) {
            effects->prepare(48000);assert(effects->setTI2EqualizerTables(&tables));
            effects->setSettings(fx,120,true,true);
        }
        for(auto* runtime:{&stream,&original}) {
            runtime->prepare(48000);assert(runtime->setTables(&tables));runtime->setBase(fx,false);
        }
        virion::Patch patch;patch.effects=fx;
        const auto curve=virion_visual::equalizerResponse(patch,48000,&tables);
        std::array<double,128> offsets{};
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        // Change every retained bypass combination while the original word
        // histories and vector clock are already running. None is a TI2
        // receiver and none may suppress a native gain or modulation edit.
        for(unsigned mask=0;mask<16;++mask) {
            auto retained=fx;
            retained.eqEnabled=bool(mask&1);retained.eqLowEnabled=bool(mask&2);
            retained.eqMidEnabled=bool(mask&4);retained.eqHighEnabled=bool(mask&8);
            subject.setSettings(retained,120,true,true);
            reference.setSettings(fx,120,true,true);
            stream.setBase(retained,false);original.setBase(fx,false);
            offsets[117]=double(mask%3)/32.;offsets[118]=-double(mask%4)/64.;offsets[119]=double(mask%5)/64.;
            subject.setTIMatrixModulation(offsets);reference.setTIMatrixModulation(offsets);
            stream.setMatrix(offsets,true);original.setMatrix(offsets,true);
            assert(e::enabledBands(retained)==7u);
            for(unsigned axis=0;axis<7;++axis)assert(e::processingParameter(retained,axis)==e::parameter(fx,axis));
            const auto before=subject.wetWorkCounts()[eqWork];
            for(unsigned sample=0;sample<97;++sample) {
                const auto value=input(mask*97+sample);
                const auto a=subject.process(value),b=reference.process(value);
                assert(a.left==b.left&&a.right==b.right);
                const auto c=stream.process(value),d=original.process(value);assert(c&&d);
                assert(c->left==d->left&&c->right==d->right&&stream.index()==original.index());
                assert(stream.state().x==original.state().x&&stream.state().y==original.state().y);
                ++checkedSamples;
            }
            assert(subject.wetWorkCounts()[eqWork]>before);
            patch.effects=retained;
            assert(curve==virion_visual::equalizerResponse(patch,48000,&tables));
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    }
    const auto* retained=virion::desktop::findParameter(95);
    assert(retained&&retained->legacyStorageOnly);
    std::cout<<"Native EQ retained-flag invariance: "<<checkedSamples<<" samples, all16 masks, ordinary/expanded audio, histories, clocks, modulation, curves and no allocations\n";
}
static void aggregate(const e::Tables& tables){
    auto patch=virion::Patch{};patch.effects=settings();
    auto a=std::make_unique<virion::Engine>(),b=std::make_unique<virion::Engine>();
    const auto before=a->patch();assert(!a->setPatch(patch)&&virion::samePatch(a->patch(),before));
    assert(a->setTI2EqualizerTables(&tables)&&b->setTI2EqualizerTables(&tables));
    assert(a->setPatch(patch)&&b->setPatch(patch));
    auto worker=a->prepareVoiceBank(48000,false,false,false);assert(worker&&worker->setPatch(patch));
    assert(!a->setTI2EqualizerTables(nullptr));
    assert(!a->setTI2EffectResearchModels(true));
    try{a->prepare(44100);assert(false);}catch(const std::invalid_argument&){}
    assert(a->sampleRate()==48000&&virion::samePatch(a->patch(),patch));
    std::array<virion::Stereo,4096> signal{};
    std::array<float,4096> al{},ar{},bl{},br{};
    for(unsigned i=0;i<signal.size();++i)signal[i]=input(i);
    e::Runtime reference;reference.prepare(48000);assert(reference.setTables(&tables));reference.setBase(patch.effects,false);
    a->renderEffectsBus(signal.data(),al.data(),ar.data(),signal.size());
    for(unsigned at=0;at<signal.size();){const unsigned count=std::min(37u,unsigned(signal.size())-at);b->renderEffectsBus(signal.data()+at,bl.data()+at,br.data()+at,count);at+=count;}
    assert(al==bl&&ar==br);
    for(unsigned i=0;i<signal.size();++i){const auto value=reference.process(signal[i]);assert(value);assert(al[i]==float(value->left)&&ar[i]==float(value->right));}
    auto retainedNeutral=patch;
    assert(e::setParameters(retainedNeutral.effects,{64,64,64,64,64,64,64}));
    assert(a->setPatch(retainedNeutral));
    auto retainedExpanded=retainedNeutral;retainedExpanded.effects.expanded=true;
    assert(!a->setTI2EffectResearchModels(true));
    assert(a->setPatch(retainedExpanded)&&virion::samePatch(a->patch(),retainedExpanded));
    // A neutral native EQ is resource-free until an assignment can raise gain.
    virion::Engine dry;auto neutral=patch;assert(e::setParameters(neutral.effects,{64,64,64,64,64,64,64}));
    assert(dry.setPatch(neutral));
    neutral.tiModulation.enabled=true;neutral.tiModulation.softDestinations[0]=112;
    assert(!dry.setPatch(neutral));neutral.tiModulation.softDestinations[0]=113;assert(dry.setPatch(neutral));
    auto bypassed=patch;
    bypassed.tiModulation.enabled=true;bypassed.tiModulation.softDestinations[0]=112;
    assert(e::required(bypassed));
    bypassed.effects.eqEnabled=false;
    const auto active=dry.patch();
    for(unsigned mask=0;mask<16;++mask) {
        bypassed.effects.eqEnabled=bool(mask&1);bypassed.effects.eqLowEnabled=bool(mask&2);
        bypassed.effects.eqMidEnabled=bool(mask&4);bypassed.effects.eqHighEnabled=bool(mask&8);
        assert(e::required(bypassed)&&!dry.setPatch(bypassed)&&virion::samePatch(dry.patch(),active));
    }
    auto legacy=bypassed;legacy.effects.ti2EqualizerRawValid=false;legacy.effects.eqEnabled=false;
    assert(!e::required(legacy)&&dry.setPatch(legacy));
    virion::Effects direct;direct.prepare(48000);assert(direct.setTI2EqualizerTables(&tables));
    auto expanded=patch.effects;expanded.expanded=true;direct.setSettings(expanded,120,true);
    virion::Effects unavailable;unavailable.prepare(48000);unavailable.setSettings(expanded,120,true);
    const auto rejected=unavailable.process({.125,-.0625});
    assert(rejected.left==0&&rejected.right==0);
    reference.reset();
    for(unsigned i=0;i<193;++i) {
        const auto actual=direct.process(input(i));
        const auto expected=reference.process(input(i));
        assert(expected&&actual.left==expected->left&&actual.right==expected->right);
    }
    // An initially neutral gain can become wet through the direct Effects
    // modulation endpoint; the expanded branch must not select generic EQ.
    for(auto modules:{0u,virion::Effects::tiLegacyModuleForMatrixDestination(117)}) {
        virion::Effects modulated;modulated.prepare(48000);
        assert(modulated.setTI2EqualizerTables(&tables));
        auto neutralExpanded=neutral.effects;neutralExpanded.expanded=true;
        modulated.setTILegacyModules(modules);
        modulated.setSettings(neutralExpanded,120,true);
        std::array<double,128> offsets{};offsets[117]=.125;
        modulated.setTIMatrixModulation(offsets);
        reference.reset();reference.setBase(neutralExpanded,false);reference.setMatrix(offsets,true);
        const auto actual=modulated.process({.125,-.0625});
        const auto expected=reference.process({.125,-.0625});
        assert(expected&&actual.left==expected->left&&actual.right==expected->right);
    }
}
int main(int argc,char** argv){
    auto tables=virion::test::equalizerFixture();assert(argc==1||argc==2);
    if(argc==2){
        std::ifstream file(argv[1],std::ios::binary);const auto loaded=e::loadTables(file);assert(loaded);tables=*loaded;
        file.clear();file.seekg(0);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});
        assert(e::Tables::parse(bytes.data(),bytes.size())&&!e::Tables::parse(bytes.data(),bytes.size()-1));
        bytes.push_back(0);assert(!e::Tables::parse(bytes.data(),bytes.size()));bytes.pop_back();
        for(unsigned at:{0u,4u,8u,12u,20u,24u,28u,32u}) {
            auto corrupt=bytes;corrupt[at]^=1;assert(!e::Tables::parse(corrupt.data(),corrupt.size()));
        }
    }
    parameterState();runtime(tables);aggregate(tables);legacyMasterBypass(tables);nativeCoordinatesOwnProcessing(tables);
    if(argc==2){displayResponse(tables);displaySharpResponse(tables);}
    std::cout<<"PASS native EQ lossless coordinates/state, original word-DSP runtime, Engine bus/reference equality, legacy bypass migration, native retained-flag invariance, callback splits, worker resources and atomic admission\n";
}
