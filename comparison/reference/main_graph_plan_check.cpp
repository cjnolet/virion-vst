#include "virion/ti2_main_graph_plan.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <vector>
using namespace dsp56k;
namespace g=virion::ti2::main_graph;
int main(int argc,char** argv) {
    if(argc!=4)return 2;
    DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
    Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
    std::ifstream seed(argv[1]);unsigned area,address,value;
    while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
    if(!seed.eof()||memory.get(MemArea_P,0x57dfb)!=0x60dc00)return 2;
    std::ifstream file(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(file)),{});
    auto resources=g::Resources::parse(bytes.data(),bytes.size());
    std::ifstream metadataFile(argv[3],std::ios::binary);auto metadata=virion::ti2_control_receivers::loadMetadata(metadataFile);
    if(!resources||!metadata)return 2;
    auto write=[&](EReg reg,unsigned word){dsp.writeReg(reg,TReg24(word));};
    unsigned cases=0;
    std::vector<unsigned> coordinates{1u,2u,25u,127u,65535u,65537u,131071u,0x7fffffu};
    for(unsigned raw=0;raw<128;++raw)coordinates.push_back(raw<<16);
    for(unsigned i=0;i<7;++i)for(unsigned enabled:{0u,1u,0x7fffffu})for(unsigned coordinate:coordinates) {
        g::Coordinates c;c.enable1F04=enabled;for(auto& v:c.value)v=0;c.value[i]=coordinate;
        if(i==0||i==6)c.value[0]=c.value[6]=coordinate;
        auto result=g::construct(*resources,*metadata,c,9,1);if(result.status!=g::Status::applied)return 1;
        const auto& row=resources->row(g::Module(i));const auto& choice=result.plan->selections[i].choice;
        // Seed oracle arguments from original MAIN words, independently of the
        // candidate resource. Execute original selector instructions only.
        const auto source=memory.get(MemArea_P,row.site+1),enable=memory.get(MemArea_P,row.site+2),table=memory.get(MemArea_P,row.site+3);
        memory.set(MemArea_X,0x18000,source);memory.set(MemArea_X,0x18001,enable);memory.set(MemArea_X,0x18002,table);
        memory.set(MemArea_X,source,coordinate);memory.set(MemArea_X,enable,enabled);
        write(Reg_SR,0);write(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned k=0;k<8;++k)write(EReg(Reg_M0+k),0xffffff);
        write(Reg_R4,0x18000);dsp.setPC(0x57dfb);
        unsigned steps=0;while(unsigned(dsp.getPC().var)!=choice.wrapper&&steps++<40)dsp.execInterpreter();
        if(steps>=40){std::cerr<<"selector mismatch row "<<i<<" coordinate "<<coordinate<<" enable "<<enabled<<" pc "<<std::hex<<dsp.getPC().var<<'\n';return 1;}
        // Alias ports and emptiness checked against independent original image.
        if(memory.get(MemArea_P,choice.wrapper+3)!=choice.body||memory.get(MemArea_P,choice.wrapper+1)!=choice.portCount)return 1;
        for(unsigned k=0;k<choice.portCount;++k)if(memory.get(MemArea_P,choice.body+k)!=choice.ports[k])return 1;
        if((memory.get(MemArea_P,choice.body+choice.portCount)==0x457dc4)!=choice.empty)return 1;
        ++cases;
    }
    g::GateHistory gate;
    if(*gate.visit(0)||!*gate.visit(5)||!*gate.visit(0)||*gate.visit(0)||!*gate.visit(2)||*gate.visit(-2))return 1;
    g::Requests requests;
    if(requests.programReceived()!=g::Requests::Status::requested||requests.selectorReceived(282)!=g::Requests::Status::requested||requests.selectorReceived(282)!=g::Requests::Status::requested||requests.generation()!=3||requests.selectorReceived(225)!=g::Requests::Status::notStructural)return 1;
    // Resource corruption, truncated input and control-callback mismatch are
    // explicit failures; no inferred constructor row is synthesized.
    if(g::Resources::parse(bytes.data(),bytes.size()-1))return 1;
    auto corrupt=bytes;corrupt[0]^=1;if(g::Resources::parse(corrupt.data(),corrupt.size()))return 1;
    corrupt=bytes;corrupt[4*(4+4)]^=1;auto mismatch=g::Resources::parse(corrupt.data(),corrupt.size());
    if(!mismatch)return 1;
    g::Coordinates all;all.enable1F04=1;for(auto& v:all.value)v=0;
    if(g::construct(*mismatch,*metadata,all,1,1).status!=g::Status::receiverMismatch)return 1;
    g::Coordinates incomplete;
    if(g::construct(*resources,*metadata,incomplete,1,1).status!=g::Status::missingCoordinate)return 1;
    if(g::receiveSimpleSelector(incomplete,228,0)||g::receiveSimpleSelector(incomplete,510,0))return 1;
    for(unsigned raw:{103u,266u,275u,282u})if(!g::receiveSimpleSelector(incomplete,raw,0))return 1;
    std::cout<<"PASS original MAIN selectors/alias ports "<<cases<<" cases\n";
}
