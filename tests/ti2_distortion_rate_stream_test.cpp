#include "virion/ti2_distortion_rate_stream.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
namespace r=virion::ti2::distortion_rate_word;
namespace c=virion::ti2::distortion_classic_word;
template<class A,class B> static void histories(const A& a,const B& b) {
    assert(a.countdown()==b.countdown());
    for(unsigned channel=0;channel<2;++channel) {
        assert(a.dryHistory()[channel].previousTarget==b.dryHistory()[channel].previousTarget);
        assert(a.wetHistory()[channel].previousTarget==b.wetHistory()[channel].previousTarget);
        const auto x=a.rateHistory()[channel],y=b.rateHistory()[channel];
        assert(x.phase==y.phase&&x.current==y.current&&x.previous==y.previous);
    }
}
static std::vector<unsigned char> read(const char* path) {
    std::ifstream file(path,std::ios::binary);assert(file);
    return {(std::istreambuf_iterator<char>(file)),{}};
}
int main(int argc,char** argv) {
    assert(argc==1||argc==3);
    auto controls=distortion_native_fixture::controls();r::Resources resources;
    resources.rate.fill(0x400000);resources.rate[0]=32;
    resources.bit.fill(0x400000);resources.bit[0]=8;
    if(argc==3) {
        const auto a=read(argv[1]),b=read(argv[2]);
        const auto rt=r::Resources::parse(a.data(),a.size());
        const auto ct=c::ControlResources::parse(b.data(),b.size());assert(rt&&ct);
        resources=*rt;controls=*ct;
    }
    std::mt19937 random(180019);c::Resources unused;
    const auto word=[&](){return int(random()&0xffffff)-8388608;};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned selector:{18u,19u}) {
        r::Graph graph;assert(graph.construct(selector));r::ModernStream stream;
        assert(!stream.active()&&!stream.construct(17)&&!stream.construct(20)&&stream.construct(selector));
        for(unsigned test=0;test<2048;++test) {
            r::GraphVisit visit;visit.mix=test%7?word():0x7fffff;visit.unity=0x7fffff;
            visit.drive=test%13<5?int(random()&0x7fffff):0;
            visit.smoothing=int(random()&0x7fffff);visit.tableOffset=1;
            visit.rate=controls.firstOrder.rateWords[(test/2)%2];visit.cutoffHigh=-1241210;
            visit.bitLimit=test%2?0x164000:0x7fffff;visit.bitUnity=0x7fffff;
            visit.reload=test%11?128:0;
            if(test%17==0)visit.mix=0x7fffef;if(test%19==0)visit.mix=0x7ffff0;
            std::array<std::array<int,64>,2> input{};
            for(auto& row:input)for(auto& sample:row)sample=test%23?word():0;
            auto expected=input;
            const bool explicitCoefficients=test%3==0;
            if(explicitCoefficients) {
                visit.produced=r::ModernControls{selector==18?word():int(random()&0x7fffff),
                    test%5?int(random()&0x7fffff):0x7fffff};
                assert(graph.process(resources,controls,unused,nullptr,visit,expected));
            } else assert(graph.processOriginal(resources,controls,unused,nullptr,visit,expected));
            auto invalid=visit;invalid.bitUnity=0x800000;
            assert(!stream.begin(invalid));
            assert(explicitCoefficients?stream.begin(visit):stream.beginOriginal(resources,controls,visit));
            assert(!stream.begin(visit));auto copy=stream;
            for(unsigned i=0;i<64;++i) {
                assert(stream.active()&&stream.index()==i);
                assert(!stream.step(controls,{input[0][i],0x800000})&&stream.index()==i);
                const auto actual=stream.step(controls,{input[0][i],input[1][i]});
                const auto cloned=copy.step(controls,{input[0][i],input[1][i]});
                assert(actual&&actual==cloned&&(*actual)[0]==expected[0][i]&&(*actual)[1]==expected[1][i]);
                if(i==17){auto middle=stream;stream=middle;}
            }
            assert(!stream.active()&&stream.index()==64&&!stream.step(controls,{0,0}));
            histories(stream,graph);histories(copy,graph);
        }
        assert(stream.construct(selector));r::Graph fresh;assert(fresh.construct(selector));histories(stream,fresh);
        // Reject after preparing gains/countdown; retry preserves their original
        // histories and the64-frame phase boundary.
        r::GraphVisit visit;visit.unity=0x7fffff;visit.mix=0x400000;visit.drive=1;
        auto saved=stream;assert(!stream.begin(visit));histories(stream,saved);
        visit.produced=r::ModernControls{0x400000,0x7fffff};
        assert(stream.begin(visit)&&saved.begin(visit));
        for(unsigned i=0;i<64;++i)assert(stream.step(controls,{12345,-67890})==saved.step(controls,{12345,-67890}));
        histories(stream,saved);
    }
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    std::cout<<"PASS modern reducer stream18/19: 4096 retained vectors, 524288 exact output words, original vector phase boundary, histories/copy/reset/retry and zero allocations; "
             <<(argc==1?"synthetic contract resources":"explicit original resources")<<'\n';
}
