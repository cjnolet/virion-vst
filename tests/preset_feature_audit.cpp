// Virion-specific source→catalogue→state→runtime activation audit, not a fidelity benchmark.
#define VIRION_ADAPTER_TEST
#define VIRION_EFFECTS_TEST_COUNTERS
#define VIRION_PRESET_FEATURE_AUDIT
#include "../mpc/Virion/src/Virion.cpp"
#include <iomanip>
#include <iostream>
#include <sstream>
#include "preset_audit_stimulus.hpp"

namespace {
using Fields=std::vector<std::pair<std::string,double>>;
Fields fields(virion::Patch patch) {
    Fields result;
    virion::detail::visitPatch(patch,[&](const std::string& name,auto& value){result.emplace_back(name,double(value));});
    return result;
}
void strings(std::ostream& out,const std::vector<std::string>& values) {
    out<<'[';bool first=true;for(const auto& value:values){if(!first)out<<',';first=false;out<<std::quoted(value);}out<<']';
}
unsigned bit(virion::EffectModule module){return 1u<<unsigned(module);}
unsigned wantedEffects(const virion::EffectsSettings& fx) {
    using M=virion::EffectModule;unsigned mask=0;
    // TI selector0 is Analog Boost, not Off. Types1..6 are fixed profiles;
    // Stereo Widener7 is neutral at zero Amount; Cabinet8 is still a filter.
    if(fx.characterEnabled && fx.characterType!=3 && ((fx.characterType==0 || fx.characterType==7)?
       fx.characterAmount>0:true))mask|=bit(M::character);
    if(fx.ti2EqualizerRawValid?virion::ti2::equalizer::wet(fx):
       fx.eqEnabled && (fx.eqLowGainDb!=0 || fx.eqMidGainDb!=0 || fx.eqHighGainDb!=0))mask|=bit(M::equalizer);
    if(fx.distortionEnabled && fx.distortionType && fx.distortionMix>0)mask|=bit(M::distortion);
    if(fx.filterBankEnabled && fx.filterBankType && (fx.filterBankMix>0 || fx.filterBankType>=5))mask|=bit(M::filterBank);
    if(fx.chorusEnabled && fx.chorusType && (fx.chorusType==6?fx.chorusSecondaryMix:fx.chorusMix)>0)mask|=bit(M::chorus);
    if(fx.ti2PhaserRawValid?virion::ti2_phaser::parameter(fx,4)>0:
       fx.phaserEnabled && fx.phaserMix>0)mask|=bit(M::phaser);
    if(fx.delayEnabled && (fx.delayType || fx.delayMode) && fx.delayMix>0)mask|=bit(M::delay);
    if(fx.reverbEnabled && fx.reverbMode && fx.reverbMix>0)mask|=bit(M::reverb);
    return mask;
}
bool same(double a,double b){return std::isfinite(a)&&std::isfinite(b)&&std::abs(a-b)<=1e-6*std::max({1.,std::abs(a),std::abs(b)});}
}
int main(int argc,char** argv) {
    if(argc!=3 && argc!=4){std::cerr<<"usage: preset-feature-audit INPUT.tsv OUTPUT.jsonl\n";return 2;}
    std::ifstream inputs(argv[1]);std::ofstream out(argv[2]);out<<std::setprecision(17);
    if(!inputs || !out)return 2;
    auto plugin=std::make_unique<Virion>(false,false);
    plugin->set(kEngineThreadIndex,0);
    plugin->internalSetSampleRate(48000);plugin->internalSetBlockSize(32);plugin->internalResume();
    std::array<float,32> left{},right{};float* outputs[]{left.data(),right.data()};
    mpc::ProcessContext ctx{};ctx.outputs=outputs;ctx.numOutputs=2;ctx.numFrames=32;ctx.sampleRate=48000;
    // ProcessContext member names come from the maintained MPC adapter fixture.
    const size_t limit=argc==4?std::stoul(argv[3]):0;
    size_t occurrences=0,eligible=0,excluded=0;std::string line;
    while(std::getline(inputs,line)) {
        if(limit && occurrences>=limit)break;
        std::istringstream row(line);std::string id,group,path;
        if(!std::getline(row,id,'\t')||!std::getline(row,group,'\t')||!std::getline(row,path))return 3;
        std::ifstream sourceFile(path,std::ios::binary);virion::VirusBank bank;
        if(!sourceFile || !virion::loadVirusBank(sourceFile,bank)||bank.patches.size()!=1)return 4;
        const auto& wire=bank.patches[0];++occurrences;
        const VirionPresetEntry named{"USER: "+wire.name(),{{wire.parameters[251],wire.parameters[252]}},true,{}};
        const bool skip=VirionPresetLibrary::isExternalAudioPreset(wire)||VirionPresetLibrary::isPlaceholder(named);
        out<<"{\"id\":"<<std::quoted(id)<<",\"group\":"<<std::quoted(group)<<",\"name\":"<<std::quoted(wire.name())<<",\"excluded\":"<<(skip?"true":"false");
        if(skip){++excluded;out<<"}\n";continue;}
        const auto raw=virion::canonicalTIParameterView(wire);
        auto imported=virion::importVirusSingle(wire);
        imported.patch.effects.expanded=true;
        const auto& patch=imported.patch;
        auto expected=valuesForPatch(patch);
        const int canonical=int(eligible++);
        expected[kBrowserCurrentIndex]=float(canonical);
        if(canonical>=plugin->presetCount())return 5;
        plugin->setProgram(canonical);plugin->reset();
        plugin->process(ctx);
        std::vector<std::string> controls,serialized,mapping,engineFields;
        for(const int parameter:kPatchParameters) {
            const auto& p=plugin->param(parameter);
            if(!same(plugin->getNormalised(parameter),p.toNormalised(expected[size_t(parameter)])))controls.push_back(p.id);
        }
        std::ostringstream encoded;virion::Patch decoded;
        if(!virion::saveSparsePreset(encoded,patch)){std::cerr<<"serialization failed\n";return 6;}
        std::istringstream encodedInput(encoded.str());
        if(!virion::loadPreset(encodedInput,decoded))return 7;
        const auto original=fields(patch),restored=fields(decoded),audible=fields(plugin->audiblePatch());
        if(original.size()!=restored.size() || original.size()!=audible.size())return 8;
        for(size_t i=0;i<original.size();++i) {
            if(!same(original[i].second,restored[i].second))serialized.push_back(original[i].first);
            if(!same(original[i].second,audible[i].second))engineFields.push_back(original[i].first);
        }
        const auto& ti=patch.tiModulation;
        if(ti.enabled!=(raw.parameterCount==512))mapping.push_back("tiModulation.enabled");
        const auto verify=[&](bool ok,const char* field){if(!ok)mapping.push_back(field);};
        const auto normal=[](unsigned value){return value/127.;};
        const auto eq=[](unsigned value){return .25*(int(value==127?128:value)-64);};
        verify(patch.keyMode==virion::KeyMode(std::min(unsigned(raw.parameters[94]),5u)),"keyMode");
        verify(patch.filterCutoffLink==(raw.parameters[160]!=0),"filterCutoffLink");
        verify(patch.ti2Amplitude && patch.ti2FilterEnvelope && patch.ti2PitchControls,"imported_model_flags");
        for(unsigned source=0;source<2;++source) {
            const unsigned mode=raw.parameters[source?291:286];
            verify(patch.ti2HyperSaw[source]==(mode==1),source?"osc2.hyper":"osc1.hyper");
            verify(patch.ti2WavePWM[source]==(mode==3),source?"osc2.wave_pwm":"osc1.wave_pwm");
            verify(patch.ti2GrainMode[source]==(mode>=4&&mode<=7?mode:0),source?"osc2.grain":"osc1.grain");
        }
        const bool legacy=raw.parameters[0]==9 || raw.parameters[0]==10;
        const auto& fx=patch.effects;
        verify(fx.ti2PhaserRawValid && !fx.ti2PhaserFrequencyEdited,"effects.phaser_raw_flags");
        verify(fx.ti2DistortionQualityValid && fx.ti2DistortionQualityRaw==raw.parameters[329],"effects.distortion_quality_raw");
        verify(fx.ti2PhaserFrequencyRaw==raw.parameters[216],"effects.phaser_frequency_raw");
        verify(fx.ti2PhaserDepthRaw==raw.parameters[215],"effects.phaser_depth_raw");
        verify(fx.ti2PhaserSpreadRaw==raw.parameters[218],"effects.phaser_spread_raw");
        verify(fx.ti2PhaserRateRaw==raw.parameters[214],"effects.phaser_rate_raw");
        verify(fx.ti2PhaserMixRaw==raw.parameters[213],"effects.phaser_mix_raw");
        verify(fx.ti2PhaserFeedbackRaw==raw.parameters[217],"effects.phaser_feedback_raw");
        verify(fx.ti2PhaserStageRaw==std::min(unsigned(raw.parameters[212]),5u),"effects.phaser_stage_raw");
        verify(fx.chorusType==(legacy&&raw.parameters[103]==0?1:std::min(unsigned(raw.parameters[103]),6u)),"effects.chorusType");
        verify(fx.distortionType==std::min(unsigned(raw.parameters[228]),25u),"effects.distortionType");
        verify(fx.delayType==std::min(unsigned(raw.parameters[266]),3u),"effects.delayType");
        verify(fx.delayMode==(raw.parameters[112]<=22?raw.parameters[112]:1),"effects.delayMode");
        verify(fx.reverbMode==std::min(unsigned(raw.parameters[257]),3u),"effects.reverbMode");
        verify(fx.reverbType==std::min(unsigned(raw.parameters[259]),3u),"effects.reverbType");
        verify(fx.filterBankType==std::min(unsigned(raw.parameters[275]),11u),"effects.filterBankType");
        verify(fx.characterType==std::min(unsigned(raw.parameters[282]),8u),"effects.characterType");
        verify(same(fx.chorusMix,normal(raw.parameters[105])),"effects.chorusMix");
        verify(same(fx.chorusSecondaryMix,normal(raw.parameters[104])),"effects.chorusSecondaryMix");
        verify(same(fx.distortionMix,normal(raw.parameters[328])),"effects.distortionMix");
        verify(same(fx.delayMix,normal(raw.parameters[113])),"effects.delayMix");
        verify(same(fx.reverbMix,normal(raw.parameters[258])),"effects.reverbMix");
        verify(same(fx.phaserMix,normal(raw.parameters[213])),"effects.phaserMix");
        verify(same(fx.filterBankMix,normal(raw.parameters[276])),"effects.filterBankMix");
        verify(same(fx.characterAmount,normal(raw.parameters[225])),"effects.characterAmount");
        verify(same(fx.eqLowGainDb,eq(raw.parameters[223])) && same(fx.eqMidGainDb,eq(raw.parameters[220])) &&
               same(fx.eqHighGainDb,eq(raw.parameters[224])),"effects.eq_gains");
        verify(unsigned(patch.arpeggiator.mode)==std::min(unsigned(raw.parameters[raw.parameters[0]>=11?143:129]),7u),"arpeggiator.mode");
        verify(ti.portamento==raw.parameters[5],"tiModulation.portamento");
        verify(ti.shapeVelocity[0]==raw.parameters[175] && ti.shapeVelocity[1]==raw.parameters[176],"tiModulation.shapeVelocity");
        verify(ti.panoramaVelocity==raw.parameters[189],"tiModulation.panoramaVelocity");
        verify(ti.unisonLfoPhase==raw.parameters[507],"tiModulation.unisonLfoPhase");
        verify(same(patch.ti2Filter1CarrierHz,virion::virusFilterCutoff(raw.parameters[40])),"ti2Filter1CarrierHz");
        verify(ti.filterFmDepth==int(raw.parameters[30])-64 && ti.velocityFmDepth==int(raw.parameters[178])-64,"tiModulation.fm_depths");
        for(unsigned i=0;i<2;++i) {
            verify(ti.lfos[i].destination==raw.parameters[207+2*i] && ti.lfos[i].amount==int(raw.parameters[208+2*i])-64,"lfo.assignable");
            for(unsigned j=0;j<5;++j)
                verify((i?ti.lfo2Depths[j]:ti.lfo1Depths[j])==int(raw.parameters[(i?86:74)+j])-64,"lfo.fixed_depth");
        }
        for(unsigned i=0;i<3;++i)
            verify(ti.softDestinations[i]==raw.parameters[i==2?284:190+i],"soft_knob.assignment");

        constexpr std::array<unsigned,6> matrixSources{{192,195,200,231,234,237}};
        constexpr std::array<std::array<unsigned,3>,6> destinations{{{{193,346,348}},{{196,198,350}},{{201,203,205}},{{232,352,354}},{{235,356,358}},{{238,360,362}}}};
        unsigned declared=0,prepared=0,unsupportedSources=0,unsupportedDestinations=0;
        std::array<unsigned,128> sourceLegs{};
        for(size_t r=0;r<6;++r) {
            const auto& slot=ti.slots[r];
            if(slot.source!=raw.parameters[matrixSources[r]])mapping.push_back("matrix"+std::to_string(r)+".source");
            for(size_t l=0;l<3;++l) {
                const unsigned offset=destinations[r][l];
                if(slot.destinations[l]!=raw.parameters[offset] || slot.amounts[l]!=int(raw.parameters[offset+1])-64)
                    mapping.push_back("matrix"+std::to_string(r)+".leg"+std::to_string(l));
                if(slot.source && slot.destinations[l]) {
                    if(virion::hasTIMatrixDestination(slot.destinations[l]))++prepared;
                    if(slot.amounts[l]) {
                        ++declared;
                        ++sourceLegs[slot.source];
                        if((slot.source>=34 && slot.source<=37) || slot.source>39)++unsupportedSources;
                        if(!virion::hasTIMatrixDestination(slot.destinations[l]))++unsupportedDestinations;
                    }
                }
            }
        }
        auto& engine=plugin->presetEngineForAudit();
        const auto state=engine.presetFeatureStateForAudit();
        unsigned lfoNeeded=0;for(unsigned i=0;i<3;++i)if(state.lfoNeeded[i])lfoNeeded|=1u<<i;
        if(state.matrixRoutes!=prepared)mapping.push_back("runtime.prepared_matrix_routes");
        bool finite=true;
        // The5ms one-pole reaches its1e-12 absolute settle threshold within
        //8192frames at48kHz for all legacy controls (maximum magnitude20).
        // Count admission only after that transition, retaining its real lifecycle.
        for(unsigned n=0;n<8192;++n) {
            const auto sample=engine.processPresetEffectBusForAudit(presetAuditStimulus[n%presetAuditStimulus.size()]);
            finite&=std::isfinite(sample.left)&&std::isfinite(sample.right);
        }
        const auto before=engine.presetEffectWorkForAudit();
        const auto inputBefore=engine.presetChorusNonzeroInputsForAudit();
        for(unsigned n=0;n<256;++n) {
            const auto sample=engine.processPresetEffectBusForAudit(presetAuditStimulus[(8192+n)%presetAuditStimulus.size()]);
            finite&=std::isfinite(sample.left)&&std::isfinite(sample.right);
        }
        const auto after=engine.presetEffectWorkForAudit();unsigned worked=0;
        for(size_t i=0;i<after.size();++i)if(after[i]>before[i])worked|=1u<<i;
        const auto originalIngress=engine.presetChorusNonzeroInputsForAudit()-inputBefore;
        // Causal control only for a selected Chorus asleep with exactly zero
        // ingress: change upstream Distortion bypass alone, then restore it.
        // Each leg settles8192frames and measures256; no audible/reference claim.
        long controlIngress=-1,controlWork=-1,restoredIngress=-1,restoredWork=-1;
        if((wantedEffects(patch.effects)&bit(virion::EffectModule::chorus)) &&
           !(worked&bit(virion::EffectModule::chorus)) && originalIngress==0) {
            const auto saved=engine.patch();
            const auto observe=[&](virion::Patch candidate) {
                if(!engine.setPatch(candidate))throw std::runtime_error("causal control patch rejected");
                engine.panic();
                for(unsigned n=0;n<8192;++n)engine.processPresetEffectBusForAudit(presetAuditStimulus[n%240]);
                const auto start=engine.presetEffectWorkForAudit();
                const auto ingress=engine.presetChorusNonzeroInputsForAudit();
                for(unsigned n=0;n<256;++n)engine.processPresetEffectBusForAudit(presetAuditStimulus[(8192+n)%240]);
                return std::pair<long,long>{long(engine.presetChorusNonzeroInputsForAudit()-ingress),
                    long(engine.presetEffectWorkForAudit()[unsigned(virion::EffectModule::chorus)]-
                         start[unsigned(virion::EffectModule::chorus)])};
            };
            auto bypassed=saved;bypassed.effects.distortionEnabled=false;
            const auto control=observe(bypassed),restoredControl=observe(saved);
            controlIngress=control.first;controlWork=control.second;
            restoredIngress=restoredControl.first;restoredWork=restoredControl.second;
        }
        out<<",\"matrix_source_active_legs\":[";bool firstSource=true;
        for(unsigned source=0;source<sourceLegs.size();++source)if(sourceLegs[source]) {
            if(!firstSource)out<<',';firstSource=false;out<<'['<<source<<','<<sourceLegs[source]<<']';
        }
        out<<"],\"chorus_distortion_bypass_ingress\":"<<controlIngress
           <<",\"chorus_distortion_bypass_work\":"<<controlWork
           <<",\"chorus_distortion_restored_ingress\":"<<restoredIngress
           <<",\"chorus_distortion_restored_work\":"<<restoredWork;
        out<<",\"unmapped_nonzero\":[";bool firstUnmapped=true;
        for(const auto offset:imported.unmappedParameters)if(wire.parameters[offset]) {
            if(!firstUnmapped)out<<',';firstUnmapped=false;out<<'['<<offset<<','<<unsigned(wire.parameters[offset])<<']';
        }
        out<<"],\"atomizer_selected\":"<<(raw.parameters[510]?"true":"false")
           <<",\"input_follower_selected\":"<<(raw.parameters[166]?"true":"false")
           <<",\"direct_external_fm_requested\":"<<((raw.parameters[291]==0 && raw.parameters[162]>=4 &&
               (raw.parameters[27]!=0 || raw.parameters[30]!=64 || raw.parameters[178]!=64))?"true":"false");
        out<<",\"canonical\":"<<canonical<<",\"mapping_errors\":";strings(out,mapping);
        out<<",\"snapshot_differences\":";strings(out,controls);
        out<<",\"serialization_differences\":";strings(out,serialized);
        out<<",\"engine_field_differences\":";strings(out,engineFields);
        out<<",\"engine_field_values\":[";bool firstDifference=true;
        for(size_t i=0;i<original.size();++i)if(!same(original[i].second,audible[i].second)) {
            if(!firstDifference)out<<',';firstDifference=false;
            out<<'['<<std::quoted(original[i].first)<<','<<original[i].second<<','<<audible[i].second<<']';
        }
        out<<']';
        out<<",\"matrix_active_legs\":"<<declared<<",\"matrix_prepared_legs\":"<<state.matrixRoutes
           <<",\"unsupported_matrix_source_legs\":"<<unsupportedSources<<",\"unsupported_matrix_destination_legs\":"<<unsupportedDestinations
           <<",\"lfo_needed_mask\":"<<lfoNeeded<<",\"effect_routes_active\":"<<(state.effectRoutes?"true":"false")
           <<",\"legacy_fx_route_mask\":"<<state.legacyEffectModules<<",\"static_fx_wanted_mask\":"<<wantedEffects(patch.effects)
           <<",\"chorus_nonzero_ingress_frames\":"<<originalIngress
           <<",\"runtime_chorus_type\":"<<unsigned(engine.presetEffectSettingsForAudit().chorusType)
           <<",\"runtime_chorus_mix\":"<<engine.presetEffectSettingsForAudit().chorusMix
           <<",\"fx_wet_work_mask\":"<<worked<<",\"fx_bus_finite\":"<<(finite?"true":"false")
           <<",\"character_type\":"<<unsigned(patch.effects.characterType)<<",\"character_amount\":"<<patch.effects.characterAmount
           <<",\"filter_bank_type\":"<<unsigned(patch.effects.filterBankType)<<",\"filter_bank_mix\":"<<patch.effects.filterBankMix
           <<",\"phaser_mix\":"<<patch.effects.phaserMix<<",\"expanded\":"<<(patch.effects.expanded?"true":"false")
           <<",\"resources\":[";
        bool first=true;for(const bool ready:plugin->presetResourcesForAudit()){if(!first)out<<',';first=false;out<<(ready?"true":"false");}
        out<<"]}\n";
        if(occurrences%256==0)std::cerr<<"audited "<<occurrences<<" occurrences\n";
    }
    if(!limit && eligible!=size_t(plugin->presetCount())){
        std::cerr<<"corpus/catalogue count mismatch: "<<eligible<<" / "<<plugin->presetCount()<<'\n';return 9;
    }
    std::cerr<<"complete: "<<occurrences<<" occurrences; "<<eligible<<" loaded; "<<excluded<<" excluded\n";
    return out?0:10;
}
