// Exact original-instruction POSTMIX checker. Firmware/resources stay private.
#include "virion/ti2_postmix_resources.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace pm=virion::ti2::postmix;
int main(int argc,char** argv) {
    if(argc!=5)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned at){std::ifstream f(path);unsigned w;
        while(f>>std::hex>>w){if(w>0xffffff)return false;memory.set(MemArea_P,at++,w);}return f.eof();};
    pm::Resources resources;std::ifstream f(argv[3]);
    virion::ti2::EnvelopeTables envelope;std::ifstream ef(argv[4]);
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||!pm::loadResources(f,resources)||!virion::ti2::loadEnvelopeTables(ef,envelope)||memory.get(MemArea_P,0x505dc)!=0x0a71d5)return 2;
    auto put=[&](EMemArea a,unsigned at,pm::Word v){memory.set(a,at,unsigned(v)&0xffffff);};
    auto get=[&](EMemArea a,unsigned at){const auto v=memory.get(a,at);return v&0x800000?pm::Word(v)-0x1000000:pm::Word(v);};
    auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};
    auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    auto run=[&](unsigned pc,unsigned stop=0x505d5){dsp.setPC(pc);unsigned steps=0;
        while(dsp.getPC().var!=stop&&steps++<12000)dsp.execInterpreter();return dsp.getPC().var==stop;};
    std::mt19937 rng(270057);auto word=[&](){return pm::Word(rng()&0xffffff)-8388608;};
    for(unsigned i=0;i<33;++i)put(MemArea_Y,0x46d05+i,envelope.sustain[i]);
    std::uint64_t words=0;unsigned visits=0,connected=0;
    for(unsigned test=0;test<32768;++test) {
        pm::Vector input{},destination{};for(auto& x:input)x=word();for(auto& x:destination)x=word();
        pm::Word route=word(),part=word();pm::History history{word()};pm::DescriptorState descriptor{test%2?6:0,0};
        if(test%3==0)history.target=-8388608;
        if(test%3==1)history.target=pm::shared::roundShiftEvenClampI64x2<23,24>({std::int64_t(route)*part,0})[0];
        if(test<512) {
            constexpr std::array<int,8> edge{{-8388608,-8388607,-4194304,-1,0,1,4194304,8388607}};
            route=edge[test%8];part=edge[(test/8)%8];history.target=test%3?-8388608:edge[(test/64)%8];
        }
        reset();wr(Reg_R0,0x71000);wr(Reg_R1,0x72000);wr(Reg_R2,0x73000);wr(Reg_R3,0x73500);wr(Reg_N5,3);
        put(MemArea_X,0x72000,0x55440);put(MemArea_X,0x72001,12);put(MemArea_X,0x72002,0x73001);
        put(MemArea_X,0x72003,descriptor.active);put(MemArea_X,0x72004,descriptor.clearCountdown);
        put(MemArea_X,0x73000,part);put(MemArea_X,0x73001,route);
        put(MemArea_X,0x73500,history.target);put(MemArea_Y,0x55247,0x74000);put(MemArea_Y,0x16,1);put(MemArea_Y,0x27,0);
        for(unsigned i=0;i<64;++i){put(MemArea_X,0x71000+i,input[i]);put(MemArea_Y,0x7400c+i*32,destination[i]);}
        // JSR entry supplies a real return address through an existing RTS site.
        memory.set(MemArea_P,0x70000,0x0bf080);memory.set(MemArea_P,0x70001,0x505dc);
        if(pm::visit(input,destination,route,part,history,descriptor)!=pm::Status::applied)return 2;
        if(!run(0x70000,0x70002))return 2;
        for(unsigned i=0;i<64;++i)if(destination[i]!=get(MemArea_Y,0x7400c+i*32)) {
            std::cerr<<"visit mismatch case="<<test<<" frame="<<i<<" expected="<<destination[i]<<" actual="<<get(MemArea_Y,0x7400c+i*32)<<" route="<<route<<" part="<<part<<'\n';return 1;
        }
        if(history.target!=get(MemArea_X,0x73500)||descriptor.active!=get(MemArea_X,0x72003))return 1;
        ++visits;words+=66;
    }
    // Connected route composition, output overlap, primary/secondary order and
    // real descriptor55440 host-output interleave. Synthetic live coefficients
    // are intentional independent operands, never claimed hardware defaults.
    for(unsigned test=0;test<4096;++test) {
        reset();pm::Stereo input{};pm::Output output{};pm::State state{};
        for(auto& c:input)for(auto& x:c)x=word();
        for(auto& lane:output.lane)for(auto& x:lane)x=word();
        for(auto& h:state.history)if(test%3)h.target=word();
        state.additiveHistoryAvailable=true;
        for(auto& h:state.additiveHistory)h.target=word();
        for(unsigned d=0;d<resources.descriptorCount;++d)output.descriptor[d]={test%2?6:0,0};
        const auto primary=test%15,secondary=(test/15)%15;
        pm::RouteWords control{word(),test%3?pm::Word(resources.route[secondary].encoded):0,word(),word(),resources.route[primary].encoded};
        pm::LiveCoefficients live{{{{0x520b7,word()},{0x1f04,word()},{0x520cc,word()}}}};
        const virion::ti2::PartVolumeControls volume{int(rng()%0x7f0001),int(rng()%0x7f0001),
            int(rng()%0x7f0001),int(rng()%0x7f0001),(control.output&0x400000)!=0};
        if(test>=2048)control.composed=*virion::ti2::partVolumeWord(envelope,volume);
        state.historyBanksAlias=test%2;
        const unsigned partX=state.historyBanksAlias?0x76000:0x10000;
        const unsigned partY=state.historyBanksAlias?0x76169:0x11000;
        wr(Reg_R1,partX);wr(Reg_R4,partY);
        put(MemArea_X,0xb51,0);put(MemArea_X,0xb53,0);
        put(MemArea_Y,partY+0x29,control.composed);put(MemArea_X,0x46d2b,control.mode);
        put(MemArea_X,partX+0x30,control.primary);put(MemArea_X,partX+0x31,control.secondary);put(MemArea_X,partX+0x2e,control.output);
        put(MemArea_X,0x1f00,0x71000);put(MemArea_X,0x1f01,0x71100);
        put(MemArea_Y,0x55247,0x74000);put(MemArea_Y,0x16,1);put(MemArea_Y,0x27,0);
        for(const auto& c:live.values)put(MemArea_X,c.address,c.value);
        for(unsigned i=0;i<4;++i) {
            put(MemArea_Y,partY+0x2e + i,state.history[i].target);
            if(!state.historyBanksAlias)put(MemArea_X,partY+0x2e + i,state.additiveHistory[i].target);
        }
        for(unsigned d=0;d<resources.descriptorCount;++d) {
            const auto& descriptor=resources.descriptor[d];
            put(MemArea_X,descriptor.address,descriptor.callback);put(MemArea_X,descriptor.address+1,descriptor.lane);put(MemArea_X,descriptor.address+2,descriptor.coefficientAddress);
            put(MemArea_X,descriptor.address+3,output.descriptor[d].active);put(MemArea_X,descriptor.address+4,0);
        }
        for(unsigned i=0;i<64;++i){put(MemArea_X,0x71000+i,input[0][i]);put(MemArea_X,0x71100+i,input[1][i]);
            for(unsigned lane=0;lane<32;++lane)put(MemArea_Y,0x74000+lane+i*32,output.lane[lane][i]);}
        if(test>=2048) {
            put(MemArea_X,partX+0x28,volume.channelVolumeQ16);
            put(MemArea_X,partX+0x29,volume.field29Q16);
            put(MemArea_X,partX+0x2a,volume.field2aQ16);
            put(MemArea_Y,partY+0x28,volume.patchVolumeQ16);
            memory.set(MemArea_P,0x70001,0x504b8);
            if(!run(0x70000,0x70002)||get(MemArea_Y,partY+0x29)!=control.composed)return 1;
        }
        const auto status=pm::process(resources,input,output,control,live,state);
        if(status!=pm::Status::applied){std::cerr<<"status "<<int(status)<<'\n';return 2;}
        memory.set(MemArea_P,0x70001,0x50503);
        if(!run(0x70000,0x70002))return 2;
        for(unsigned lane=0;lane<32;++lane)for(unsigned i=0;i<64;++i)
            if(output.lane[lane][i]!=get(MemArea_Y,0x74000+lane+i*32)){
                std::cerr<<"connected mismatch case="<<test<<" lane="<<lane<<" frame="<<i<<" expected="<<output.lane[lane][i]<<" actual="<<get(MemArea_Y,0x74000+lane+i*32)<<'\n';return 1;}
        if(state.routeB51!=unsigned(memory.get(MemArea_X,0xb51))||state.routeB53!=unsigned(memory.get(MemArea_X,0xb53)))return 1;
        for(unsigned i=0;i<4;++i) {
            if(state.history[i].target!=get(MemArea_Y,partY+0x2e + i)||
               (state.historyBanksAlias?state.history[i].target:state.additiveHistory[i].target)!=get(MemArea_X,partY+0x2e + i)) {
                std::cerr<<"connected history bank mismatch case="<<test<<" history="<<i<<'\n';return 1;
            }
        }
        for(unsigned d=0;d<resources.descriptorCount;++d) {
            const auto& descriptor=resources.descriptor[d];
            if(output.descriptor[d].active!=get(MemArea_X,descriptor.address+3))return 1;
            if(descriptor.address!=resources.descriptor[0].address+5*d)return 2;
        }
        // The actual scheduler retirement service is independent of host
        // block boundaries. Exercise active reload and idle delayed clearing.
        put(MemArea_Y,0x55251,resources.descriptor[0].address);
        put(MemArea_Y,0x55252,resources.descriptorCount);
        memory.set(MemArea_P,0x70001,0x55293);
        for(unsigned epoch=0;epoch<7;++epoch) {
            if(pm::retire(resources,output)!=pm::Status::applied||!run(0x70000,0x70002))return 2;
            for(unsigned d=0;d<resources.descriptorCount;++d) {
                const auto& descriptor=resources.descriptor[d];
                if(output.descriptor[d].active!=get(MemArea_Y,descriptor.address+3)||
                   output.descriptor[d].clearCountdown!=get(MemArea_Y,descriptor.address+4)) {
                    std::cerr<<"retirement state mismatch "<<test<<" epoch "<<epoch<<" descriptor "<<d<<'\n';return 1;
                }
            }
            for(unsigned lane=0;lane<32;++lane)for(unsigned i=0;i<64;++i)
                if(output.lane[lane][i]!=get(MemArea_Y,0x74000+lane+i*32))return 1;
        }
        ++connected;words+=2048+8+resources.descriptorCount+7*(2048+2*resources.descriptorCount);
    }
    put(MemArea_Y,0x5bbfd,32);
    for(unsigned i=0;i<33;++i)put(MemArea_Y,0x5bbfe + i,resources.master[i]);
    unsigned masters=0;
    for(unsigned test=0;test<65536+128;++test) {
        const auto raw=test<128?pm::Word(test*65536):pm::Word(rng()%0x7f0001);
        reset();wr(Reg_R6,0x60000);put(MemArea_Y,0x16,1);put(MemArea_Y,0x520cd,0);
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(raw)*(std::uint64_t{1}<<24)));
        memory.set(MemArea_P,0x70001,0x520ba);
        if(!run(0x70000,0x70002))return 2;
        if(*pm::masterVolumeWord(resources,raw)!=get(MemArea_X,0x520b7)) {
            std::cerr<<"master mismatch raw="<<raw<<" actual="<<get(MemArea_X,0x520b7)<<" expected="<<*pm::masterVolumeWord(resources,raw)<<'\n';return 1;
        }
        ++masters;++words;
    }
    std::cout<<"PASS postmix visits="<<visits<<" connected="<<connected<<" connected_part_composers=2048 master_words="<<masters<<" checked_words="<<words<<" max_word_error=0\n";
}
