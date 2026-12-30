// Differential execution of local, caller-supplied original TI2 instructions.
#include "virion/ti2_voice_control.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace control=virion::ti2::voice_control;
int main(int argc,char** argv) {
    if(argc!=6){std::cerr<<"usage: voice-control-check internal.words program.words envelope.tables voice-control.tables voice-gain.tables\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w=0;
        while(f>>std::hex>>w){if(w>0xffffff)return false;memory.set(MemArea_P,at++,w);}return f.eof();};
    virion::ti2::EnvelopeTables envelope;control::PanModulationTable pan;
    virion::ti2::voice_gain::PanCoefficients gainPan;
    std::ifstream ef(argv[3]),pf(argv[4]),gf(argv[5]);
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||!virion::ti2::loadEnvelopeTables(ef,envelope)||
       !control::loadPanModulationTable(pf,pan)||!virion::ti2::voice_gain::loadPanCoefficients(gf,gainPan)||
       memory.get(MemArea_P,0x5047a)!=0x6a8200)return 2;
    const auto put=[&](EMemArea area,unsigned at,std::int32_t v){memory.set(area,at,unsigned(v)&0xffffff);};
    const auto get=[&](EMemArea area,unsigned at){auto v=memory.get(area,at);return v&0x800000?std::int32_t(v)-0x1000000:std::int32_t(v);};
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto setA=[&](std::int32_t v){dsp.writeReg(Reg_A,TReg56(std::uint64_t(std::int64_t(v)*(std::int64_t{1}<<24))));};
    const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x70000);wr(Reg_R1,0x71000);wr(Reg_R4,0x73000);put(MemArea_Y,2,0x72000);};
    const auto run=[&](unsigned begin,unsigned end){dsp.setPC(begin);unsigned steps=0;
        while(dsp.getPC().var!=end&&steps++<512)dsp.execInterpreter();return dsp.getPC().var==end;};
    for(unsigned i=0;i<33;++i)put(MemArea_Y,0x46d05+i,envelope.sustain[i]);
    put(MemArea_Y,0x46d04,envelope.velocityGuard);
    for(unsigned i=0;i<9;++i)put(MemArea_Y,0x4847d+i,pan.values[i]);
    std::mt19937 random(230057);unsigned comparisons=0;
    const auto check=[&](unsigned test,const char* name,int actual,int wanted){
        if(actual==wanted){++comparisons;return true;}
        std::cerr<<"FAIL case="<<test<<" stage="<<name<<" actual="<<actual<<" expected="<<wanted<<'\n';return false;};
    for(unsigned test=0;test<65536;++test) {
        const auto raw=test<128?std::int32_t(test*65536):std::int32_t(random()%0x7f0001u);
        const auto velocity=1+test%127;
        reset();setA(raw);
        if(!run(0x504f1,0x504f6))return 3;
        const auto bipolar=virion::ti2::oscillatorMixCoordinate(raw);
        if(!check(test,"raw10",get(MemArea_Y,0x7302b),bipolar%2?bipolar-1:bipolar))return 1;
        reset();put(MemArea_X,0x72023,-1234567);setA(raw);if(!run(0x504f7,0x504f9))return 3;
        if(!check(test,"raw188",get(MemArea_X,0x7102c),bipolar))return 1;
        if(!check(test,"depthEditPreservesVoiceGain",get(MemArea_X,0x72023),-1234567))return 1;
        reset();setA(raw);if(!run(0x504fa,0x504fc))return 3;
        if(!check(test,"raw189",get(MemArea_Y,0x7302c),bipolar))return 1;
        reset();setA(raw);if(!run(0x504fd,0x504ff))return 3;
        if(!check(test,"raw90",get(MemArea_X,0x7102d),*control::panModulationDepth(pan,raw)))return 1;
        reset();setA(raw);if(!run(0x50500,0x50502))return 3;
        if(!check(test,"raw506",get(MemArea_Y,0x7302d),control::expanded(raw)))return 1;
        reset();put(MemArea_X,0x7102c,bipolar);wr(Reg_Y0,unsigned(control::expanded(std::int32_t(velocity*65536))));
        if(!run(0x5047a,0x50482))return 3;
        if(!check(test,"amplitudeVelocity",get(MemArea_X,0x72023),*control::amplitudeVelocityAtControl(envelope,raw,velocity)))return 1;
    }
    for(unsigned mode=0;mode<4;++mode) {
        reset();setA(std::int32_t(mode*65536));put(MemArea_X,0x71112,0);put(MemArea_Y,0x73116,1);
        if(!run(0x521d8,0x521e7))return 3;
        if(!check(mode,"inputModeBase",get(MemArea_Y,0x73111),mode==2?0x7fffff:0))return 1;
    }
    for(unsigned i=0;i<3;++i){put(MemArea_X,0xb43+i,gainPan.x[i]);put(MemArea_Y,0xb43+i,gainPan.y[i]);}
    for(unsigned test=0;test<4096;++test) {
        const auto raw=[&](){return std::int32_t(random()%0x7f0001u);};
        const auto signedWord=[&](){return std::int32_t(random()&0xffffff)-8388608;};
        const control::RawControls values{raw(),raw(),raw(),raw(),raw(),0};
        const auto velocity=1+test%127;
        const auto prepared=control::prepare(values,velocity,envelope,pan);if(!prepared)return 4;
        control::VectorSources sources{std::int32_t(random()&0x7fffff),signedWord(),signedWord(),signedWord(),test&3};
        if(test%2==0)sources.voiceControl=0; // original singleton allocation
        const auto bound=control::bind(*prepared,sources);if(!bound)return 4;
        auto history=virion::ti2::voice_gain::History{signedWord(),signedWord(),signedWord()};
        reset();
        // Original setters populate the actual fields subsequently read by B97.
        for(const auto& setter:std::array<std::array<unsigned,4>,5>{{
            {{0x504f1,0x504f6,unsigned(values.panorama),0}},
            {{0x504fd,0x504ff,unsigned(values.lfo2Panorama),0}},
            {{0x504f7,0x504f9,unsigned(values.amplitudeVelocity),0}},
            {{0x504fa,0x504fc,unsigned(values.panoramaVelocity),0}},
            {{0x50500,0x50502,unsigned(values.unisonPanSpread),0}}}}) {
            setA(std::int32_t(setter[2]));if(!run(setter[0],setter[1]))return 3;
        }
        wr(Reg_Y0,velocity*65536);if(!run(0x53435,0x5343a))return 3;
        if(!check(test,"noteVelocity",get(MemArea_X,0x7002f),prepared->velocity))return 1;
        if(!run(0x5047a,0x50482))return 3;
        put(MemArea_Y,0x70030,sources.voiceControl);put(MemArea_Y,7,sources.amplitudeEnvelope);
        put(MemArea_Y,0xc,sources.lfo2);put(MemArea_X,0x1f86,sources.fade);put(MemArea_Y,0x3a,sources.effectiveDirty);
        setA(0);put(MemArea_X,0x71112,0);put(MemArea_Y,0x73116,1);
        if(!run(0x521d8,0x521e7))return 3;
        wr(Reg_R2,0x72000);wr(Reg_N2,0x24);
        put(MemArea_X,0x72024,history.gain);put(MemArea_X,0x72025,history.left);put(MemArea_X,0x72026,history.right);
        const auto trace=virion::ti2::voice_gain::advance(*bound,gainPan,history);if(!trace)return 4;
        if(!run(0xb97,0xbd7))return 3;
        if(!check(test,"composedOldLeft",get(MemArea_X,0x46d01),trace->targets.left)||
           !check(test,"composedOldRight",get(MemArea_X,0x46d03),trace->targets.right)||
           !check(test,"composedNewGain",get(MemArea_X,0x72024),history.gain)||
           !check(test,"composedNewLeft",get(MemArea_X,0x72025),history.left)||
           !check(test,"composedNewRight",get(MemArea_X,0x72026),history.right))return 1;
    }
    std::cout<<"PASS: 65536 raw-control/velocity cases plus4096 connected raw setters/note/Controls/gain-history cases; "
             <<comparisons<<" exact original words; seed230057\n";
}
