#include "virion/ti2_distortion.hpp"
#ifndef VIRION_FROZEN_DISTORTION_HEADER
#error "Supply the explicitly frozen, renamed LegacyDistortion header"
#endif
#include VIRION_FROZEN_DISTORTION_HEADER
#include <cstring>
#include <iostream>
#include <limits>
#include <random>

// Preservation of the remaining approximate1/4/6 implementations only. This
// neither qualifies their TI2 fidelity nor generates missing original data.
int main() {
    using namespace virion::ti2;std::mt19937 random(140006);unsigned frames=0;
    FilterTables tables;tables.hasParallelShaper=true;
    for(unsigned i=0;i<9;++i){tables.hardInputGain[i]=0x100000+int(i*131072);tables.shaperOutputGain[i]=0x400000;}
    for(unsigned i=0;i<tables.shaperCurve.size();++i)tables.shaperCurve[i]=(int(i)-64)*65536;
    for(double rate:{8000.,44100.,48000.,192000.})for(unsigned selected:{1u,4u,6u}) {
        LegacyDistortion actual;FrozenLegacyDistortion baseline;
        actual.prepare(rate);baseline.prepare(rate);actual.setWaveShaperTables(tables);baseline.setWaveShaperTables(tables);
        actual.configure(selected,20.,true);baseline.configure(selected,20.,true);
        if(actual.enabled()!=baseline.enabled())return 1;if(!actual.enabled())continue;
        double drive=1.;
        for(unsigned i=0;i<4096;++i) {
            if(i%64==0) {
                drive=1.+19.*double(random()%128)/127.;const auto highcut=20.*std::pow(1000.,double(random()%128)/127.);
                actual.configure(selected,highcut,true);baseline.configure(selected,highcut,true);
            }
            if(i%1024==31){actual.reset();baseline.reset();}
            std::array<double,2> input{};for(auto& sample:input)sample=double(int(random()&0xffffff)-8388608)/2097152.;
            if(i%257==0)input={0.,-0.};if(i%521==0)input[0]=std::numeric_limits<double>::quiet_NaN();
            const auto a=actual.process(input,drive),b=baseline.process(input,drive);
            if(std::memcmp(a.data(),b.data(),sizeof(a))!=0){std::cerr<<"Remaining legacy changed rate="<<rate<<" selector="<<selected<<" frame="<<i<<'\n';return 1;}++frames;
        }
    }
    std::cout<<"PASS remaining Light1/Hard4/WaveShaper6 baseline preservation: "<<frames<<" bit-exact stereo frames, four rates, Drive/HighCut automation, reset, nonfinite containment and signed zero; no TI2 fidelity claim\n";
}
