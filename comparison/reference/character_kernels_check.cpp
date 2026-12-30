// Original TI2 instruction differential checker; never linked into the plugin.
// All firmware words are supplied privately by the caller.
#include "virion/ti2_character_kernels.hpp"
#include "dsp56kEmu/dsp.h"
#include <array>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <random>
#include <string>
using namespace dsp56k;
namespace native=virion::ti2::character;
int main(int argc,char** argv) {
    if(argc!=3){std::cerr<<"usage: character-kernels-check internal.words program.words\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char* path,unsigned address){std::ifstream file(path);unsigned word=0;while(file>>std::hex>>word)memory.set(MemArea_P,address++,word);return file.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000))return 2;
    const auto put=[&](EMemArea area,unsigned at,int32_t word){memory.set(area,at,unsigned(word)&0xffffff);};
    const auto get=[&](EMemArea area,unsigned at){const auto v=memory.get(area,at);return v&0x800000?int32_t(v)-0x1000000:int32_t(v);};
    const auto wr=[&](EReg reg,unsigned word){dsp.writeReg(reg,TReg24(word));};
    std::mt19937 rng(5972559525u);
    const auto word=[&](){return int32_t(rng()&0xffffff)-8388608;};
    unsigned samples=0,states=0,blocks=0;
    for(unsigned kind=0;kind<3;++kind)for(unsigned test=0;test<4096;++test) {
        const unsigned frames=std::array<unsigned,5>{{2,4,16,64,128}}[test%5];
        const unsigned offset=test%7;const bool alias=(test%3)==0;
        const unsigned source=0x71000,destination=alias?source:0x72000;
        native::BiquadCoefficients c{word(),word(),word(),word(),word()};
        native::BiquadState history{word(),word(),word(),word()};
        native::FirstOrderState first{history.input1,history.output1};
        native::ScaledBiquadState scaled{history,word(),word()};
        std::array<int32_t,128> input{},expected{};for(unsigned i=0;i<frames;++i)input[i]=word();
        if(test<32) {
            // Original signed-word rails, zeros and half-word tie candidates.
            const int32_t low=-8388608,high=8388607;
            c={test&1?high:low,test&2?high:low,test&4?high:low,test&8?high:low,test&16?high:low};
        } else if(test<160) {
            // Isolate each product and differing edge/interior tie transfers.
            c={};const int32_t coefficient=(test&1)?2097152:2097153;
            switch(test%5){case 0:c.b0=coefficient;break;case 1:c.b1=coefficient;break;case 2:c.b2=coefficient;break;case 3:c.f1=coefficient;break;default:c.f2=coefficient;break;}
            for(unsigned i=0;i<frames;++i)input[i]=int32_t(i%11)-5;
            history={1,-3,5,-7};first={1,5};scaled={history,coefficient,-coefficient};
        }
        wr(Reg_SR,0);wr(Reg_SP,0);for(unsigned j=0;j<8;++j)wr(EReg(Reg_M0+j),0xffffff);wr(Reg_R3,0x70000);
        put(MemArea_Y,0x26,frames/2-1);put(MemArea_Y,0x27,offset);
        const unsigned start=kind==0?0x59525:kind==1?0x596a1:0x59725;
        const int32_t coefficients[]={c.b0,c.b1,c.b2,c.f1,c.f2};
        for(unsigned i=0;i<5;++i)put(MemArea_Y,0x38+i,coefficients[i]);
        if(kind==0){put(MemArea_Y,0x3a,c.f1);put(MemArea_Y,0x38,c.b0);put(MemArea_Y,0x39,c.b1);}
        const int32_t args0[]={int32_t(source),int32_t(destination),first.previousInput,first.previousOutput,0x1f00};
        const int32_t args1[]={int32_t(source),int32_t(destination),history.input2,history.input1,history.output2,history.output1,0x1f00};
        const int32_t args2[]={int32_t(source),int32_t(destination),scaled.history.input2,scaled.previousB2,scaled.history.input1,scaled.previousB1,scaled.history.output2,scaled.history.output1,0x1f00};
        const auto args=kind==0?args0:kind==1?args1:args2;const unsigned count=kind==0?5:kind==1?7:9;
        for(unsigned i=0;i<count;++i)put(MemArea_X,0x70000+i,args[i]);
        for(unsigned i=0;i<frames;++i)put(MemArea_X,source+offset+i,input[i]);
        for(unsigned i=0;i<frames;++i)expected[i]=kind==0
            ?native::firstOrder(input[i],{c.b0,c.b1,c.f1},first)
            :kind==1?native::biquad(input[i],c,history)
            :native::scaledBiquad(input[i],c,scaled,i,frames);
        dsp.setPC(start);unsigned steps=0;
        while(dsp.getPC().var!=0x1f00 && steps++<100000)dsp.execInterpreter();
        if(dsp.getPC().var!=0x1f00){std::cerr<<"original did not terminate\n";return 2;}
        for(unsigned i=0;i<frames;++i) {
            if(get(MemArea_X,destination+offset+i)!=expected[i]) {
                std::cerr<<"output mismatch kind="<<kind<<" case="<<test<<" frame="<<i<<" size="<<frames<<" expected="<<expected[i]<<" actual="<<get(MemArea_X,destination+offset+i)<<"\n";
                std::cerr<<" c="<<c.b0<<","<<c.b1<<","<<c.b2<<","<<c.f1<<","<<c.f2<<" initial=";for(unsigned q=2;q<count-1;++q)std::cerr<<args[q]<<",";std::cerr<<" input="<<input[0]<<"\n";return 1;
            }++samples;
        }
        const int32_t final0[]={first.previousInput,first.previousOutput};
        const int32_t final1[]={history.input2,history.input1,history.output2,history.output1};
        const int32_t final2[]={scaled.history.input2,scaled.previousB2,scaled.history.input1,scaled.previousB1,scaled.history.output2,scaled.history.output1};
        const auto final=kind==0?final0:kind==1?final1:final2;
        for(unsigned i=0;i<count-3;++i) {
            if(get(MemArea_X,0x70002+i)!=final[i]) {
                std::cerr<<"state mismatch kind="<<kind<<" case="<<test<<" state="<<i<<" expected="<<final[i]<<" actual="<<get(MemArea_X,0x70002+i)<<"\n";return 1;
            }++states;
        }++blocks;
    }
    std::cout<<"PASS: original first-order/ordinary/scaled Character kernels blocks="<<blocks<<" outputs="<<samples<<" states="<<states<<" max_word_error=0\n";
}
