#include "virion/ti2_distortion_legacy_rate_stream.hpp"
#include "virion/ti2_distortion_legacy_part.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
namespace r=virion::ti2::distortion_rate_word;
namespace c=virion::ti2::distortion_classic_word;
template<class A,class B>static void histories(const A& a,const B& b) {
    assert(bool(a.legacyHistory())==bool(b.legacyHistory()));
    if(a.legacyHistory())assert(a.legacyHistory()->history==b.legacyHistory()->history);
    for(unsigned channel=0;channel<2;++channel) {
        assert(a.dryHistory()[channel].previousTarget==b.dryHistory()[channel].previousTarget);
        assert(a.wetHistory()[channel].previousTarget==b.wetHistory()[channel].previousTarget);
    }
}
int main(int argc,char** argv) {
    assert(argc==1||argc==2);r::Resources resources;
    resources.oldBit.fill(0x100000);resources.oldRate.fill(0x200000);
    resources.firstOrder.fill(0x100000);
    if(argc==2) {
        std::ifstream file(argv[1],std::ios::binary);assert(file);
        std::vector<unsigned char> bytes{std::istreambuf_iterator<char>(file),{}};
        const auto parsed=r::Resources::parse(bytes.data(),bytes.size());assert(parsed);resources=*parsed;
    }
    const auto controls=distortion_native_fixture::controls();c::Resources unused;
    std::mt19937 random(220008);const auto word=[&](){return int(random()&0xffffff)-8388608;};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    c::LegacyPart receiver;
    for(unsigned raw=0;raw<128;++raw) {
        assert(receiver.drive(int(raw*65536)));
        assert(receiver.controls().y34==0x400000+int(raw*32768));
    }
    assert(!receiver.drive(-1)&&!receiver.drive(0x800000));
    c::CommonLegacyState authored;authored.history={{{{1,2}},{{3,4}}}};
    assert(receiver.select(9)&&receiver.publish(authored));
    assert(receiver.select(9)&&receiver.history().history==authored.history);
    assert(receiver.select(18)&&receiver.selected()==9&&receiver.history().history==authored.history);
    assert(receiver.select(10)&&receiver.history().history==c::CommonLegacyState{}.history);
    assert(receiver.controls().x34==0x200000&&!receiver.select(26));
    authored.history[1][1]=0x800000;assert(!receiver.publish(authored));
    for(unsigned selected=8;selected<=11;++selected) {
        r::Graph graph;assert(graph.construct(selected));r::LegacyStream stream;
        assert(!stream.construct(7)&&!stream.construct(12)&&stream.construct(selected));
        c::CommonLegacyState part;
        for(auto& row:part.history)for(auto& value:row)value=word();
        for(unsigned test=0;test<1024;++test) {
            r::GraphVisit visit;visit.mix=test%7?word():0x7fffff;visit.unity=0x7fffff;
            visit.legacySelector=test%11?8+test%4:0;
            visit.legacy={word(),int(random()&0x7fffff)};
            visit.legacyRateScale=test%2?0x3e8000:0x4406f7;
            visit.legacyRateOffset=test%3?0:0x10e76;
            visit.actualLegacyHistory=part;
            if(test%17==0)visit.mix=0x7fffef;if(test%19==0)visit.mix=0x7ffff0;
            std::array<std::array<int,64>,2> input{};
            for(auto& row:input)for(auto& sample:row)sample=test%23?word():0;
            auto expected=input;
            assert(graph.process(resources,controls,unused,nullptr,visit,expected));
            auto invalid=visit;invalid.unity=0x800000;assert(!stream.begin(resources,invalid));
            if(visit.legacySelector>=9) {
                invalid=visit;invalid.actualLegacyHistory.reset();assert(!stream.begin(resources,invalid));
            }
            assert(stream.begin(resources,visit)&&!stream.begin(resources,visit));auto copy=stream;
            for(unsigned i=0;i<64;++i) {
                assert(stream.active()&&stream.index()==i);
                assert(!stream.step({input[0][i],0x800000})&&stream.index()==i);
                const auto actual=stream.step({input[0][i],input[1][i]});
                assert(actual&&actual==copy.step({input[0][i],input[1][i]}));
                assert((*actual)[0]==expected[0][i]&&(*actual)[1]==expected[1][i]);
                if(i==27){auto middle=stream;stream=middle;}
            }
            assert(!stream.active()&&stream.index()==64&&!stream.step({0,0}));
            histories(stream,graph);histories(copy,graph);part=*graph.legacyHistory();
        }
        assert(stream.construct(selected));r::Graph fresh;assert(fresh.construct(selected));histories(stream,fresh);
        r::GraphVisit visit;visit.mix=0x400000;visit.unity=0x7fffff;
        visit.legacySelector=8;visit.legacy={0x200000,0x600000};
        auto saved=stream;
        auto invalid=resources;invalid.oldBit.fill(0);assert(!stream.begin(invalid,visit));histories(stream,saved);
        assert(stream.begin(resources,visit)&&saved.begin(resources,visit));
        for(unsigned i=0;i<64;++i)assert(stream.step({12345,-67890})==saved.step({12345,-67890}));
        histories(stream,saved);assert(!stream.legacyHistory());
    }
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    std::cout<<"PASS legacy reducer/filter stream8..11:4096 retained vectors,524288 exact output words, explicit shared PART histories, original wide phase boundary, copy/reset/retry and zero allocations; "
             <<(argc==1?"synthetic contract resources":"explicit original resources")<<'\n';
}
