#include "virion/ti2_distortion_common_stream.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
namespace c=virion::ti2::distortion_classic_word;
template<class A,class B> static void histories(const A& a,const B& b) {
    assert(a.innerHistory()==b.innerHistory());
    assert(a.trebleCountdown()==b.trebleCountdown());
    assert(a.highcutCountdown()==b.highcutCountdown());
    for(unsigned ch=0;ch<2;++ch) {
        assert(a.dryHistory()[ch].previousTarget==b.dryHistory()[ch].previousTarget);
        assert(a.wetHistory()[ch].previousTarget==b.wetHistory()[ch].previousTarget);
        assert(a.trebleHistory()[ch].previousInput==b.trebleHistory()[ch].previousInput);
        assert(a.trebleHistory()[ch].previousOutput==b.trebleHistory()[ch].previousOutput);
        const auto x=a.highcutHistory()[ch],y=b.highcutHistory()[ch];
        assert(x.input1==y.input1&&x.input2==y.input2&&x.output1==y.output1&&x.output2==y.output2);
    }
}
static std::vector<unsigned char> read(const char* path) {
    std::ifstream f(path,std::ios::binary);assert(f);return {(std::istreambuf_iterator<char>(f)),{}};
}
int main(int argc,char** argv) {
    assert(argc==1||argc==3);
    auto controls=distortion_native_fixture::controls();c::CommonResources resource;
    for(unsigned i=0;i<resource.folding.size();++i){resource.folding[i]=(int(i)-259)*8192;resource.foldingKnown[i]=1;}
    for(auto& r:resource.record)r={0x5c014,64,0x60000};
    if(argc==3) {
        const auto a=read(argv[1]),b=read(argv[2]);
        const auto ct=c::ControlResources::parse(a.data(),a.size());
        const auto cm=c::CommonResources::parse(b.data(),b.size());assert(ct&&cm);controls=*ct;resource=*cm;
    }
    assert(controls.valid()&&resource.valid());
    c::Resources unused;std::mt19937 rng(120017);
    const auto word=[&](){return int(rng()&0xffffff)-8388608;};
    unsigned changed=0;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned selector=12;selector<=17;++selector) {
        c::CommonStream stream;assert(!stream.active()&&!stream.beginOriginal(resource,controls,{}));
        assert(!stream.construct(11)&&!stream.construct(18)&&stream.construct(selector));
        c::Graph graph;assert(graph.construct(selector));
        for(unsigned test=0;test<2048;++test) {
            c::GraphVisit visit;visit.mix=test%7?word():0x7fffff;visit.unity=0x7fffff;
            visit.treble=test%13<4?int(rng()&0x7fffff):0;
            visit.highcut=test%11<4?int(rng()&0x7fffff):0;
            visit.commonDrive=test%17<5?int(rng()&0x7fffff):0;
            visit.reload=test%19?128:0;visit.controlOffset=0xc0000;visit.controlCoordinate=0x7fffff;
            visit.rate=controls.firstOrder.rateWords[(test/2)%2];
            if(test%23==0)visit.mix=0x7fffef;if(test%29==0)visit.mix=0x7ffff0;
            if(test%31==0)visit.reload=-visit.treble;
            std::array<std::array<int,64>,2> input{};
            for(auto& row:input)for(auto& v:row)v=test%37?word():0;
            auto expected=input;assert(graph.processOriginal(unused,controls,visit,expected,&resource));
            // A rejected begin must leave a retry identical, including when a
            // late coefficient check fails after dry/gate histories changed.
            auto bad=visit;bad.highcut=0x800000;
            assert(!stream.beginOriginal(resource,controls,bad));
            assert(stream.beginOriginal(resource,controls,visit));
            assert(!stream.beginOriginal(resource,controls,visit));
            auto copy=stream;
            for(unsigned i=0;i<64;++i) {
                assert(stream.index()==i&&stream.active());
                assert(!stream.step(resource,{0x800000,0}));
                assert(stream.index()==i);
                const auto a=stream.step(resource,{input[0][i],input[1][i]});
                const auto b=copy.step(resource,{input[0][i],input[1][i]});
                assert(a&&b&&*a==*b&&(*a)[0]==expected[0][i]&&(*a)[1]==expected[1][i]);
                if((*a)[0]!=input[0][i]||(*a)[1]!=input[1][i])++changed;
                if(i==31) {auto middle=stream;stream=middle;}
            }
            assert(!stream.active()&&stream.index()==64&&!stream.step(resource,{0,0}));
            histories(stream,graph);histories(copy,graph);
        }
        assert(stream.construct(selector));c::Graph fresh;assert(fresh.construct(selector));histories(stream,fresh);
    }
    // A missing folding cell fails after the dry/treble work. Both channels
    // and the sample cursor must still retry identically once it is restored.
    c::CommonStream stream;assert(stream.construct(15));c::GraphVisit v;
    v.mix=0x300000;v.unity=0x7fffff;v.commonDrive=1;v.reload=128;
    v.commonCoefficients=c::CommonControls{0,0x400000};
    auto missing=resource;missing.foldingKnown.fill(0);missing.folding.fill(0);
    assert(stream.begin(resource,v));auto before=stream;
    assert(!stream.step(missing,{12345,-67890})&&stream.index()==0);
    assert(stream.step(resource,{12345,-67890})==before.step(resource,{12345,-67890}));
    histories(stream,before);
    // Left succeeds, then right addresses the preceding missing table cell.
    // In particular left's dry/wet gain cursors must not advance on failure.
    assert(stream.construct(15));v.commonCoefficients=c::CommonControls{32768,0x400000};
    assert(stream.begin(resource,v));before=stream;
    auto partial=resource;partial.foldingKnown[191]=0;partial.folding[191]=0;
    assert(c::commonTransfer(partial,15,*v.commonCoefficients,0));
    assert(!c::commonTransfer(partial,15,*v.commonCoefficients,0x7fffff));
    assert(!stream.step(partial,{0,0x7fffff})&&stream.index()==0);
    histories(stream,before);
    for(unsigned i=0;i<64;++i)
        assert(stream.step(resource,{0,0x7fffff})==before.step(resource,{0,0x7fffff}));
    // A failure after gain/gate preparation is likewise transactional.
    auto late=v;late.highcut=1;late.highcutCoefficients.reset();
    assert(!stream.begin(resource,late));histories(stream,before);
    assert(stream.begin(resource,v)&&before.begin(resource,v));
    for(unsigned i=0;i<64;++i)
        assert(stream.step(resource,{102030,-400500})==before.step(resource,{102030,-400500}));
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&changed>10000);
    std::cout<<"PASS common stream selectors12..17: 12288 retained vectors, 1572864 exact output words, exact histories, copy/reset/retry and zero allocations; "
             <<(argc==1?"synthetic contract resources":"explicit original resources")<<'\n';
}
