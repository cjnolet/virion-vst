#include "virion/preset_io.hpp"
#include "virion/presets.hpp"
#include "virion/patch_equal.hpp"
#include <cstdlib>
#include <iostream>

namespace {
void check(bool ok, const char* message) {
    if (!ok) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
std::string saved(const virion::Patch& patch) {
    std::ostringstream output; check(virion::savePreset(output, patch), "preset saves"); return output.str();
}
void rejected(const std::string& text) {
    auto destination = virion::presets::make("motion"); const auto before = saved(destination);
    std::istringstream input(text); std::string error;
    check(!virion::loadPreset(input, destination, &error) && !error.empty(), "malformed preset rejected");
    check(saved(destination) == before, "failed load leaves destination unchanged");
}
}
int main() {
    std::ostringstream sparseDefault;
    check(virion::saveSparsePreset(sparseDefault,virion::Patch{}) && sparseDefault.str()=="VirionPatch 3\n",
          "a default patch needs only the sparse version header");
    auto sparsePatch=virion::Patch{};
    sparsePatch.pulseWidth=.25;
    sparsePatch.effects.expanded=true;
    sparsePatch.filterEnvelopeSlope=48;
    sparsePatch.ti2FilterEnvelopeControls[3]=48;
    sparsePatch.modulationEnvelopeSlopes={{23,109}};
    sparsePatch.modulationMatrix[5] = {virion::ModSource::aftertouch,
        {{{virion::ModDestination::pan,-.5},{virion::ModDestination::none,2},
          {virion::ModDestination::pitch,7.5}}}};
    sparsePatch.matrixMode=virion::MatrixMode::native;
    sparsePatch.tiModulation.enabled=true;
    sparsePatch.tiModulation.portableFixedLfo=true;
    sparsePatch.tiModulation.filterOsc2PitchDepth=-33;
    sparsePatch.tiModulation.pulseWidthVelocity=31;
    sparsePatch.tiModulation.slots[5]={13,{{24,26,72}},{{-64,0,63}}};
    sparsePatch.tiModulation.lfos[0].extraWave=63;
    sparsePatch.tiModulation.lfos[1].amount=-35;
    sparsePatch.tiModulation.lfos[2].amount=127;
    std::ostringstream sparse;
    check(virion::saveSparsePreset(sparse,sparsePatch) &&
          sparse.str().find("pulseWidth2 ")==std::string::npos && sparse.str().find("effects.delayMix ")==std::string::npos,
          "sparse saves omit defaults in independent and grouped controls");
    std::istringstream sparseInput(sparse.str());
    auto sparseLoaded=virion::presets::make("motion");
    check(virion::loadPreset(sparseInput,sparseLoaded) && saved(sparseLoaded)==saved(sparsePatch) &&
          sparseLoaded.ti2FilterEnvelopeControls[3]==48 &&
          virion::samePatch(sparseLoaded,virion::sanitized(sparsePatch,192000)),
          "sparse load restores both stored matrix domains, selection, fixed LFO flag and normalized filter slope");
    auto dense=virion::Patch{};std::istringstream matrixDense(saved(sparsePatch));
    check(virion::loadPreset(matrixDense,dense) && virion::samePatch(dense,sparseLoaded),"dense presets restore the same grouped matrix");
    for(const auto& legacy : {std::string("VirionPatch 3\n"),std::string("VirionPatch 3\nti2OriginalPresent 1\n"
                             "ti2OriginalRaw339 17\nti2OriginalRaw344 98\n")}) {
        std::istringstream old(legacy);
        check(virion::loadPreset(old,dense) && dense.modulationEnvelopeSlopes==
              (dense.ti2OriginalParameters.present?std::array<std::uint8_t,2>{{17,98}}:
               std::array<std::uint8_t,2>{{64,64}}),"older presets recover both TI bytes or default both slopes to Hold");
    }
    dense.modulationEnvelopeSlopes[0]=64;
    std::stringstream explicitHold;
    check(virion::saveSparsePreset(explicitHold,dense) && virion::loadPreset(explicitHold,dense) &&
          dense.modulationEnvelopeSlopes[0]==64 && dense.ti2OriginalParameters.read(339)==64,
          "authoring Hold supersedes retained TI bytes on recall");
    rejected("VirionPatch 3\nmodEnvelope0.slope 128\n");
    rejected("VirionPatch 3\nmodEnvelope1.slope 63.5\n");
    auto legacyPatch=virion::Patch{};
    legacyPatch.gain=.25;
    const std::string retired="mod31.source 1\nmod31.destination 2\nmod31.amount .25\n";
    for (const auto& legacyBytes : {saved(legacyPatch)+retired, "VirionPatch 3\ngain .25\n"+retired}) {
        std::istringstream matrixLegacy(legacyBytes);
        check(virion::loadPreset(matrixLegacy,dense) && virion::samePatch(dense,legacyPatch),
              "older presets restore retained settings while discarding retired flat assignments");
        check(saved(dense).find("mod31.")==std::string::npos,"full saves omit retired route keys");
    }
    auto modified=sparseLoaded;modified.modulationMatrix[5].targets[2].amount=0;
    check(!virion::samePatch(modified,sparseLoaded),"changing one grouped amount invalidates the engine patch cache");
    modified=sparseLoaded;modified.tiModulation.filterOsc2PitchDepth=0;
    check(!virion::samePatch(modified,sparseLoaded),"OSC2 filter pitch invalidates the engine patch cache");
    modified=sparseLoaded;modified.tiModulation.pulseWidthVelocity=0;
    check(!virion::samePatch(modified,sparseLoaded),"pulse width velocity invalidates the engine patch cache");
    rejected("VirionPatch 3\ntiModulation.filterOsc2PitchDepth 64\n");
    rejected("VirionPatch 3\ntiModulation.pulseWidthVelocity -65\n");
    rejected("VirionPatch 3\nunknown 1\n");
    rejected("VirionPatch 3\ngain 0.25\ngain 0.5\n");
    rejected("VirionPatch 3\neffects.expanded 2\n");
    rejected("VirionPatch 3\nmatrix5.target2.destination 14\n");
    rejected("VirionPatch 3\nmod31.destination 13\n");
    rejected("VirionPatch 3\nmod31.source 1\nmod31.source 2\n");
    rejected("VirionPatch 3\nmod32.source 1\n");
    rejected("VirionPatch 3\nmatrixMode 3\n");
    rejected("VirionPatch 3\ngain 0.5 extra\n");
    rejected("VirionPatch 3\noscillator3Routing 4\n");
    virion::Patch slave;
    slave.oscillator3Routing=virion::Oscillator3Routing::slave;
    for(const bool sparse:{false,true}) {
        std::stringstream state;
        check((sparse ? virion::saveSparsePreset(state,slave) : virion::savePreset(state,slave)),
              "OSC3 Slave saves in either native preset format");
        virion::Patch loaded;
        check(virion::loadPreset(state,loaded) && virion::samePatch(slave,loaded),"native preset retains OSC3 routing");
    }
    auto preSelector=saved(slave);
    const std::string modeLine="oscillator3Routing 2\n";
    const auto modeOffset=preSelector.find(modeLine);
    check(modeOffset!=std::string::npos,"full mode field is present in the new format");
    preSelector.erase(modeOffset,modeLine.size());
    std::istringstream oldOscillator(preSelector);
    check(virion::loadPreset(oldOscillator,slave) && slave.oscillator3Routing==virion::Oscillator3Routing::legacy,
          "older native presets keep their independent OSC3 rendering");


    // Both branches published earlier schemas: retain the independent controls
    // from main and accept files written before those fields existed.
    for (const bool advanced : {false, true}) {
        virion::Patch patch;patch.pulseWidth=.25;patch.pulseWidth2=.75;
        patch.oscillator1Semitones=72;patch.oscillator2Semitones=-72;
        std::ostringstream document;document << "VirionPatch " << (advanced ? 2 : 1) << '\n';
        virion::detail::visitPatch(patch,[&](const auto& name,auto& field) {
            document << name << ' ' << static_cast<double>(field) << '\n';
        },advanced);
        virion::Patch loaded;std::istringstream current(document.str());
        check(virion::loadPreset(current,loaded),"both schemas preserve independent controls");
        check(loaded.oscillator1Semitones==72 && loaded.oscillator2Semitones==-72 && loaded.pulseWidth2==.75,
            "import tuning range and second pulse width preserved");
        std::istringstream rows(document.str());std::ostringstream earlier;std::string line;
        while(std::getline(rows,line)) {
            if(line.rfind("modEnvelope0.slope ",0)==0 || line.rfind("modEnvelope1.slope ",0)==0)continue;
            if(line.rfind("pulseWidth2 ",0)==0 || line.rfind("tiModulation.filterOsc2PitchDepth ",0)==0 ||
                line.rfind("tiModulation.pulseWidthVelocity ",0)==0 || line.rfind("matrixMode ",0)==0 ||
                line.rfind("tiModulation.portableFixedLfo ",0)==0 || (!advanced &&
                (line.rfind("oscillator1Semitones ",0)==0 || line.rfind("oscillator2Semitones ",0)==0))) continue;
            earlier << line << '\n';
        }
        std::istringstream previous(earlier.str());
        check(virion::loadPreset(previous,loaded),"earlier schemas remain readable");
        check(loaded.pulseWidth2==.25 && loaded.tiModulation.filterOsc2PitchDepth==0 &&
              loaded.tiModulation.pulseWidthVelocity==0 && loaded.modulationEnvelopeSlopes==std::array<std::uint8_t,2>{{64,64}},
              "earlier shared width retained and new depths default to neutral");
        if(!advanced) check(loaded.oscillator1Semitones==0 && loaded.oscillator2Semitones==0,"earlier tuning defaults retained");
    }
    for (const auto name : virion::presets::names) {
        auto patch = virion::presets::make(name);
        patch.modulationMatrix[5] = {virion::ModSource::amplitudeEnvelope, {{{virion::ModDestination::amplitude,0.3}}}};
        patch.lfos[1].waveform = virion::LfoWave::sampleHold;
        patch.modulationEnvelopes[1] = {0.123, 0.456, 0.789, 1.234};
        const auto bytes = saved(patch); std::istringstream input(bytes); virion::Patch loaded;
        check(virion::loadPreset(input, loaded), "preset reloads");
        check(saved(loaded) == bytes, "all preset fields round-trip exactly");
        std::string windows;
        for (const char c : bytes) { if (c == '\n') windows += '\r'; windows += c; }
        std::istringstream win(windows); check(virion::loadPreset(win, loaded), "CRLF format supported");
    }
    // Both published branches used the same format version with different
    // raw57 names. Migration preserves the sound and rejects conflicting data.
    virion::Patch slope;slope.ti2FilterEnvelope=true;slope.filterEnvelopeSlope=48;
    const auto canonical=saved(slope);auto legacy=canonical;
    const auto slopeAt=legacy.find("filterEnvelopeSlope 48");
    legacy.replace(slopeAt,std::string("filterEnvelopeSlope 48").size(),"ti2FilterEnvelope3 48");
    virion::Patch migrated;std::istringstream oldSlope(legacy);
    check(virion::loadPreset(oldSlope,migrated)&&migrated.filterEnvelopeSlope==48&&migrated.ti2FilterEnvelopeControls[3]==48,
        "oscillator branch raw slope migrates to canonical MPC control");
    check(saved(migrated)==canonical,"migration saves only the canonical slope name");
    std::istringstream compatible(canonical+"ti2FilterEnvelope3 48\n");
    check(virion::loadPreset(compatible,migrated),"matching legacy and canonical slopes agree");
    rejected(canonical+"ti2FilterEnvelope3 49\n");
    rejected(canonical+"ti2FilterEnvelope3 127.5\n");
    auto text = saved(virion::Patch{});
    rejected(""); rejected("VirionPatch 2\n"); rejected(text + "gain 1\n");
    rejected(text.substr(0, text.rfind("tiModulation.lfo2Depth0"))); rejected(text + "unknown 3\n");
    auto changed = text; changed.replace(changed.find("oscillator1 1"), 13, "oscillator1 99"); rejected(changed);
    changed = text; const auto value = changed.find("effects.delaySync 0");
    changed.replace(value, 19, "effects.delaySync 2"); rejected(changed);
    rejected(text + std::string(400, 'x')); rejected(text + "x nan\n");
    rejected(text + "x 1e309\n"); rejected(text + "x 1 extra\n");
    auto patch = virion::Patch{}; patch.filter1Mode = static_cast<virion::FilterMode>(999);
    std::ostringstream output; check(!virion::savePreset(output, patch) && output.str().empty(), "invalid enum cannot save");
    std::cout << "PASS: native preset round-trips, versions, malformed input, atomic load\n";
}
