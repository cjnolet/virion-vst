#include "virion/ti2_canonical_memory.hpp"
#include "dsp56kEmu/memory.h"
#include <iostream>
#include <stdexcept>
namespace c=virion::ti2::canonical_memory;
int main(){try{
    dsp56k::DefaultMemoryValidator validator;
    dsp56k::Memory original(validator,0x100000,0x100000,0x20000);
    c::Owner native;
    if(native.prepare(nullptr,0)!=c::Status::applied)throw std::runtime_error("prepare failed");
    std::uint64_t checks=0;
    const auto area=[](unsigned value){return value==0?dsp56k::MemArea_X:value==1?dsp56k::MemArea_Y:dsp56k::MemArea_P;};
    for(unsigned pass=0;pass<2;++pass)for(unsigned bank=0;bank<3;++bank)for(unsigned at=0;at<c::Owner::end;++at){
        const auto bits=(at*1664525u+bank*1013904223u+pass*69069u)&0xffffffu;
        const auto value=c::Word(dsp_lab::sign_extend(bits,24));
        original.set(area(bank),at,bits);
        if(native.write(c::Area(bank),at,value)!=c::Status::applied)throw std::runtime_error("native write rejected");
        for(unsigned other=0;other<3;++other){
            if(at<c::Owner::externalBegin&&pass==0&&other>bank)continue;
            const auto actual=native.read(c::Area(other),at);
            const auto expected=c::Word(dsp_lab::sign_extend(original.get(area(other),at),24));
            ++checks;if(!actual||*actual!=expected)throw std::runtime_error("physical alias mismatch");
        }
    }
    std::cout<<"PASS canonical P/X/Y banks, complete TI2 aperture original/native alias checks="<<checks<<" max_error=0\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
