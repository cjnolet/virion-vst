// Complete B8A -> P50444 -> twice B93 -> original stereo ring mixer oracle.
#include "virion/ti2_voice_two_pass.hpp"
#include "virion/ti2_split_filter_words.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace dsp56k;
namespace gain=virion::ti2::voice_gain;
namespace bus=virion::ti2::insert_bus;
int main(int argc,char** argv) {
    if(argc<3||argc>5)return 2;
    bool large=false;const char* panFile=nullptr;
    for(int i=3;i<argc;++i) {
        if(std::string(argv[i])=="--large-vectors") {if(large)return 2;large=true;}
        else {if(panFile)return 2;panFile=argv[i];}
    }
    const unsigned maximum=large?512:128;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w=0;
        while(f>>std::hex>>w){if(w>0xffffff)return false;memory.set(MemArea_P,at++,w);}return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0x50444)!=0x0b70c4)return 2;
    const auto put=[&](EMemArea area,unsigned at,std::int32_t v){memory.set(area,at,unsigned(v)&0xffffff);};
    const auto get=[&](EMemArea area,unsigned at){auto v=memory.get(area,at);return v&0x800000?std::int32_t(v)-0x1000000:std::int32_t(v);};
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
    memory.set(MemArea_P,0x1ef0,0x0d0b8a);
    std::mt19937 rng(240057);const auto word=[&](){return std::int32_t(rng()&0xffffff)-8388608;};
    gain::PanCoefficients originalPan;
    if(panFile){std::ifstream f(panFile);if(!gain::loadPanCoefficients(f,originalPan))return 2;}
    unsigned checkedWords=0,activePasses=0;
    for(unsigned test=0;test<16384;++test) {
        const bool split=test<8192;
        const unsigned frames=2+test%(maximum-1);
        const unsigned offset=std::array<unsigned,7>{{0,64,1408,1472,1504,1534,1535}}[(test/7)%7];
        const unsigned shift=test%(large?10:9);
        const unsigned partition=(frames&(frames-1))?0:((test/3)%(maximum/frames))*frames;
        const unsigned sourceBase=0xc00+partition;
        gain::Controls c{word(),word(),word(),word(),word(),word(),word(),word(),word(),word(),word(),0};
        gain::PanCoefficients p;for(auto& v:p.x)v=word();for(auto& v:p.y)v=word();
        if(panFile&&test%2==0)p=originalPan;
        gain::TwoPassHistory h;for(auto& v:h.pass)v={word(),word(),word()};
        if(test%17==0)for(unsigned pass=0;pass<(split?2u:1u);++pass) {
            auto steady=c;if(split)steady.voiceControl=pass?-8388608:8388607;
            gain::advance(steady,p,h.pass[pass]);
        }
        if(test%19==0) {c.amplitudeBase=0;c.amplitudeSource=0;for(auto& v:h.pass)v={};}
        const auto level=test%3?0x7f0000:word(),ramp=word();auto dirty=std::uint32_t(test%4);
        std::array<std::int32_t,512> x{},y{};for(unsigned i=0;i<maximum;++i)x[i]=word();for(unsigned i=0;i<maximum;++i)y[i]=word();
        bus::Ring l{},r{};for(auto& v:l)v=word();for(auto& v:r)v=word();
        if(test<256) {
            constexpr std::array<std::int32_t,8> edge{{-8388608,-8388607,-4194304,-1,0,1,4194304,8388607}};
            c.fade=edge[test%8];c.voiceControl=edge[(test/8)%8];
            for(auto& v:h.pass)v={edge[(test/16)%8],edge[(test/4)%8],edge[(test/2)%8]};
            x.fill(edge[test%8]);y.fill(edge[(test/8)%8]);
        }
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x70000);wr(Reg_R1,0x71040);wr(Reg_R2,0x72000);wr(Reg_R4,0x73000);wr(Reg_R6,sourceBase);
        wr(Reg_M6,frames-1);
        put(MemArea_X,2,0x70000);put(MemArea_Y,2,0x72000);put(MemArea_X,0,0x71040);put(MemArea_Y,0,0x73000);
        put(MemArea_X,0x70000,level);put(MemArea_X,0x71000,ramp);put(MemArea_X,0x71060,split?0x50201:0xa92);
        put(MemArea_Y,0x70030,c.voiceControl);put(MemArea_Y,7,c.amplitudeSource);
        put(MemArea_X,0x72023,c.amplitudeVelocity);put(MemArea_Y,0x73111,c.amplitudeBase);
        put(MemArea_X,0x1f86,c.fade);put(MemArea_Y,0x7302b,c.panBase);put(MemArea_X,0x7106d,c.panModDepth);
        put(MemArea_Y,0xc,c.panModSource);put(MemArea_X,0x7002f,c.velocity);
        put(MemArea_Y,0x7302c,c.panVelocityDepth);put(MemArea_Y,0x7302d,c.panControlDepth);
        put(MemArea_X,0x7202a,dirty);put(MemArea_Y,0x4856c,frames);put(MemArea_Y,0x4856d,frames-1);
        put(MemArea_Y,0x4856f,shift);put(MemArea_Y,0x48571,partition);
        put(MemArea_X,0x54139,(offset+bus::ringFrames-partition)%bus::ringFrames);put(MemArea_X,0x1f50,0x74000);put(MemArea_X,0x1f51,0x75000);
        put(MemArea_X,0x46d02,0xbe8);put(MemArea_X,0x46d04,0xbf7);put(MemArea_X,0x545fd,0);
        for(unsigned pass=0;pass<2;++pass) {const auto& v=h.pass[pass];
            put(MemArea_X,0x72024+3*pass,v.gain);put(MemArea_X,0x72025+3*pass,v.left);put(MemArea_X,0x72026+3*pass,v.right);}
        for(unsigned i=0;i<3;++i){put(MemArea_X,0xb43+i,p.x[i]);put(MemArea_Y,0xb43+i,p.y[i]);}
        for(unsigned i=0;i<frames;++i){put(MemArea_X,sourceBase+i,x[i]);put(MemArea_Y,sourceBase+i,y[i]);}
        for(unsigned i=0;i<bus::ringFrames;++i){put(MemArea_Y,0x74000+i,l[i]);put(MemArea_Y,0x75000+i,r[i]);}
        gain::TwoPassResult expected;
        if(split)expected=gain::processTwoPass(c,p,h,x.data(),y.data(),frames,level,ramp,dirty,l,r,offset,shift);
        else {
            auto v=gain::processAndAccumulate(c,p,h.pass[0],x.data(),frames,level,ramp,0xa92,dirty,l,r,offset,shift);
            expected.status=v.status;expected.pass[0]=v.trace;expected.mixedTargets[0]=v.mixedTargets;
        }
        const unsigned finalPass=split?1:0;
        if(expected.status!=gain::VectorStatus::applied)return 2;
        dsp.setPC(0x1ef0);unsigned steps=0;
        unsigned visits=0;
        while(dsp.getPC().var!=0x1ef1&&steps++<(large?100000u:20000u)) {
            if(dsp.getPC().var==0xbd7) {
                if(visits>(split?1u:0u))return 4;
                const auto& t=expected.pass[visits];
                if(get(MemArea_X,0x46d01)!=t.targets.left||get(MemArea_X,0x46d03)!=t.targets.right||
                   get(MemArea_Y,0x3a)!=int(t.effectiveDirty)) {
                    std::cerr<<"intermediate gain mismatch case="<<test<<" pass="<<visits<<'\n';return 1;}
                ++visits;
            }
            if(split&&dsp.getPC().var==0x5044d &&
                (get(MemArea_X,0x46d01)!=expected.mixedTargets[0].left||
                 get(MemArea_X,0x46d03)!=expected.mixedTargets[0].right)) {
                std::cerr<<"first mixer target mismatch case="<<test<<'\n';return 1;}
            dsp.execInterpreter();
        }
        if(visits!=(split?2u:1u))return 4;
        if(dsp.getPC().var!=0x1ef1){std::cerr<<"timeout case="<<test<<" pc="<<std::hex<<dsp.getPC().var<<'\n';return 3;}
        const auto check=[&](const char* stage,int actual,int wanted){++checkedWords;if(actual==wanted)return true;
            std::cerr<<"FAIL case="<<test<<" stage="<<stage<<" actual="<<actual<<" expected="<<wanted<<" frames="<<frames<<" offset="<<offset<<" dirty="<<test%4<<'\n';return false;};
        if(!check("control",get(MemArea_Y,0x70030),c.voiceControl)||!check("dirty",get(MemArea_X,0x7202a),dirty)||
           !check("effectiveDirty",get(MemArea_Y,0x3a),expected.pass[finalPass].effectiveDirty)||
           !check("targetL",get(MemArea_X,0x46d01),expected.mixedTargets[finalPass].left)||
           !check("targetR",get(MemArea_X,0x46d03),expected.mixedTargets[finalPass].right)||
           !check("published",get(MemArea_X,0x5413a),c.amplitudeSource)||
           (split&&!check("savedControl",get(MemArea_Y,0xe),c.voiceControl))||
           (split&&!check("R0",reg(Reg_R0),0x70000))||!check("R6",reg(Reg_R6),sourceBase)||!check("M6",reg(Reg_M6),frames-1))return 1;
        for(unsigned pass=0;pass<2;++pass) {const auto& v=h.pass[pass];
            if(!check("historyGain",get(MemArea_X,0x72024+3*pass),v.gain)||
               !check("historyL",get(MemArea_X,0x72025+3*pass),v.left)||
               !check("historyR",get(MemArea_X,0x72026+3*pass),v.right))return 1;
            if((split||pass==0)&&(v.left||v.right))++activePasses;}
        for(unsigned i=0;i<frames;++i)if(!check("sourceX",get(MemArea_X,sourceBase+i),x[i])||!check("sourceY",get(MemArea_Y,sourceBase+i),y[i]))return 1;
        for(unsigned i=0;i<bus::ringFrames;++i)if(!check("ringL",get(MemArea_Y,0x74000+i),l[i])||!check("ringR",get(MemArea_Y,0x75000+i),r[i]))return 1;
    }
    unsigned sourceWords=0;
    gain::SplitSourceState sourceState{};
    for(unsigned test=0;test<8192;++test) {
        const unsigned frames=1+test%maximum;
        std::array<std::int32_t,512> x{},y{};for(unsigned i=0;i<maximum;++i)x[i]=word();for(unsigned i=0;i<maximum;++i)y[i]=word();
        gain::SplitSourceCoefficients c{word(),word(),word(),word(),word()};
        if(test%7==0)for(auto& v:sourceState.y)v=word();
        if(test<512) {
            constexpr std::array<std::int32_t,8> edge{{-8388608,-8388607,-4194304,-1,0,1,4194304,8388607}};
            c={edge[test%8],edge[(test/8)%8],edge[(test/64)%8],word(),word()};
            x.fill(edge[(test/16)%8]);
        }
        wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);
        for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        wr(Reg_R0,0x70000);wr(Reg_R6,0xc00);wr(Reg_M6,frames==1?0xffffff:frames-1);
        put(MemArea_Y,0x4856c,frames);
        unsigned j=0;for(auto v:{c.b0,c.b1,c.b2,c.f1,c.f2})put(MemArea_X,0xb30+j++,v);
        for(unsigned i=0;i<4;++i)put(MemArea_Y,0x70000+i,sourceState.y[i]);
        for(unsigned i=0;i<frames;++i){put(MemArea_X,0xc00+i,x[i]);put(MemArea_Y,0xc00+i,y[i]);}
        if(!gain::processSplitSource(x.data(),frames,c,sourceState))return 2;
        dsp.setPC(0x50201);unsigned steps=0;
        while(dsp.getPC().var!=0x5021c&&steps++<(large?100000u:20000u))dsp.execInterpreter();
        if(dsp.getPC().var!=0x5021c)return 3;
        for(unsigned i=0;i<frames;++i) {
            if(get(MemArea_X,0xc00+i)!=x[i]||get(MemArea_Y,0xc00+i)!=y[i]) {
                std::cerr<<"source filter mismatch case="<<test<<" frame="<<i<<" actual="<<get(MemArea_X,0xc00+i)<<" expected="<<x[i]<<'\n';return 1;}
            sourceWords+=2;
        }
        for(unsigned i=0;i<4;++i)if(get(MemArea_Y,0x70000+i)!=sourceState.y[i]) {
            std::cerr<<"source history mismatch case="<<test<<" lane="<<i<<'\n';return 1;}
        if(reg(Reg_R6)!=(frames==1?0xc01:0xc00)||(reg(Reg_SR)&(1u<<11))){std::cerr<<"source register mismatch case="<<test<<" r6="<<std::hex<<reg(Reg_R6)<<" sr="<<reg(Reg_SR)<<"\n";return 1;}
        // Execute the original preceding X/Y vector exchange independently.
        wr(Reg_R6,0xc00);
        if(!gain::exchangeSplitVectors(x.data(),y.data(),frames))return 2;
        dsp.setPC(0x50184);steps=0;
        while(dsp.getPC().var!=0x5018b&&steps++<(large?100000u:20000u))dsp.execInterpreter();
        if(dsp.getPC().var!=0x5018b)return 3;
        for(unsigned i=0;i<frames;++i)if(get(MemArea_X,0xc00+i)!=x[i]||get(MemArea_Y,0xc00+i)!=y[i]){std::cerr<<"swap mismatch case="<<test<<" frame="<<i<<"\n";return 1;}
    }
    std::cout<<"PASS source_filter_vectors=8192 source_words="<<sourceWords<<" exchange_vectors=8192 source_sizes=1.."<<maximum<<" max_word_error=0\n";
    std::cout<<"PASS two_pass_vectors=8192 ordinary_vectors=8192 active_passes="<<activePasses<<" checked_words="<<checkedWords<<" sizes=2.."<<maximum<<" max_word_error=0 seed=240057\n";
}
