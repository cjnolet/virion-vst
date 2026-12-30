// Differential execution of local, caller-supplied original instructions.
#include "virion/ti2_voice_gain.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace gain=virion::ti2::voice_gain;
int main(int argc,char** argv) {
    if(argc!=3&&argc!=4){std::cerr<<"usage: voice-gain-check internal.words program.words [private-pan.tables]\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w=0;
        while(f>>std::hex>>w){if(w>0xffffff)return false;memory.set(MemArea_P,at++,w);}return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0xb97)!=0x0b70c5)return 2;
    const auto put=[&](EMemArea area,unsigned at,std::int32_t v){memory.set(area,at,unsigned(v)&0xffffff);};
    const auto get=[&](EMemArea area,unsigned at){auto v=memory.get(area,at);return v&0x800000?std::int32_t(v)-0x1000000:std::int32_t(v);};
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return v.var&0x800000?std::int32_t(v.var)-0x1000000:std::int32_t(v.var);};
    const auto run=[&](unsigned begin,unsigned end){dsp.setPC(begin);unsigned steps=0;
        while(dsp.getPC().var!=end&&steps++<256)dsp.execInterpreter();return dsp.getPC().var==end;};
    std::mt19937 rng(170057);const auto word=[&](){return std::int32_t(rng()&0xffffff)-8388608;};
    gain::PanCoefficients originalPan;
    if(argc==4){std::ifstream input(argv[3]);if(!gain::loadPanCoefficients(input,originalPan))return 2;}
    gain::History history{};
    for(unsigned test=0;test<65536;++test) {
        gain::Controls c{word(),word(),word(),word(),word(),word(),word(),word(),word(),word(),word(),rng()&0xffffff};
        gain::PanCoefficients p;for(auto& v:p.x)v=word();for(auto& v:p.y)v=word();
        if(argc==4&&test%2==0)p=originalPan;
        if(test%16==0)history={word(),word(),word()};
        if(test<512){constexpr std::array<std::int32_t,8> edge{{-8388608,-8388607,-4194304,-1,0,1,4194304,8388607}};
            history={edge[test%8],edge[(test/8)%8],edge[(test/64)%8]};c.effectiveDirty=test&1;}
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x70000);wr(Reg_R1,0x71000);wr(Reg_R2,0x72000);wr(Reg_R4,0x73000);wr(Reg_N2,0x24);
        put(MemArea_Y,0x70030,c.voiceControl);put(MemArea_Y,7,c.amplitudeSource);
        put(MemArea_X,0x72023,c.amplitudeVelocity);put(MemArea_Y,0x73111,c.amplitudeBase);
        put(MemArea_X,0x1f86,c.fade);put(MemArea_Y,0x7302b,c.panBase);put(MemArea_X,0x7102d,c.panModDepth);
        put(MemArea_Y,0xc,c.panModSource);put(MemArea_X,0x7002f,c.velocity);
        put(MemArea_Y,0x7302c,c.panVelocityDepth);put(MemArea_Y,0x7302d,c.panControlDepth);
        put(MemArea_Y,0x3a,c.effectiveDirty);put(MemArea_X,0x72024,history.gain);
        put(MemArea_X,0x72025,history.left);put(MemArea_X,0x72026,history.right);
        for(unsigned i=0;i<3;++i){put(MemArea_X,0xb43+i,p.x[i]);put(MemArea_Y,0xb43+i,p.y[i]);}
        auto expected=*gain::advance(c,p,history);
        const auto fail=[&](const char* stage,int actual,int wanted){std::cerr<<"FAIL case="<<test<<" stage="<<stage<<" actual="<<actual<<" expected="<<wanted<<'\n';return 1;};
        if(!run(0xb97,0xbb2))return 3;
        if(get(MemArea_X,0x46d01)!=expected.targets.left)return fail("targetL",get(MemArea_X,0x46d01),expected.targets.left);
        if(get(MemArea_X,0x46d03)!=expected.targets.right)return fail("targetR",get(MemArea_X,0x46d03),expected.targets.right);
        if(get(MemArea_X,0x5413a)!=expected.publishedAmplitudeSource)return 1;
        if(reg(Reg_Y1)!=expected.amplitude)return fail("amplitude",reg(Reg_Y1),expected.amplitude);
        if(!run(0xbb2,0xbcb))return 3;
        if(reg(Reg_Y0)!=expected.pan)return fail("pan",reg(Reg_Y0),expected.pan);
        if(!run(0xbcb,0xbd7))return 3;
        for(unsigned i=0;i<3;++i){const auto wanted=std::array<std::int32_t,3>{{history.gain,history.left,history.right}}[i];
            if(get(MemArea_X,0x72024+i)!=wanted)return fail(i==0?"historyGain":i==1?"historyL":"historyR",get(MemArea_X,0x72024+i),wanted);}
    }
    for(unsigned test=0;test<4096;++test) {
        const unsigned frames=2+test%127;
        std::array<std::int32_t,128> source{};for(auto& v:source)v=word();
        auto dirty=std::uint32_t(test%4);const auto control=word();
        const auto level=test%3?0x7f0000:word();
        wr(Reg_SR,0);wr(Reg_R0,0x70000);wr(Reg_R1,0x71040);wr(Reg_R6,0x74000);
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        put(MemArea_X,0x70000,level);put(MemArea_X,0x71000,control);
        put(MemArea_Y,0x3a,dirty);put(MemArea_Y,0x4856d,frames-1);
        for(unsigned i=0;i<frames;++i)put(MemArea_X,0x74000+i,source[i]);
        gain::dirtySource(source.data(),frames,level,control,dirty);
        if(test%4) {
            if(!run(0x50463,level<0x7f0000?0x101:0x50479))return 3;
        }
        if(get(MemArea_Y,0x3a)!=int(dirty))return 1;
        for(unsigned i=0;i<frames;++i)if(get(MemArea_X,0x74000+i)!=source[i]) {
            std::cerr<<"source mismatch case="<<test<<" i="<<i<<" expected="<<source[i]<<" actual="<<get(MemArea_X,0x74000+i)<<'\n';return 1;}
    }
    for(unsigned test=0;test<4096;++test) {
        const unsigned frames=2+test%127;
        gain::Controls c{word(),word(),word(),word(),word(),word(),word(),word(),word(),word(),word(),0};
        const auto level=test%3?0x7f0000:word();const auto ramp=word();
        auto dirty=std::uint32_t(test%4);
        std::array<std::int32_t,128> source{};for(auto& v:source)v=word();
        gain::History h{word(),word(),word()};auto p=originalPan;
        if(argc!=4){for(auto& v:p.x)v=word();for(auto& v:p.y)v=word();}
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x70000);wr(Reg_R1,0x71040);wr(Reg_R2,0x72000);wr(Reg_R4,0x73000);wr(Reg_R6,0x74000);
        put(MemArea_X,0x70000,level);put(MemArea_X,0x71000,ramp);put(MemArea_X,0x71060,0);
        put(MemArea_Y,0x70030,c.voiceControl);put(MemArea_Y,7,c.amplitudeSource);
        put(MemArea_X,0x72023,c.amplitudeVelocity);put(MemArea_Y,0x73111,c.amplitudeBase);
        put(MemArea_X,0x1f86,c.fade);put(MemArea_Y,0x7302b,c.panBase);put(MemArea_X,0x7106d,c.panModDepth);
        put(MemArea_Y,0xc,c.panModSource);put(MemArea_X,0x7002f,c.velocity);
        put(MemArea_Y,0x7302c,c.panVelocityDepth);put(MemArea_Y,0x7302d,c.panControlDepth);
        put(MemArea_X,0x7202a,dirty);put(MemArea_Y,0x4856d,frames-1);
        put(MemArea_X,0x72024,h.gain);put(MemArea_X,0x72025,h.left);put(MemArea_X,0x72026,h.right);
        for(unsigned i=0;i<3;++i){put(MemArea_X,0xb43+i,p.x[i]);put(MemArea_Y,0xb43+i,p.y[i]);}
        for(unsigned i=0;i<frames;++i)put(MemArea_X,0x74000+i,source[i]);
        const auto expected=gain::processVector(c,p,h,source.data(),frames,level,ramp,0,dirty);
        if(expected.status!=gain::VectorStatus::applied||!run(0xb8a,0xbd7))return 3;
        if(get(MemArea_Y,0x3a)!=int(expected.trace.effectiveDirty)||get(MemArea_X,0x5413a)!=expected.trace.publishedAmplitudeSource)return 1;
        if(get(MemArea_X,0x7202a)!=0||dirty!=0||get(MemArea_X,0x46d01)!=expected.trace.targets.left||
           get(MemArea_X,0x46d03)!=expected.trace.targets.right||get(MemArea_X,0x72024)!=h.gain||
           get(MemArea_X,0x72025)!=h.left||get(MemArea_X,0x72026)!=h.right) {
            std::cerr<<"connected mismatch case="<<test<<'\n';return 1;}
        for(unsigned i=0;i<frames;++i)if(get(MemArea_X,0x74000+i)!=source[i])return 1;
    }
    std::cout<<"PASS connected_vectors=4096 dirty_vectors=4096 vectors=65536 exact_targets=131072 exact_history_words=196608 max_word_error=0 seed=170057\n";
}
