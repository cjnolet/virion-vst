#include "virion/ti2_distortion_legacy_common_stream.hpp"
#include "ti2_distortion_wave_fixture.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
namespace c=virion::ti2::distortion_classic_word;
template<class A,class B>static void histories(const A& a,const B& b) {
    assert(a.legacyHistory().history==b.legacyHistory().history);
    assert(a.trebleCountdown()==b.trebleCountdown()&&a.highcutCountdown()==b.highcutCountdown());
    for(unsigned channel=0;channel<2;++channel) {
        assert(a.dryHistory()[channel].previousTarget==b.dryHistory()[channel].previousTarget);
        assert(a.wetHistory()[channel].previousTarget==b.wetHistory()[channel].previousTarget);
        const auto x=a.trebleHistory()[channel],y=b.trebleHistory()[channel];
        assert(x.previousInput==y.previousInput&&x.previousOutput==y.previousOutput);
        const auto p=a.highcutHistory()[channel],q=b.highcutHistory()[channel];
        assert(p.input1==q.input1&&p.input2==q.input2&&p.output1==q.output1&&p.output2==q.output2);
    }
}
static std::vector<unsigned char> read(const char* name) {
    std::ifstream file(name,std::ios::binary);assert(file);
    return {std::istreambuf_iterator<char>(file),{}};
}
int main(int argc,char** argv) {
    assert(argc==1||argc==4);
    auto tables=distortion_native_fixture::waveTables();auto primary=tables.primary;
    auto common=tables.transfer;auto controls=tables.controls;
    if(argc==4) {
        const auto a=read(argv[1]),b=read(argv[2]),d=read(argv[3]);
        const auto p=c::Resources::parse(a.data(),a.size());const auto q=c::ControlResources::parse(b.data(),b.size());
        const auto r=c::CommonResources::parse(d.data(),d.size());assert(p&&q&&r);primary=*p;controls=*q;common=*r;
    }
    // Every signed24 pre-transfer value wraps into exactly the existing
    //129-word sine neighborhood; no clamping or wider table is required.
    for(std::int64_t pre=-8388608;pre<=8388607;++pre) {
        const auto shifted=c::rawWord(pre*64);
        const auto phase=std::int64_t(0x400c2)*c::unit+128*std::int64_t(shifted);
        const auto index=c::rt::detail::floorShiftI64<24>(phase)-0x40082;
        assert(index>=0&&index+1<129);
    }
    std::mt19937 random(570057);const auto word=[&](){return int(random()&0xffffff)-8388608;};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned selected:{6u}) {
        c::Graph graph;assert(graph.construct(selected));c::WaveShaperStream stream;
        assert(!stream.construct(4)&&!stream.construct(5)&&!stream.construct(7)&&stream.construct(selected));
        c::CommonLegacyState part;for(auto& row:part.history)for(auto& value:row)value=word();
        for(unsigned test=0;test<2048;++test) {
            c::GraphVisit visit;visit.mix=test%7?word():0x7fffff;visit.unity=0x7fffff;
            visit.treble=test%9<4?int(random()&0x7fffff):0;
            visit.highcut=test%13<6?int(random()&0x7fffff):0;visit.reload=test%11?128:0;
            visit.rate=controls.firstOrder.rateWords[test%2];
            visit.legacySelector=test%17?selected:0;visit.legacy={word(),int(random()&0x7fffff)};
            visit.legacyHistory=part;visit.rectifierRateOffset=test%3?-26908:0x10e76;
            if(test%19==0)visit.mix=0x7fffef;if(test%23==0)visit.mix=0x7ffff0;
            std::array<std::array<int,64>,2> input{};
            for(auto& row:input)for(auto& sample:row)sample=test%29?word():0;
            auto expected=input;assert(graph.processOriginal(primary,controls,visit,expected,&common));
            auto invalid=visit;invalid.unity=0x800000;assert(!stream.beginOriginal(primary,common,controls,invalid));
            if(visit.legacySelector==7) {
                invalid=visit;invalid.legacyHistory.reset();assert(!stream.beginOriginal(primary,common,controls,invalid));
            }
            assert(stream.beginOriginal(primary,common,controls,visit)&&!stream.beginOriginal(primary,common,controls,visit));auto copy=stream;
            for(unsigned i=0;i<64;++i) {
                assert(stream.active()&&stream.index()==i);
                assert(!stream.step({input[0][i],0x800000})&&stream.index()==i);
                const auto actual=stream.step({input[0][i],input[1][i]});
                assert(actual&&actual==copy.step({input[0][i],input[1][i]}));
                assert((*actual)[0]==expected[0][i]&&(*actual)[1]==expected[1][i]);
                if(i==19){auto middle=stream;stream=middle;}
            }
            assert(!stream.active()&&!stream.step({0,0}));histories(stream,graph);histories(copy,graph);
            part=graph.legacyHistory();
        }
        assert(stream.construct(selected));c::Graph fresh;assert(fresh.construct(selected));histories(stream,fresh);
    }
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    std::cout<<"PASS Wave Shaper sample stream6:2048 retained vectors,262144 exact output words and histories, explicit PART controls, copy/reset/retry and zero allocations; "
             <<(argc==1?"synthetic contract resources":"explicit original resources")<<'\n';
}
