#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include <cassert>
#include <iostream>
#include <memory>

static int index(const Virion& plugin,const char* id) {
    for(int i=0;i<plugin.numParams();++i)if(plugin.param(i).id==id)return i;
    std::abort();
}
int main() {
    // The driver stages Character plus the skin's native envelope prerequisite.
    auto plugin=std::make_unique<Virion>(true,false);plugin->prepare(48000,64);
    // Constructor selects the first EDM program. Use a portable source so
    // missing oscillator/filter banks cannot block this Character-only check.
    virion::Patch tone;tone.oscillator1=tone.oscillator2=virion::Waveform::sine;
    tone.filter1Mode=tone.filter2Mode=virion::FilterMode::bypass;
    const auto values=valuesForPatch(tone);
    {
        const Virion::ChoiceRestoreScope restore(*plugin);
        for(int i=0;i<kParamCount;++i)plugin->set(i,values[size_t(i)]);
    }
    plugin->reset();
    AEffect effect{};effect.object=plugin.get();
    const auto edit=[&](const char* id,float value) {
        const int canonical=index(*plugin,id),physical=plugin->hostParameter(canonical);
        assert(physical>=0 && plugin->canonicalHostParameter(physical)==canonical);
        virionSetParameter(&effect,physical,plugin->param(canonical).toNormalised(value));
    };
    const int retained=index(*plugin,"effects.characterEnabled");
    assert(plugin->hostParameter(retained)<0 && !plugin->param(retained).automatable);
    std::array<float,64> left{},right{};float* outputs[]{left.data(),right.data()};
    mpc::ProcessContext context;context.outputs=outputs;context.numOutputs=2;
    context.numFrames=64;
    for(double rate:{44100.,48000.}) {
    plugin->prepare(rate,64);context.sampleRate=rate;
    for(unsigned type=1;type<=8;++type) {
        plugin->set(retained,1);edit("effects.characterType",float(type));
        edit("effects.characterAmount",73);edit("effects.characterTuneHz",81);
        plugin->process(context);
        if(!plugin->ready())std::cerr<<"MPC resource status "<<plugin->getInt(kResourceStatusIndex)<<"\n";
        assert(plugin->ready());
        const auto& fx=plugin->audiblePatch().effects;
        assert(fx.characterEnabled && fx.characterType==type);
        assert(fx.ti2CharacterRawValid && fx.ti2CharacterAmountRaw==73 && fx.ti2CharacterTuneRaw==81);
        assert(std::abs(fx.characterAmount-73./127.)<1e-5 &&
               std::abs(fx.characterTuneHz-20.*std::pow(50.,81./127.))<.01);
        assert(plugin->audibleCharacterStatus()==virion::Effects::TI2CharacterStatus::ready);
        plugin->set(retained,0);plugin->process(context);
        assert(!plugin->audiblePatch().effects.characterEnabled);
        assert(plugin->audibleCharacterStatus()==virion::Effects::TI2CharacterStatus::ready);
        for(const unsigned raw:{0u,127u}) {
            edit("effects.characterAmount",float(raw));edit("effects.characterTuneHz",float(raw));
            plugin->process(context);
            assert(plugin->ready() && plugin->audiblePatch().effects.ti2CharacterAmountRaw==raw &&
                   plugin->audiblePatch().effects.ti2CharacterTuneRaw==raw);
        }
        const auto saved=plugin->internalSaveState();
        edit("effects.characterAmount",0);edit("effects.characterTuneHz",0);plugin->set(retained,1);
        assert(plugin->internalLoadState(saved.data(),saved.size()));plugin->process(context);
        assert(!plugin->audiblePatch().effects.characterEnabled &&
               plugin->audiblePatch().effects.ti2CharacterAmountRaw==127 &&
               plugin->audiblePatch().effects.ti2CharacterTuneRaw==127 &&
               plugin->audibleCharacterStatus()==virion::Effects::TI2CharacterStatus::ready);
    }
    }
    const int retainedPhaser=index(*plugin,"effects.phaserEnabled");
    assert(plugin->hostParameter(retainedPhaser)<0 && !plugin->param(retainedPhaser).automatable);
    plugin->set(retainedPhaser,0);
    unsigned edits=0;
    for(unsigned axis=0;axis<kPhaserParameters.size();++axis) {
        for(unsigned raw=0;raw<=(axis==6?5u:127u);++raw) {
            edit(plugin->param(kPhaserParameters[axis]).id.c_str(),float(raw));plugin->process(context);
            const auto& fx=plugin->audiblePatch().effects;
            assert(plugin->ready() && !fx.phaserEnabled && fx.ti2PhaserRawValid &&
                   virion::ti2_phaser::parameter(fx,axis)==raw &&
                   plugin->getInt(kRawPhaserParameters[axis])==int(raw));
            ++edits;
        }
    }
    const auto saved=plugin->internalSaveState();
    edit("effects.phaserMix",0);plugin->set(retainedPhaser,1);plugin->process(context);
    assert(plugin->internalLoadState(saved.data(),saved.size()));plugin->process(context);
    assert(plugin->ready() && !plugin->audiblePatch().effects.phaserEnabled &&
           virion::ti2_phaser::parameter(plugin->audiblePatch().effects,4)==127);
    std::cout<<"PASS 44.1/48 kHz Character selectors/Amount/Tune/recall and "<<edits
             <<" native Phaser host edits/recall with both retained switches hidden and off\n";
}
