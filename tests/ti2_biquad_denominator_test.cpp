#include "virion/ti2_biquad_denominator_resources.hpp"
#include <cassert>
#include <sstream>
#include <vector>
namespace native=virion::ti2_filterbank;
int main() {
    std::vector<std::uint8_t> bytes(native::biquadDenominatorResourceBytes);
    const std::array<unsigned,8> header{{0x44425654,1,26,129,129,2,0,0}};
    for(unsigned i=0;i<header.size();++i)for(unsigned j=0;j<4;++j)
        bytes[i*4+j]=std::uint8_t(header[i]>>(j*8));
    assert(native::parseBiquadDenominatorTables(bytes.data(),bytes.size()));
    assert(!native::parseBiquadDenominatorTables(nullptr,bytes.size()));
    assert(!native::parseBiquadDenominatorTables(bytes.data(),bytes.size()-1));
    bytes[4]=2;
    assert(!native::parseBiquadDenominatorTables(bytes.data(),bytes.size()));
    bytes[4]=1;
    std::string payload(reinterpret_cast<const char*>(bytes.data()),bytes.size());
    std::istringstream good(payload),shortened(payload.substr(0,payload.size()-1)),extra(payload+"x");
    assert(native::loadBiquadDenominatorTables(good));
    assert(!native::loadBiquadDenominatorTables(shortened));
    assert(!native::loadBiquadDenominatorTables(extra));
    native::BiquadDenominatorTables tables;
    tables.resonance.fill(-0x200000);tables.frequency.fill(0x400000);
    for(auto f:{-0x800000,-1,0,1,0x7fffff})for(auto r:{-0x800000,0,0x100000,0x640000,0x7fffff}) {
        const auto output=native::denominator(f,r,0,0,tables);
        assert(output&&output->f1==0x300000&&output->f2==-0x200000);
    }
    assert(!native::denominator(0x800000,0,0,0,tables));
    assert(!native::denominator(0,0,0,-0x800001,tables));
}
