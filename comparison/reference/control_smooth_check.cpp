// Offline original-instruction differential checker; never part of audio build.
#include "virion/ti2_control_smooth.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace s=virion::ti2_control_smooth;
using Calls=std::vector<std::pair<unsigned,std::int32_t>>;
int main(int argc,char**argv){
    if(argc!=4){std::cerr<<"usage: control-smooth-check internal.words program.words private-clock-table.words\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char*path,unsigned address){std::ifstream f(path);unsigned word;while(f>>std::hex>>word)memory.set(MemArea_P,address++,word);return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0x51a10)!=0x47da00||
       memory.get(MemArea_P,0xc1c)!=0x061080||memory.get(MemArea_P,0x51afc)!=0x0a718e)return 2;
    std::ifstream clocks(argv[3]);unsigned word;
    for(unsigned i=0;i<22;++i){if(!(clocks>>std::hex>>word))return 2;memory.set(MemArea_X,0x48575+i,word);}
    std::string trailing;if(clocks>>trailing)return 2;
    const auto wr=[&](EReg reg,unsigned v){dsp.writeReg(reg,TReg24(v));};
    const auto reg=[&](EReg r){TReg24 result;dsp.readReg(r,result);return unsigned(result.var);};
    const auto signedWord=[](unsigned value){return std::int32_t(dsp_lab::sign_extend(value&0xffffff,24));};
    const auto prepare=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,0x10000);wr(Reg_R4,0x10169);};
    Calls actual;
    // The scheduler's receiver callback is an explicit boundary: record its
    // arguments and stop at P0CB4, without modifying original instructions.
    // Original DO bodies are stepped independently for their literal16 records,
    // because the release interpreter executes a complete DO within one call.
    // The receiving filter/oscillator and outer caller cadence are separate tests.
    const auto run=[&](unsigned start,unsigned stop=0u){
        dsp.setPC(start);
        for(unsigned steps=0;steps<100000;++steps){
            const auto pc=unsigned(dsp.getPC().var);

            if(pc==0xcb4){
                actual.emplace_back(reg(Reg_R2),signedWord(reg(Reg_Y0)));
                return true;
            }
            if(pc==stop || (memory.get(MemArea_P,pc)==0x00000c&&reg(Reg_SP)==0))return true;
            dsp.execInterpreter();
        }
        std::cerr<<"unexpected original path at "<<std::hex<<dsp.getPC().var<<std::dec<<'\n';return false;
    };
    unsigned checks=0;
    const auto compare=[&](const s::Controller& model,const Calls& expected){
        if(actual!=expected){std::cerr<<"callback mismatch case "<<checks<<" actual ";for(auto p:actual)std::cerr<<p.first<<':'<<p.second<<' ';std::cerr<<" expected ";for(auto p:expected)std::cerr<<p.first<<':'<<p.second<<' ';std::cerr<<'\n';return false;}
        for(unsigned index=0;index<16;++index){
            const auto& r=model.records()[index];
            const std::int32_t words[]{r.active,r.sequence,r.owner,r.receiver,r.current,r.target,r.increment};
            for(unsigned n=0;n<7;++n)if(memory.get(MemArea_X,0x49951+7*index+n)!=(unsigned(words[n])&0xffffff)){
                std::cerr<<"record mismatch case "<<checks<<" slot "<<index<<" word "<<n<<" actual "<<std::hex<<memory.get(MemArea_X,0x49951+7*index+n)<<" expected "<<(unsigned(words[n])&0xffffff)<<std::dec<<'\n';return false;
            }
        }
        if(memory.get(MemArea_Y,0x1021a)!=(unsigned(model.countdown())&0xffffff)){std::cerr<<"countdown mismatch\n";return false;}
        ++checks;return true;
    };
    std::mt19937 random(153);
    for(unsigned initialMode=0;initialMode<=20;++initialMode){
        s::Controller model;model.setMode(initialMode);
        for(unsigned n=0;n<16*7;++n)memory.set(MemArea_X,0x49951+n,0);
        memory.set(MemArea_Y,0x481a1,0);memory.set(MemArea_Y,0x481a5,0x10000);
        memory.set(MemArea_Y,0x1021a,0);memory.set(MemArea_Y,0x10167,0);
        prepare();dsp.writeReg(Reg_A,TReg56(std::uint64_t(initialMode)<<40));wr(Reg_Y0,initialMode<<16);actual.clear();
        if(!run(0x51afc)||memory.get(MemArea_X,0x100b1)!=unsigned(model.modeWord())){std::cerr<<"mode mismatch "<<initialMode<<'\n';return 1;}
        for(unsigned test=0;test<512;++test){
            actual.clear();Calls expected;
            const auto apply=[&](unsigned receiver,std::int32_t value){expected.emplace_back(receiver,value);};
            prepare();
            const unsigned event=test<64?0:random()%6;
            if(event<=1){
                const unsigned receiver=0x12001+2*(test<64?test%20:random()%20);
                const auto target=std::int32_t((test<128?test%128:random()%128)<<16);
                const bool eligible=(test%17)!=0,special=(test%29)==0;
                const unsigned token=special?0x4fc0b:receiver;
                memory.set(MemArea_X,token,0x13000);memory.set(MemArea_P,0x13000,eligible?1:0);
                wr(Reg_R2,token-1);wr(Reg_Y0,unsigned(target));
                auto result=model.receive(token,target,eligible,special);
                if(!result)return 2;
                expected.emplace_back(token,result->value);
                if(!run(0x51a10))return 3;
            }else if(event==2){
                const unsigned shift=random()%9;
                memory.set(MemArea_Y,0x4856b,shift);memory.set(MemArea_Y,0x481a3,0);
                model.ordinaryTick(shift,apply);
                for(unsigned slot=0;slot<16;++slot){
                    prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);
                    if(!run(0xc1e,0xc4b))return 3;
                }
            }else if(event==3){
                const bool pulse=(random()&1)!=0,primary=(random()%17)==0,secondary=(random()%19)==0;
                memory.set(MemArea_X,0xb54,pulse?1:0);memory.set(MemArea_X,0x46eaf,primary?1:0);memory.set(MemArea_X,0xb57,secondary?1:0);
                model.musicalTick(pulse,primary,secondary,apply);
                if(!run(0x51a8b,0x51aa9))return 3;
                if(unsigned(dsp.getPC().var)==0x51aa9)for(unsigned slot=0;slot<16;++slot){
                    prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);
                    memory.set(MemArea_X,0,0x10000);
                    if(!run(0x51ab0,0x51ac7))return 3;
                }
            }else if(event==4){
                model.noteOn(apply);
                if(model.modeWord()==0x30000)for(unsigned slot=0;slot<16;++slot){
                    prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);
                    memory.set(MemArea_X,0,0x10000);
                    if(!run(0x51ab0,0x51ac7))return 3;
                }
            }else{
                const unsigned mode=random()%21;model.setMode(mode);
                dsp.writeReg(Reg_A,TReg56(std::uint64_t(mode)<<40));wr(Reg_Y0,mode<<16);
                if(!run(0x51afc))return 3;
                if(memory.get(MemArea_X,0x100b1)!=unsigned(model.modeWord()))return 1;
            }
            if(!compare(model,expected)){std::cerr<<"initialMode="<<initialMode<<" localcase="<<test<<" event="<<event<<" nativeMode="<<std::hex<<model.modeWord()<<" actualMode="<<memory.get(MemArea_X,0x100b1)<<" pc="<<dsp.getPC().var<<" sp="<<reg(Reg_SP)<<std::dec<<'\n';return 1;}
        }
    }
    std::cout<<"PASS: "<<checks<<" original/native scheduler states, all21 modes, repeated edits,16-slot saturation, ordinary/music/note ticks and mode changes\n";
}
