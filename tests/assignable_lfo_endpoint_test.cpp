#define VIRION_OSC_VOLUME_FIXTURE_ONLY
#include "ti2_oscillator_volume_modulation_test.cpp"

int main() {
    // Independent setter endpoints, with the established Noise exception.
    for(unsigned lfo=0;lfo<2;++lfo)for(unsigned destination:{22u,82u,100u,101u}) {
        check(tiAssignableLfoStaticDepth(lfo,destination,63)==8388607./8388608.,"Q23 maximum");
        for(int raw:{-64,-32,0,32,62})
            check(tiAssignableLfoStaticDepth(lfo,destination,int8_t(raw))==raw/64.,"interior/negative depth unchanged");
    }
    check(tiAssignableLfoStaticDepth(0,23,63)==1.,"LFO1 Noise endpoint preserved");
    check(tiAssignableLfoStaticDepth(1,23,63)==8388607./8388608.,"LFO2 endpoint");
    for(unsigned lfo=0;lfo<2;++lfo)for(unsigned destination:{22u,82u}) {
        for(int amount:{-64,0,32,62,63}) {
            auto p=patch();p.oscillatorSectionGain=.25;
            p.tiModulation.lfos[lfo].destination=uint8_t(destination);
            p.tiModulation.lfos[lfo].amount=int8_t(amount);p.lfos[lfo].rateHz=2;
            if(destination==82)route(p,0);
            auto q=p;
            q.tiModulation.slots[1]={3,{uint8_t(100+lfo),0,0},{-64,0,0}};
            const auto a=render(p),b=render(q);
            check(a==b,"zero-wheel amount writer remains exact null");
            check(a==render(p,37),"endpoint/interior callback partition");
        }
        auto p=patch();p.oscillatorSectionGain=.25;
        p.tiModulation.lfos[lfo].destination=uint8_t(destination);
        p.tiModulation.lfos[lfo].amount=63;p.lfos[lfo].rateHz=2;
        if(destination==82)route(p,0);
        const auto maximum=render(p);p.tiModulation.lfos[lfo].amount=62;
        check(maximum!=render(p),"maximum remains an audible active producer");
    }
    std::cout<<"PASS: assignable LFO endpoints, Noise exception, active receivers, zero writers, partitions and allocations\n";
}
