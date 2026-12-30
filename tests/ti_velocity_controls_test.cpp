#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/patch_equal.hpp"
#include "virion/virus_import.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
namespace {
void check(bool value,const char* message){if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
double panRatio(unsigned depth,unsigned velocity) {
    virion::Patch patch;patch.oscillator1=virion::Waveform::sine;patch.oscillatorMix=0;
    patch.gain=.01;patch.amplitude={0,0,1,0};patch.detuneCents=0;
    patch.ti2PitchControls=true;patch.ti2OscillatorMix=true;
    patch.tiModulation.enabled=true;patch.tiModulation.panoramaVelocity=std::uint8_t(depth);
    auto engine=std::make_unique<virion::Engine>();engine->prepare(48000);check(engine->setPatch(patch),"TI pan fixture accepted");
    engine->noteOn(65,int(velocity));double left=0,right=0;
    std::array<float,8192> l{},r{};engine->render(l.data(),r.data(),l.size());
    for(unsigned i=4096;i<l.size();++i){left+=double(l[i])*l[i];right+=double(r[i])*r[i];}
    return std::sqrt(left/right);
}
std::vector<float> shapeResponse(unsigned source,unsigned depth,unsigned velocity,unsigned block=32) {
    virion::Patch patch;patch.oscillator1=patch.oscillator2=virion::Waveform::classic;
    patch.classicShapes={{.5,.5}};patch.oscillatorMix=double(source);
    patch.filter1Mode=patch.filter2Mode=virion::FilterMode::bypass;
    patch.gain=.01;patch.amplitude={0,0,1,0};patch.detuneCents=0;
    patch.tiModulation.enabled=true;patch.tiModulation.shapeVelocity[source]=std::uint8_t(depth);
    auto engine=std::make_unique<virion::Engine>();engine->prepare(48000);
    check(engine->setPatch(patch),"shape fixture accepted");engine->noteOn(65,int(velocity));
    std::vector<float> left(4096),right(4096);
    for(unsigned at=0;at<left.size();) {
        const auto frames=std::min(block,unsigned(left.size())-at);
        engine->render(left.data()+at,right.data()+at,frames);at+=frames;
    }
    return left;
}
}
int main() {
    using namespace virion;
    for(unsigned velocity=0;velocity<128;++velocity)
        check(ti2::velocityControlAccumulator(0,64,velocity)==0,"neutral depth is exact at every velocity");
    // Original firmware contrast at raw189=96, velocity64. End-to-end ratio
    // is independent of source amplitude, with the recovered TI Panorama law.
    check(std::abs(panRatio(64,64)-1)<1e-12,"neutral pan keeps mono centered");
    check(std::abs(panRatio(96,64)-.38315100806804625)<1e-5,"nonneutral pan follows original firmware contrast");
    check(std::abs(panRatio(32,64)*panRatio(96,64)-1)<1e-10,"opposite depths mirror stereo");
    for(unsigned source=0;source<2;++source) {
        const auto neutral=shapeResponse(source,64,64);
        check(shapeResponse(source,96,64)!=neutral,"shape velocity reaches each oscillator's audible shape");
        check(shapeResponse(source,32,64)!=neutral,"negative shape velocity reaches each oscillator");
        check(shapeResponse(source,96,64)==shapeResponse(source,96,64,37),"shape response is callback independent");
        check(shapeResponse(source,96,32)!=shapeResponse(source,96,100),"shape response consumes note velocity");
    }
    Patch authored;authored.tiModulation.enabled=true;
    authored.tiModulation.shapeVelocity={{0,127}};authored.tiModulation.panoramaVelocity=96;
    std::ostringstream text;check(saveSparsePreset(text,authored),"velocity fields save");
    Patch restored;std::istringstream input(text.str());check(loadPreset(input,restored)&&samePatch(authored,restored),"velocity fields round trip");
    Patch old;std::istringstream legacy("VirionPatch 3\n");check(loadPreset(legacy,old)&&old.tiModulation.shapeVelocity[0]==64&&
        old.tiModulation.shapeVelocity[1]==64&&old.tiModulation.panoramaVelocity==64,"older patches retain neutral controls");
    VirusSingle source;source.parameterCount=512;source.parameters[0]=12;
    source.parameters[175]=0;source.parameters[176]=127;source.parameters[189]=96;
    const auto imported=importVirusSingle(source);
    check(imported.patch.tiModulation.shapeVelocity==authored.tiModulation.shapeVelocity&&
          imported.patch.tiModulation.panoramaVelocity==96,"original velocity bytes reach native controls");
    auto changed=authored;changed.tiModulation.shapeVelocity[0]=1;check(!samePatch(authored,changed),"shape edits invalidate cached patches");
    changed=authored;changed.tiModulation.panoramaVelocity=95;check(!samePatch(authored,changed),"pan edits invalidate cached patches");
    std::cout<<"PASS: velocity import/state/cache contracts and original stereo response\n";
}
