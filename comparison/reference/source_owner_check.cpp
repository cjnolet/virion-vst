#include "virion/ti2_source_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace so=virion::ti2::source_owner;
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto put=[&](EMemArea area,unsigned at,std::int64_t v){memory.set(area,at,unsigned(v)&0xffffff);};
    const auto get=[&](EMemArea area,unsigned at){return so::Word(virion::ti2::lfo_words::wrap(memory.get(area,at)));};
    const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return v.var;};
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w;
        while(f>>std::hex>>w)put(MemArea_P,at++,w);return f.eof();};
    virion::ti2::lfo_words::Resources resources;std::ifstream rf(argv[3]);
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||!virion::ti2::lfo_words::loadResources(rf,resources))return 2;
    for(unsigned i=0;i<129;++i)put(MemArea_Y,0x40082+i,resources.sine[i]);
    for(unsigned i=0;i<110;++i)put(MemArea_Y,0x4696d+i,resources.exponential[i]);
    constexpr unsigned physical=0x50,part=0x72000,external=part+0x169;
    const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);
        put(MemArea_X,0,part);put(MemArea_Y,0,external);put(MemArea_X,2,physical);put(MemArea_Y,2,0x1000);
        wr(Reg_R0,physical);wr(Reg_R1,part);wr(Reg_R4,external);};
    const auto run=[&](unsigned entry){put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);
        unsigned count=0;while(dsp.getPC().var!=0x20002&&count++<4000)dsp.execInterpreter();
        return dsp.getPC().var==0x20002;};
    const auto installState=[&](const so::State& s){
        for(unsigned i=0;i<4;++i) {
            const auto& e=s.envelopes[i];const auto at=physical+3*i;
            put(MemArea_X,at,e.envelope.level48>>24);put(MemArea_Y,at,e.envelope.level48);
            put(MemArea_X,at+1,e.envelope.stage);put(MemArea_Y,at+1,e.marker);
            put(MemArea_X,at+2,e.timer48>>24);put(MemArea_Y,at+2,e.timer48);
        }
        for(unsigned i=0;i<3;++i) {
            const auto& l=s.lfos[i];const auto at=physical+12+3*i;
            put(MemArea_X,at,l.rateBasis);put(MemArea_Y,at,l.unusedY0);
            put(MemArea_X,at+1,l.phase);put(MemArea_Y,at+1,l.phaseHistory);
            put(MemArea_X,at+2,l.waveHistory);put(MemArea_Y,at+2,l.randomHistory);
        }
    };
    const auto stateEqual=[&](const so::State& s){
        for(unsigned i=0;i<4;++i) {
            const auto& e=s.envelopes[i];const auto at=physical+3*i;
            if(get(MemArea_X,at)!=virion::ti2::lfo_words::wrap(e.envelope.level48>>24)||get(MemArea_Y,at)!=virion::ti2::lfo_words::wrap(e.envelope.level48)||
               unsigned(get(MemArea_X,at+1))!=e.envelope.stage||get(MemArea_Y,at+1)!=e.marker||
               get(MemArea_X,at+2)!=virion::ti2::lfo_words::wrap(e.timer48>>24)||get(MemArea_Y,at+2)!=virion::ti2::lfo_words::wrap(e.timer48))return false;
        }
        for(unsigned i=0;i<3;++i) {
            const auto& l=s.lfos[i];const auto at=physical+12+3*i;
            if(get(MemArea_X,at)!=l.rateBasis||get(MemArea_Y,at)!=l.unusedY0||get(MemArea_X,at+1)!=l.phase||get(MemArea_Y,at+1)!=l.phaseHistory||get(MemArea_X,at+2)!=l.waveHistory||get(MemArea_Y,at+2)!=l.randomHistory)return false;
        }
        return true;
    };
    const auto installPart=[&](const so::Part& p){
        for(unsigned i=0;i<4;++i)for(unsigned j=0;j<6;++j) {
            const auto at=part-0x40+i*6+j;const auto& d=p.envelopes[i].ordinary[j];
            put(MemArea_X,at,d.coefficient);put(MemArea_Y,at+0x169,d.target);
        }
        for(unsigned i=0;i<8;++i){put(MemArea_X,0xb12+i,p.envelopes[0].internal[i].coefficient);put(MemArea_Y,0xb12+i,p.envelopes[0].internal[i].target);}
        for(unsigned i=0;i<3;++i) {
            const auto& d=p.lfos[i];const auto at=part-0x27+8*i;
            put(MemArea_X,at,d.rate);put(MemArea_X,at+1,d.waveform);
            put(MemArea_Y,at+0x169,d.contour);put(MemArea_Y,at+0x16a,d.flags);
            put(MemArea_Y,at+0x16b,d.offset);put(MemArea_Y,at+0x16c,d.clock);
        }
        put(MemArea_X,part-0x28,p.lfo3FadeCoefficient);
        put(MemArea_Y,external+0x32,p.inputFollower);put(MemArea_X,part+0xb2,p.matrixEnabled);
        put(MemArea_X,part+0xca,p.lfo1Matrix);put(MemArea_X,part+0xcb,p.lfo2Matrix);
    };
    std::mt19937 rng(360036);const auto randomWord=[&](){return so::Word(rng()&0xffffff)-8388608;};
    for(unsigned test=0;test<65536;++test) {
        std::array<so::Word,4> shared{{randomWord(),randomWord(),randomWord(),randomWord()}};
        for(unsigned i=0;i<4;++i)put(MemArea_X,0x4c000+i,shared[i]);
        reset();const auto value=so::randomizeFilterSeed(shared);
        if(!value||!run(0x4fe89)||get(MemArea_X,0x100e)!=*value||get(MemArea_Y,0x46ac3)!=*value) {
            std::cerr<<"shared noise seed mismatch "<<test<<'\n';return 1;
        }
        for(unsigned i=0;i<4;++i)if(get(MemArea_X,0x4c000+i)!=shared[i]) {
            std::cerr<<"shared noise state mismatch "<<test<<" cell="<<i<<'\n';return 1;
        }
    }
    unsigned initializations=0,visits=0,lfoInitializations=0,chained=0;
    for(unsigned test=0;test<32768;++test) {
        so::Part p;p.originalR1=part;
        so::State s;
        for(unsigned i=0;i<4;++i) {
            p.envelopes[i].partR1=part+6*i;
            for(auto& d:p.envelopes[i].ordinary)d={randomWord(),so::Word(rng()&0x7fffff)};
            if(test<64)p.envelopes[i].ordinary[5]={0,-1};
            auto& e=s.envelopes[i];e.envelope.level48=(std::int64_t(rng()&0x7fffff)<<24)+(rng()&0xffffff);
            e.envelope.stage=part-0x40+6*i+test%6;e.marker=test<64?0:test%2?-0x100000:0;
            e.timer48=(std::int64_t(rng()%128)<<24)+(rng()&0xffffff);
        }
        for(unsigned i=0;i<3;++i) {
            p.lfos[i]={so::Word(rng()&0x7fffff),std::array<unsigned,3>{{0x4f51a,0x4f525,0x334}}[(test+i)%3],randomWord(),so::Word(rng()&0x7fffff),(test%4)*0x10000u,0};
            s.lfos[i]={randomWord(),randomWord(),randomWord(),randomWord(),randomWord(),randomWord()};
        }
        p.lfo3FadeCoefficient=randomWord();
        reset();installState(s);installPart(p);
        const auto trigger=so::Word(int(test%3)-1)*65536;
        put(MemArea_X,0x49238,trigger);
        if(!so::initializeEnvelopes(s,p,trigger))return 3;
        // Actual P564F6..501 source initializer sequence, ending before4F7C2.
        dsp.setPC(0x564f6);unsigned steps=0;
        while(dsp.getPC().var!=0x56502&&steps++<256)dsp.execInterpreter();
        if(dsp.getPC().var!=0x56502||!stateEqual(s)){std::cerr<<"envelope init mismatch pc="<<std::hex<<dsp.getPC().var<<" stage0="<<get(MemArea_X,physical+1)<<"/"<<s.envelopes[0].envelope.stage<<" lfo0="<<get(MemArea_X,physical+12)<<"/"<<s.lfos[0].rateBasis<<" "<<std::dec<<test<<'\n';return 1;}
        ++initializations;
        // Actual P564D4..4DC initializes all three deterministic LFO owners.
        std::array<virion::ti2::lfo_words::Initialization,3> input{};
        const auto note=so::Word(rng()&0x7f0000),key=so::Word(rng()&0x7f0000);
        const auto prior=randomWord(),jitter=randomWord();
        for(unsigned i=0;i<3;++i) {
            auto& c=input[i];c.trigger=trigger;c.voiceControl=test%4==0?-1:0;
            c.noteSource=note;c.keyfollowSource=key;c.partMode=test%4;c.jitter=jitter;
            c.priorPhase=prior;c.initialPhase=randomWord();c.initialPhaseHistory=randomWord();
            c.initialWaveHistory=randomWord();c.initialRandomHistory=randomWord();c.keyfollowDepth=so::Word(rng()&0x3fffff);
            const auto at=part-0x27+8*i;
            put(MemArea_X,at+6,c.initialPhase);put(MemArea_Y,at+0x16f,c.initialPhaseHistory);
            put(MemArea_X,at+7,c.initialWaveHistory);put(MemArea_Y,at+0x170,c.initialRandomHistory);
            put(MemArea_Y,at+0x16d,c.keyfollowDepth);
        }
        put(MemArea_X,part+0x118,input[0].partMode);put(MemArea_X,part-8,key);
        put(MemArea_X,3,note);put(MemArea_X,0x4923a,jitter);
        put(MemArea_Y,physical+0x30,input[0].voiceControl);put(MemArea_Y,physical+0x2e,prior);
        wr(Reg_R0,physical);wr(Reg_R1,part);wr(Reg_R4,external);
        dsp.setPC(0x564d4);steps=0;
        while(dsp.getPC().var!=0x564dd&&steps++<2048)dsp.execInterpreter();
        if(!so::initializeLfos(s,p,input,resources)||dsp.getPC().var!=0x564dd||!stateEqual(s)) {
            std::cerr<<"lfo initializer mismatch "<<test<<'\n';return 1;
        }
        ++lfoInitializations;
        // Preserve initialized envelope histories through actual all-source visit.
        reset();installState(s);installPart(p);const auto shift=test%8;put(MemArea_Y,0x4856b,shift);
        const auto result=so::service(s,p,shift,resources);
        if(!result||!run(0x5648d)||!stateEqual(s)){std::cerr<<"source state mismatch "<<test<<" shift="<<shift<<'\n';return 1;}
        for(unsigned i=0;i<7;++i)if(get(MemArea_Y,7+i)!=result->words[i]) {
            std::cerr<<"source output mismatch "<<test<<" lane="<<i<<" got="<<get(MemArea_Y,7+i)<<" want="<<result->words[i]<<'\n';return 1;
        }
        if(reg(Reg_R0)!=physical)return 1;
        ++visits;
        if(test<64)for(unsigned tick=0;tick<64;++tick) {
            reset();
            if(tick==16) {
                virion::ti2::voice_work::Saved saved;saved.at(0x1f84)=1;
                if(!so::release(s,p,saved))return 1;
                put(MemArea_X,0x1f84,1);dsp.setPC(0x563ec);steps=0;
                while(dsp.getPC().var!=0x563fc&&steps++<64)dsp.execInterpreter();
                if(dsp.getPC().var!=0x563fc||!stateEqual(s)){std::cerr<<"release sequence mismatch\n";return 1;}
            }
            if(tick==32||tick==48) {
                const auto triggerAgain=tick==32?0:0x10000;
                if(!so::initializeEnvelopes(s,p,triggerAgain))return 1;
                put(MemArea_X,0x49238,triggerAgain);wr(Reg_R0,physical);wr(Reg_R1,part);
                dsp.setPC(0x564f6);steps=0;
                while(dsp.getPC().var!=0x56502&&steps++<256)dsp.execInterpreter();
                if(dsp.getPC().var!=0x56502||!stateEqual(s)){std::cerr<<"retrigger sequence mismatch\n";return 1;}
            }
            reset();put(MemArea_Y,0x4856b,shift);
            const auto value=so::service(s,p,shift,resources);
            if(!value||!run(0x5648d)||!stateEqual(s)){std::cerr<<"chained source mismatch "<<test<<'/'<<tick<<" has="<<bool(value)<<" pc="<<std::hex<<dsp.getPC().var<<" stages="<<s.envelopes[0].envelope.stage<<','<<s.envelopes[1].envelope.stage<<','<<s.envelopes[2].envelope.stage<<','<<s.envelopes[3].envelope.stage<<'\n';return 1;}
            for(unsigned i=0;i<7;++i)if(get(MemArea_Y,7+i)!=value->words[i])return 1;
            ++chained;
        }
    }
    std::cout<<"PASS 65536 original four-word noise seed calls; original envelope initialization "<<initializations<<"; three-LFO initializer "<<lfoInitializations<<" and complete ordinary no-matrix P5648D source visits "<<visits<<"; chained release/retrigger "<<chained<<"; 42 state words and Y7..YD maxerror0\n";
}
