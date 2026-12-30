#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
int main() {
    auto plugin=std::make_unique<Virion>(false,false);
    plugin->prepare(48000,32);
    virion::Patch patch;patch.oscillator1=patch.oscillator2=virion::Waveform::saw;
    patch.tiModulation.enabled=true;patch.matrixMode=virion::MatrixMode::ti;
    patch.tiModulation.slots[0].source=8;
    const auto values=valuesForPatch(patch);
    {
        Virion::ChoiceRestoreScope guard(*plugin);
        for(int index=0;index<kParamCount;++index)plugin->set(index,values[size_t(index)]);
    }
    plugin->reset();
    float l[32]{},r[32]{};float* outputs[]{l,r};
    mpc::ProcessContext ctx;ctx.outputs=outputs;ctx.numOutputs=2;ctx.numFrames=32;ctx.sampleRate=48000;
    const auto process=[&]{plugin->process(ctx);};
    process();
    assert(plugin->audiblePatch().tiModulation.slots[0].source==8);
    mpc::MidiEvent event{};event.data[0]=0xb0;event.data[1]=8;event.data[2]=126;
    ctx.midi=&event;ctx.numMidiEvents=1;process();
    assert(plugin->audibleMatrixControllerSlot(0)->word==0x7e0000);
    event.data[2]=127;process();assert(plugin->audibleMatrixControllerSlot(0)->word==0x7fffff);
    ctx.midi=nullptr;ctx.numMidiEvents=0;
    process();assert(plugin->audibleMatrixControllerSlot(0)->word==0x7fffff);
    // Same-ID source editor assignment is a receiver event, not a snapshot.
    const auto option=std::find(kTIMatrixSourceCodes.begin(),kTIMatrixSourceCodes.end(),8)-kTIMatrixSourceCodes.begin();
    plugin->set(kTIMatrixSlots[0].source.input,float(option));process();
    assert(plugin->audibleMatrixControllerSlot(0)->word==0);
    ctx.midi=&event;ctx.numMidiEvents=1;process();assert(plugin->audibleMatrixControllerSlot(0)->word==0x7fffff);
    ctx.midi=nullptr;ctx.numMidiEvents=0;process();assert(plugin->audibleMatrixControllerSlot(0)->word==0x7fffff);
    for(auto binding:{std::pair<unsigned,unsigned>{3,1},{10,11},{16,64},{17,65},{18,66}}) {
        plugin->set(kTIRawMatrixSlots[0].source,float(binding.first));process();
        event.data[1]=std::uint8_t(binding.second);event.data[2]=126;
        ctx.midi=&event;ctx.numMidiEvents=1;process();
        assert(plugin->audibleMatrixControllerSlot(0)->word==0x7e0000);
        ctx.midi=nullptr;ctx.numMidiEvents=0;
    }
    // A successful complete chunk reload is a program event even if every
    // source byte is unchanged. Ordinary subsequent snapshots preserve MIDI.
    std::vector<uint8_t> state=plugin->internalSaveState();
    event.data[1]=66;event.data[2]=127;
    ctx.midi=&event;ctx.numMidiEvents=1;process();
    assert(plugin->audibleMatrixControllerSlot(0)->word==0x7fffff);
    for(unsigned cc:{120u,121u,123u}) {
        event.data[1]=uint8_t(cc);event.data[2]=0;process();
        assert(plugin->audibleMatrixControllerSlot(0)->word==0x7fffff);
    }
    ctx.midi=nullptr;ctx.numMidiEvents=0;
    assert(plugin->internalLoadState(state.data(),state.size()));plugin->reset();process();
    assert(plugin->audibleMatrixControllerSlot(0)->word==0);
    event.data[1]=66;event.data[2]=126;ctx.midi=&event;ctx.numMidiEvents=1;process();
    assert(plugin->audibleMatrixControllerSlot(0)->word==0x7e0000);
    ctx.midi=nullptr;ctx.numMidiEvents=0;process();
    assert(plugin->audibleMatrixControllerSlot(0)->word==0x7e0000);
    assert(plugin->internalLoadState(state.data(),state.size()));plugin->reset();process();
    assert(plugin->audibleMatrixControllerSlot(0)->word==0);
    std::cout<<"PASS: actual wrapper raw CC1/8/11/64/65/66 ingress, endpoint bytes and same-source editor event replay\n";
}
