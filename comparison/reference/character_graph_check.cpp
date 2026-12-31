// Original fixed-Character construction/gain/graph checks. Firmware is supplied
// privately and this checker is never linked into the native audio engine.
#include "virion/ti2_character_graph.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <random>
using namespace dsp56k;
namespace native=virion::ti2::character;

int main(int argc,char** argv) {
    if(argc!=3&&argc!=4){std::cerr<<"usage: character-graph-check internal.words program.words [private-coefficient-fixture.txt] | --seed memory.txt [private-coefficient-fixture.txt]\n";return 2;}
    std::array<native::CoefficientRows,5> bankRows{};std::array<std::int32_t,5> bankGains{};
    if(argc==4) {
        std::ifstream fixture(argv[3]);unsigned index=0;
        for(unsigned selector:{1u,2u,4u,5u,6u}) {
            unsigned actual=0;if(!(fixture>>actual)||actual!=selector)return 2;
            for(auto& row:bankRows[index])for(auto& word:row)if(!(fixture>>word)||!native::sampleWord(word))return 2;
            if(!(fixture>>bankGains[index])||!native::sampleWord(bankGains[index]))return 2;
            ++index;
        }
        std::string extra;if(fixture>>extra || fixture.bad())return 2;
    }
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned address){std::ifstream f(path);unsigned w=0;while(f>>std::hex>>w)memory.set(MemArea_P,address++,w);return f.eof();};
    if(std::string(argv[1])=="--seed") {
        std::ifstream input(argv[2]);unsigned area=0,address=0,value=0;
        while(input>>std::hex>>area>>address>>value) {
            if(area>2||address>=0x100000||value>0xffffff)return 2;
            memory.set(EMemArea(area),address,value);
        }
        if(!input.eof())return 2;
    } else if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
    const auto put=[&](EMemArea area,unsigned at,std::int32_t w){memory.set(area,at,unsigned(w)&0xffffff);};
    const auto get=[&](EMemArea area,unsigned at){const auto w=memory.get(area,at);return w&0x800000?std::int32_t(w)-0x1000000:std::int32_t(w);};
    const auto wr=[&](EReg reg,unsigned word){dsp.writeReg(reg,TReg24(word));};
    const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
    const auto run=[&](unsigned start,unsigned stop){dsp.setPC(start);unsigned steps=0;while(unsigned(dsp.getPC().var)!=stop&&steps++<100000)dsp.execInterpreter();return unsigned(dsp.getPC().var)==stop;};
    std::mt19937 rng(59712009u);
    const auto word=[&](){return std::int32_t(rng()&0xffffff)-8388608;};
    unsigned constructors=0,constructorWords=0,gainBlocks=0,gainOutputs=0,graphOutputs=0,graphStates=0,graphVectors=0;

    // Execute the real node constructors over dirty storage, including the
    // gain node's negative sentinel and copied pointer/argument advances.
    for(unsigned kind=0;kind<4;++kind)for(unsigned test=0;test<256;++test) {
        reset();wr(Reg_R3,0x70000);wr(Reg_R4,0x73000);
        const unsigned args=kind==3?3:2;
        const unsigned histories=kind==0?2:kind==1?4:kind==2?6:1;
        std::array<std::int32_t,3> pointers{{word(),word(),word()}};
        for(unsigned i=0;i<args;++i)put(MemArea_X,0x73000+i,pointers[i]);
        for(unsigned i=0;i<16;++i)put(MemArea_X,0x70000+i,word());
        const std::array<unsigned,4> start{{0x59516,0x59690,0x59712,0x5af4f}};
        const std::array<unsigned,4> stop{{0x5951e,0x5969a,0x5971e,0x5af58}};
        if(!run(start[kind],stop[kind]))return 2;
        const auto regs=dsp.readRegs();
        if(unsigned(regs.r[3].var)!=0x70000+args+histories || unsigned(regs.r[4].var)!=0x73000+args)return 1;
        for(unsigned i=0;i<args+histories;++i) {
            const auto expected=i<args?pointers[i]:kind==3?-8388608:0;
            if(get(MemArea_X,0x70000+i)!=expected){std::cerr<<"initializer mismatch\n";return 1;}
            ++constructorWords;
        }++constructors;
    }

    // Previous targets, sentinel initialization, vector ramps, near-unity
    // copies and in-place bypass are checked against original P5AF5F.
    for(unsigned test=0;test<4096;++test) {
        const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];
        const unsigned shift=test%9,offset=test%7;const bool alias=(test&1)!=0;
        const unsigned source=0x71000,destination=alias?source:0x72000;
        std::int32_t target=word(),previous=word();
        if(test<128) {
            constexpr std::array<std::int32_t,8> edges{{-8388608,-8388607,-1,0,1,0x7fffef,0x7ffff0,0x7fffff}};
            target=edges[test%8];previous=edges[(test/8)%8];
        } else if(test%4==0)previous=-8388608;
        native::GainHistory history{previous};native::GainVector gain;
        if(!gain.begin(target,history,frames,shift,alias))return 1;
        reset();wr(Reg_R3,0x70000);put(MemArea_Y,0x27,offset);put(MemArea_Y,0x20,shift);put(MemArea_Y,0x24,frames-1);
        put(MemArea_X,0x73000,target);
        const std::int32_t descriptor[]{0x73000,std::int32_t(source),std::int32_t(destination),previous,0x1f00};
        for(unsigned i=0;i<5;++i)put(MemArea_X,0x70000+i,descriptor[i]);
        std::array<std::int32_t,128> expected{};
        for(unsigned i=0;i<frames;++i){const auto input=word();put(MemArea_X,source+offset+i,input);expected[i]=*gain.step(input);}
        if(!run(0x5af5f,0x1f00))return 2;
        for(unsigned i=0;i<frames;++i) {
            const auto actual=get(MemArea_X,destination+offset+i);
            if(actual!=expected[i]) {
                std::cerr<<"gain mismatch case="<<test<<" i="<<i<<" frames="<<frames<<" shift="<<shift
                         <<" target="<<target<<" previous="<<previous<<" expected="<<expected[i]<<" actual="<<actual<<'\n';return 1;
            }++gainOutputs;
        }
        if(get(MemArea_X,0x70003)!=history.previousTarget)return 1;
        ++gainBlocks;
    }
    // Construct each complete fixed profile from the authentic node
    // initializers, then keep those original histories through changing
    // coefficient sets and caller-owned vector sizes. Initializers and audio
    // consumers execute original instructions; candidate state never seeds them.
    for(unsigned selector:{1u,2u,4u,5u,6u})for(unsigned test=0;test<128;++test) {
        const auto topology=*native::fixedTopology(selector);
        native::CoefficientRows rows{};native::FixedGraph graph;
        const auto bankIndex=selector<=2?selector-1:selector-2;
        const bool originalCoefficients=argc==4&&test<64;
        const std::int32_t gain=originalCoefficients?bankGains[bankIndex]:4194304+std::int32_t(test*1027);
        for(unsigned stage=0;stage<topology.sections;++stage) {
            rows[stage]={topology.chain[stage]==native::Section::scaledBiquad?65536:2097152,
                         32768,-16384,1048576,-524288};
            if(topology.chain[stage]==native::Section::firstOrder)rows[stage]={2097152,524288,1048576,0,0};
            for(unsigned channel=0;channel<2;++channel) {
                const auto kind=topology.chain[stage];
                const unsigned descriptor=0x70000+stage*64+channel*32;
                const unsigned source=(stage?0x72000:0x71000)+channel*256;
                reset();wr(Reg_R3,descriptor);wr(Reg_R4,0x73000);
                put(MemArea_X,0x73000,source);put(MemArea_X,0x73001,0x72000+channel*256);
                const unsigned start=kind==native::Section::firstOrder?0x59516:kind==native::Section::biquad?0x59690:0x59712;
                const unsigned end=kind==native::Section::firstOrder?0x5951e:kind==native::Section::biquad?0x5969a:0x5971e;
                const unsigned count=kind==native::Section::firstOrder?4:kind==native::Section::biquad?6:8;
                if(!run(start,end))return 2;
                put(MemArea_X,descriptor+count,0x1f00);
            }
        }
        if(originalCoefficients)rows=bankRows[bankIndex];
        if(topology.postGain)for(unsigned channel=0;channel<2;++channel) {
            const unsigned descriptor=0x70200+channel*32;
            reset();wr(Reg_R3,descriptor);wr(Reg_R4,0x73000);
            put(MemArea_X,0x73000,0x73100);put(MemArea_X,0x73001,0x72000+channel*256);put(MemArea_X,0x73002,0x72000+channel*256);
            if(!run(0x5af4f,0x5af58))return 2;
            put(MemArea_X,descriptor+4,0x1f00);
        }
        if(!graph.construct(selector,rows,gain))return 1;
        for(unsigned vector=0;vector<7;++vector) {
            const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[(test+vector)%5];
            const unsigned shift=std::array<unsigned,5>{{1,2,4,6,7}}[(test+vector)%5];
            const unsigned offset=(test+vector)%7;
            for(unsigned stage=0;stage<topology.sections;++stage) {
                if(!originalCoefficients) {
                    rows[stage][1]+=std::int32_t(vector*13);
                    if(topology.chain[stage]!=native::Section::firstOrder)rows[stage][2]-=std::int32_t(vector*7);
                }
            }
            const auto target=gain+(originalCoefficients?0:std::int32_t(vector*256));
            if(!graph.coefficients(rows,target)||!graph.beginVector(frames,shift))return 1;
            std::array<native::WordStereo,128> expected{};
            for(unsigned i=0;i<frames;++i) {
                const native::WordStereo input{{word()/16,word()/16}};
                for(unsigned channel=0;channel<2;++channel)put(MemArea_X,0x71000+channel*256+offset+i,input[channel]);
                expected[i]=*graph.step(input);
            }
            for(unsigned stage=0;stage<topology.sections;++stage)for(unsigned channel=0;channel<2;++channel) {
                reset();wr(Reg_R3,0x70000+stage*64+channel*32);
                put(MemArea_Y,0x26,frames/2-1);put(MemArea_Y,0x27,offset);
                for(unsigned i=0;i<5;++i)put(MemArea_Y,0x38+i,rows[stage][i]);
                const auto kind=topology.chain[stage];
                if(!run(kind==native::Section::firstOrder?0x59525:kind==native::Section::biquad?0x596a1:0x59725,0x1f00))return 2;
                const auto& state=graph.histories()[stage][channel];
                const std::int32_t first[]{state.history.input1,state.history.output1};
                const std::int32_t ordinary[]{state.history.input2,state.history.input1,state.history.output2,state.history.output1};
                const std::int32_t scaled[]{state.history.input2,state.previousB2,state.history.input1,state.previousB1,state.history.output2,state.history.output1};
                const auto values=kind==native::Section::firstOrder?first:kind==native::Section::biquad?ordinary:scaled;
                const unsigned count=kind==native::Section::firstOrder?2:kind==native::Section::biquad?4:6;
                for(unsigned i=0;i<count;++i) {
                    if(get(MemArea_X,0x70002+stage*64+channel*32+i)!=values[i]){std::cerr<<"graph history mismatch\n";return 1;}
                    ++graphStates;
                }
            }
            if(topology.postGain)for(unsigned channel=0;channel<2;++channel) {
                reset();wr(Reg_R3,0x70200+channel*32);
                put(MemArea_X,0x73100,target);put(MemArea_Y,0x27,offset);put(MemArea_Y,0x20,shift);put(MemArea_Y,0x24,frames-1);
                if(!run(0x5af5f,0x1f00))return 2;
                if(get(MemArea_X,0x70203+channel*32)!=graph.gainHistories()[channel].previousTarget)return 1;
                ++graphStates;
            }
            for(unsigned i=0;i<frames;++i)for(unsigned channel=0;channel<2;++channel) {
                if(get(MemArea_X,0x72000+channel*256+offset+i)!=expected[i][channel]) {
                    std::cerr<<"graph output mismatch selector="<<selector<<" test="<<test<<" vector="<<vector<<" frame="<<i<<'\n';return 1;
                }++graphOutputs;
            }
            ++graphVectors;
        }
    }
    std::cout<<"PASS: original constructors="<<constructors<<" constructor_words="<<constructorWords
             <<" gain_blocks="<<gainBlocks<<" gain_outputs="<<gainOutputs<<" graph_outputs="<<graphOutputs
             <<" graph_vectors="<<graphVectors<<" graph_states="<<graphStates<<'\n';
}
