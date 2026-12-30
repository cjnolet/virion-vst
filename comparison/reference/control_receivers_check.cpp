// Original TI2 raw-dispatch boundary checker, never part of native audio.
#include "virion/ti2_control_receivers.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <tuple>
#include <vector>
using namespace dsp56k;
namespace r=virion::ti2_control_receivers;
using Calls=std::vector<std::tuple<unsigned,unsigned,std::int32_t>>;
int main(int argc,char**argv){
    if(argc!=6){std::cerr<<"usage: control-receivers-check internal.words program.words original-descriptors.words original-clocks.words receiver-resource.bin\n";return 2;}
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    const auto load=[&](const char*path,unsigned address){std::ifstream f(path);unsigned word;while(f>>std::hex>>word)memory.set(MemArea_P,address++,word);return f.eof();};
    if(!load(argv[1],0)||!load(argv[2],0x4f000)||memory.get(MemArea_P,0x51a10)!=0x47da00||memory.get(MemArea_P,0x51af0)!=0x224f00)return 2;
    // These two independent loader exports populate the original oracle;
    // candidate metadata never supplies original code, pointers or tables.
    std::ifstream descriptors(argv[3]),clocks(argv[4]);std::array<unsigned,1024> original{};
    for(auto& word:original)if(!(descriptors>>std::hex>>word))return 2;
    std::string trailing;if(descriptors>>trailing)return 2;
    unsigned word=0;
    for(unsigned i=0;i<22;++i){if(!(clocks>>std::hex>>word))return 2;memory.set(MemArea_X,0x48575+i,word);}
    if(clocks>>trailing)return 2;
    std::ifstream resource(argv[5],std::ios::binary);const auto metadata=r::loadMetadata(resource);if(!metadata)return 2;
    unsigned eligible=0,aliases=0;
    for(unsigned i=0;i<r::count;++i){
        const auto binding=metadata->binding(i);
        if(binding->descriptor!=r::valueBase+2*i+1 || binding->callback!=original[2*i+1] ||
           binding->eligible!=(memory.get(MemArea_P,original[2*i+1])!=0))return 1;
        eligible+=binding->eligible;
        for(unsigned j=0;j<i;++j)if(original[2*j+1]==original[2*i+1]){++aliases;break;}
    }
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value));};
    const auto reg=[&](EReg r){TReg24 result;dsp.readReg(r,result);return unsigned(result.var);};
    const auto signedWord=[](unsigned value){return std::int32_t(dsp_lab::sign_extend(value&0xffffff,24));};
    const auto prepare=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,0x10000);wr(Reg_R4,0x10169);};
    Calls actual;std::array<std::int32_t,r::count> dispatched{};std::array<bool,r::count> known{};
    const auto run=[&](unsigned start,unsigned stop=0u){
        dsp.setPC(start);
        for(unsigned steps=0;steps<100000;++steps){
            const auto pc=unsigned(dsp.getPC().var);
            if(pc==0xcb4){
                const auto descriptor=reg(Reg_R2);const auto ordinal=r::Metadata::ordinal(descriptor);if(!ordinal)return false;
                const auto value=signedWord(reg(Reg_Y0));
                actual.emplace_back(descriptor,memory.get(MemArea_X,descriptor),value);
                dispatched[*ordinal]=value;known[*ordinal]=true;
                return true;
            }
            if(pc==stop || (memory.get(MemArea_P,pc)==0x00000c&&reg(Reg_SP)==0))return true;
            dsp.execInterpreter();
        }
        std::cerr<<"Unexpected original PC "<<std::hex<<dsp.getPC().var<<'\n';return false;
    };
    const auto resetOriginal=[&](){
        for(unsigned i=0;i<1024;++i)memory.set(MemArea_X,r::valueBase+i,original[i]);
        for(unsigned i=0;i<16*7;++i)memory.set(MemArea_X,0x49951+i,0);
        memory.set(MemArea_Y,0x481a1,0);memory.set(MemArea_Y,0x481a5,0x10000);
        memory.set(MemArea_X,0x100b1,0);memory.set(MemArea_Y,0x1021a,0);
        memory.set(MemArea_Y,0x10167,0);known={};dispatched={};actual.clear();
    };
    unsigned checks=0;
    const auto compare=[&](const r::Ingress& model,const Calls& expected){
        if(actual!=expected){std::cerr<<"Raw callback mismatch at case "<<checks<<'\n';return false;}
        for(unsigned i=0;i<r::count;++i){
            const auto a=model.authored(i),d=model.dispatched(i);
            if((a&&unsigned(*a)!=memory.get(MemArea_X,r::valueBase+2*i)) || bool(d)!=known[i] || (d&&*d!=dispatched[i])){
                std::cerr<<"Authored/dispatched ownership mismatch "<<checks<<" ordinal "<<i<<'\n';return false;
            }
        }
        const auto& scheduler=model.scheduler();
        for(unsigned i=0;i<16;++i){
            const auto& v=scheduler.records()[i];const std::int32_t state[]{v.active,v.sequence,v.owner,v.receiver,v.current,v.target,v.increment};
            for(unsigned n=0;n<7;++n)if(memory.get(MemArea_X,0x49951+7*i+n)!=(unsigned(state[n])&0xffffff)){
                std::cerr<<"Queue mismatch case "<<checks<<" slot "<<i<<" word "<<n<<'\n';return false;
            }
        }
        if(memory.get(MemArea_X,0x100b1)!=(unsigned(scheduler.modeWord())&0xffffff)||
           memory.get(MemArea_Y,0x1021a)!=(unsigned(scheduler.countdown())&0xffffff))return false;
        ++checks;return true;
    };
    for(unsigned mode=0;mode<=20;++mode)for(unsigned ordinal=0;ordinal<r::count;++ordinal){
        resetOriginal();r::Ingress model;model.configure(*metadata);Calls expected;
        const auto apply=[&](r::ReceiverWord value){expected.emplace_back(value.binding.descriptor,value.binding.callback,value.rawWord);};
        const auto receive=[&](unsigned id,std::int32_t value){
            actual.clear();expected.clear();
            if(model.receive(id,value,apply).status!=r::Status::applied)return false;
            prepare();wr(Reg_R2,r::valueBase+2*id);wr(Reg_Y0,unsigned(value));
            if(!run(0x51a10))return false;
            if(id==r::modeOrdinal){
                // Execute the authentic mode callback after observing the
                // canonical dispatcher boundary. Other audio callbacks are
                // intentionally intercepted; their transfer laws are separate.
                prepare();wr(Reg_Y0,unsigned(value));dsp.writeReg(Reg_A,TReg56(std::uint64_t(value)<<24));
                if(!run(0x51afc))return false;
            }
            return compare(model,expected);
        };
        if(!receive(153,std::int32_t(mode<<16)))return 1;
        if(!receive(ordinal,std::int32_t((ordinal==153?1:20)<<16)))return 1;
        if(!receive(ordinal,std::int32_t((ordinal==153?2:100)<<16)))return 1;
        // Shared callback code does not coalesce distinct raw descriptors.
        for(unsigned partner=0;partner<r::count;++partner)
            if(partner!=ordinal && partner!=153 && original[2*partner+1]==original[2*ordinal+1]){
                if(!receive(partner,40<<16))return 1;
                break;
            }
        actual.clear();expected.clear();model.ordinaryTick(4,apply);
        memory.set(MemArea_Y,0x4856b,4);memory.set(MemArea_Y,0x481a3,0);
        for(unsigned slot=0;slot<16;++slot){prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);if(!run(0xc1e,0xc4b))return 3;}
        if(!compare(model,expected))return 1;
        if(!receive(ordinal,std::int32_t((ordinal==153?3:32)<<16)))return 1;
        actual.clear();expected.clear();model.noteOn(apply);
        if(model.scheduler().modeWord()==0x30000)for(unsigned slot=0;slot<16;++slot){
            prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);memory.set(MemArea_X,0,0x10000);
            if(!run(0x51ab0,0x51ac7))return 3;
        }
        if(!compare(model,expected))return 1;
        actual.clear();expected.clear();model.musicalTick(true,false,false,apply);
        prepare();memory.set(MemArea_X,0xb54,1);memory.set(MemArea_X,0x46eaf,0);memory.set(MemArea_X,0xb57,0);
        if(!run(0x51a8b,0x51aa9))return 3;
        if(unsigned(dsp.getPC().var)==0x51aa9)for(unsigned slot=0;slot<16;++slot){
            prepare();wr(Reg_R5,0x49951+7*slot);wr(Reg_N5,2);memory.set(MemArea_X,0,0x10000);
            if(!run(0x51ab0,0x51ac7))return 3;
        }
        if(!compare(model,expected))return 1;
    }
    unsigned specialChecks=0;
    for(unsigned descriptor:{r::specialDescriptor,r::valueBase+1})for(unsigned context:{0u,1u})for(unsigned value=1;value<=16;++value){
        prepare();wr(Reg_R2,descriptor);memory.set(MemArea_Y,0x10167,context);
        dsp.writeReg(Reg_A,TReg56(std::uint64_t(value)<<40));
        if(!run(0x51af0))return 3;
        const r::Binding binding{descriptor,r::specialDescriptor,true};
        const auto expected=binding.specialZeroContext(std::int32_t(context))?std::max(value,8u):value;
        if(reg(Reg_A1)!=(expected<<16)){std::cerr<<"Special descriptor identity mismatch\n";return 1;}
        ++specialChecks;
    }
    std::cout<<"PASS: "<<checks<<" original raw-dispatch/state transitions over512 canonical ordinals/all21 modes, "
             <<eligible<<" eligible bindings, "<<aliases<<" callback-code aliases and "<<specialChecks<<" special-descriptor contexts\n";
}
