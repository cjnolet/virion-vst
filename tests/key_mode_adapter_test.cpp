#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include <cstdlib>
#include <iostream>
#include <memory>
void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
std::vector<uint8_t> state(const Virion& plugin,bool includeMode) {
    std::vector<uint8_t> bytes{'M','P','C','P'};
    const auto u32=[&](uint32_t v){for(unsigned shift=0;shift<32;shift+=8)bytes.push_back(uint8_t(v>>shift));};
    const auto f32=[&](float v){uint32_t b;std::memcpy(&b,&v,4);u32(b);};
    u32(2);u32(includeMode?3:1);
    for(const int index:{kKeyModeIndex,kMonoSwitchIndex,kLastMonoModeIndex}) {
        if(!includeMode&&index!=kLastMonoModeIndex)continue;
        const auto& p=plugin.param(index);bytes.push_back(uint8_t(p.id.size()));bytes.insert(bytes.end(),p.id.begin(),p.id.end());
        // Deliberately contradictory derived switch must never override mode.
        const float value=index==kMonoSwitchIndex?0.f:plugin.get(index);
        f32(value);f32(p.toNormalised(value));
    }
    u32(0);return bytes;
}
void testPitchBendState(Virion& plugin) {
    const auto [up,down,scale]=kPitchBendParameters;
    check(up==5592 && down==5593,"Bend ranges retain their published IDs");
    check(plugin.param(up).automatable && plugin.param(down).automatable &&
          !plugin.param(scale).automatable,"the ranges automate and the scale uses a preset switch");
    plugin.set(up,76);plugin.set(down,0);plugin.set(scale,1);
    check(plugin.displayText(up)=="+12 st" && plugin.displayText(down)=="-64 st" &&
          plugin.displayText(scale)=="Exponential","pitch-wheel readouts use signed semitones and curve name");
    const auto preset=plugin.savePresetState();
    plugin.set(up,64);plugin.set(down,64);plugin.set(scale,0);
    check(plugin.internalLoadState(preset.data(),preset.size(),false),"restore the preset pitch-wheel controls");
    check(plugin.getInt(up)==76 && plugin.getInt(down)==0 && plugin.getInt(scale)==1,
          "the preset restores both bend ranges and scale");
    const auto old=state(plugin,true);
    check(plugin.internalLoadState(old.data(),old.size()) &&
          plugin.getInt(up)==66 && plugin.getInt(down)==62 && plugin.getInt(scale)==0,
          "an older MPC state without pitch-wheel records restores the defaults");
}
int main(){
    auto p=std::make_unique<Virion>();
    int glide=-1;
    for(int index=0;index<kParamCount;++index)
        if(p->param(index).id=="tiModulation.portamento")glide=index;
    check(glide>=0,"Portamento binding is registered");
    p->set(kKeyModeIndex,0);check(!p->getBool(kMonoSwitchIndex),"Poly shows Mono off");
    p->set(kMonoSwitchIndex,1);check(p->getInt(kKeyModeIndex)==1,"Mono switch activates default Mono 1");
    for(int mode=1;mode<=4;++mode){
        p->set(kKeyModeIndex,float(mode));check(p->getBool(kMonoSwitchIndex),"all mono modes show switch on");
        p->set(kMonoSwitchIndex,0);check(p->getInt(kKeyModeIndex)==0,"Mono off selects Poly");
        p->set(kMonoSwitchIndex,1);check(p->getInt(kKeyModeIndex)==mode,"Mono on remembers selected trigger/glide mode");
    }
    p->set(kKeyModeIndex,5);check(!p->getBool(kMonoSwitchIndex),"Hold remains polyphonic");
    p->set(kKeyModeIndex,4);const auto saved=state(*p,true);
    p->set(kKeyModeIndex,0);check(p->internalLoadState(saved.data(),saved.size()),"restore mode state");
    check(p->getInt(kKeyModeIndex)==4&&p->getBool(kMonoSwitchIndex),"canonical mode wins over stale switch on restore");
    p->set(kMonoSwitchIndex,0);p->set(glide,83);const auto off=p->internalSaveState();
    auto restored=std::make_unique<Virion>();check(restored->internalLoadState(off.data(),off.size()),"restore switch-off state");
    check(restored->getInt(glide)==83,"MPC project round trip preserves the saved glide value");
    restored->set(kMonoSwitchIndex,1);check(restored->getInt(kKeyModeIndex)==4,"preferred Mono mode survives save while off");
    const auto old=state(*p,false);restored->set(kKeyModeIndex,3);
    check(restored->internalLoadState(old.data(),old.size())&&restored->getInt(kKeyModeIndex)==0&&!restored->getBool(kMonoSwitchIndex),"older state without key mode restores Poly");
    testPitchBendState(*restored);
    std::cout<<"PASS: Mono switch, glide, pitch-wheel controls, preset recall and legacy state\n";
}
