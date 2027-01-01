// TI2-specific ownership check. The qualified native fresh-MMU allocation and
// ordered loader/stage owners supply every cell; absent inputs never become0.
#include "virion/ti2_canonical_startup.hpp"
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <vector>
namespace s=virion::ti2::canonical_startup;
namespace cm=virion::ti2::canonical_memory;
struct Observation {unsigned address=0;cm::Word value=0;};
int main(int argc,char** argv) {try {
    if(argc!=3&&argc!=4)return 2;
    std::ifstream loader(argv[1],std::ios::binary);
    const std::vector<std::uint8_t> bytes{std::istreambuf_iterator<char>(loader),{}};
    std::ifstream input(argv[2]);std::vector<Observation> observations;unsigned address,value;
    while(input>>std::hex>>address>>value) {
        if(!((address>=0x4535b&&address<=0x4575c)||(address>=0x40082&&address<=0x40102)))
            throw std::runtime_error("observation outside declared Light/sine regions");
        observations.push_back({address,s::rc::pointer(value)});
    }
    if(!input.eof()||observations.size()!=19*2*(1026+129))throw std::runtime_error("incomplete declared live observations");
    s::Owner owner;
    if(owner.freshOsTirusAllocation()!=s::Status::applied||owner.loadResource(bytes.data(),bytes.size())!=s::Status::applied)
        throw std::runtime_error("actual native allocation/loader rejected");
    std::uint64_t checked=0;unsigned phases=0;
    const auto compare=[&](const char* phase) {
        for(const auto& expected:observations) {
            const auto actual=owner.read(cm::Area::x,expected.address);
            if(!actual||*actual!=expected.value) {
                std::cerr<<"ownership mismatch phase="<<phase<<" address="<<std::hex<<expected.address<<std::dec<<'\n';
                throw std::runtime_error("current live region differs from native startup ownership");
            }
            ++checked;
        }
        ++phases;
    };
    compare("loader");
    if(owner.initializeHeap()!=s::Status::applied)throw std::runtime_error("heap");compare("heap");
    if(owner.initializeControlLeaves()!=s::Status::applied)throw std::runtime_error("control leaves");compare("control leaves");
    if(owner.bootstrapCode()!=s::Status::applied)throw std::runtime_error("code catalog");compare("code catalog");
    if(owner.bootstrapCompiler()!=s::Status::applied)throw std::runtime_error("compiler");compare("compiler");
    if(owner.initializeVoiceTemplates()!=s::Status::applied)throw std::runtime_error("voice templates");compare("voice templates");
    auto copied=owner;const auto before=owner.read(cm::Area::x,0x453be);
    if(copied.read(cm::Area::x,0x453be)!=before)throw std::runtime_error("copied physical ownership");
    if(argc==4) {
        std::ofstream curve(argv[3]);
        for(unsigned at=0x4535b;at<=0x4575c;++at) {
            const auto value=owner.read(cm::Area::x,at);if(!value)throw std::runtime_error("missing owned Light cell");
            curve<<std::hex<<s::rc::address(*value)<<'\n';
        }
        if(!curve)throw std::runtime_error("owned Light output failed");
    }
    std::cout<<"PASS native startup Light/sine ownership phases="<<phases<<" liveScenes=19 cores=2 exactChecks="<<checked
             <<"; actual fresh-MMU allocation/ordered loader, heap/control/code/compiler/template stores; no filled missing reads or ordinary activation claim\n";
    return 0;
} catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
