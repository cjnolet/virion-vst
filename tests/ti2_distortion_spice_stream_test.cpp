#include "virion/ti2_distortion_spice_stream.hpp"
#include "ti2_distortion_native_fixture.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
namespace s=virion::ti2::distortion_spice_word;
namespace c=virion::ti2::distortion_classic_word;
static std::vector<unsigned char> read(const char* path) {
    std::ifstream file(path,std::ios::binary);assert(file);return {(std::istreambuf_iterator<char>(file)),{}};
}
static void histories(const s::Stream& stream,const s::Graph& graph) {
    assert(stream.highcutCountdown()==graph.highcutCountdown());
    for(unsigned ch=0;ch<2;++ch) {
        assert(stream.dryHistory()[ch].previousTarget==graph.dryHistory()[ch].previousTarget);
        assert(stream.wetHistory()[ch].previousTarget==graph.wetHistory()[ch].previousTarget);
        for(unsigned stage=0;stage<6;++stage) {
            const auto a=stream.history()[stage][ch],b=graph.inner().history()[stage][ch];
            assert(a.previousInput==b.previousInput&&a.previousOutput==b.previousOutput);
        }
        const auto compare=[](const auto& a,const auto& b) {
            assert(a.input1==b.input1&&a.input2==b.input2&&a.output1==b.output1&&a.output2==b.output2);
        };
        compare(stream.bandHistory()[ch],graph.inner().bandHistory()[ch]);
        compare(stream.highcutHistory()[ch],graph.highcutHistory()[ch]);
    }
}
int main(int argc,char** argv) {
    assert(argc==1||argc==3);auto controls=distortion_native_fixture::controls();
    s::Resources resource;resource.known.fill(1);resource.words.fill(32);
    resource.words[0x55860-s::Resources::base]=0x5581f;
    resource.words[0x55861-s::Resources::base]=64;
    resource.words[0x55862-s::Resources::base]=0x120000;
    resource.wideRecord={0x5c0d8,1,0x60000};
    if(argc==3) {
        const auto a=read(argv[1]),b=read(argv[2]);
        const auto parsed=s::Resources::parse(a.data(),a.size());
        const auto ct=c::ControlResources::parse(b.data(),b.size());assert(parsed&&ct);resource=*parsed;controls=*ct;
    }
    std::mt19937 random(202525);const auto word=[&](){return int(random()&0xffffff)-8388608;};
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned selector=20;selector<=25;++selector) {
        s::Graph graph;assert(graph.construct(selector));s::Stream stream;
        assert(!stream.active()&&!stream.construct(19)&&!stream.construct(26)&&stream.construct(selector));
        for(unsigned vector=0;vector<512;++vector) {
            s::Visit visit;visit.source={int(random()&0x7fffff),int(random()&0x7fffff),0x7fffff,
                controls.firstOrder.rateWords[(vector/2)%2],1,0x164000,0x7fffff};
            visit.mix=vector%7?word():0x7fffff;visit.highcut=vector%11<3?int(random()&0x7fffff):0;
            visit.reload=vector%13?128:0;
            if(vector%17==0)visit.mix=0x7fffef;if(vector%19==0)visit.mix=0x7ffff0;
            s::Audio input{};for(auto& row:input)for(auto& sample:row)sample=vector%23?word():0;
            auto expected=input;assert(graph.processOriginal(resource,controls,visit,expected));
            auto invalid=visit;invalid.highcut=0x800000;assert(!stream.beginOriginal(resource,controls,invalid));
            assert(stream.beginOriginal(resource,controls,visit)&&!stream.beginOriginal(resource,controls,visit));
            auto copy=stream;
            for(unsigned i=0;i<64;++i) {
                assert(stream.active()&&stream.index()==i&&!stream.step(resource,{0x800000,0}));
                const auto a=stream.step(resource,{input[0][i],input[1][i]});
                const auto b=copy.step(resource,{input[0][i],input[1][i]});
                assert(a&&a==b&&(*a)[0]==expected[0][i]&&(*a)[1]==expected[1][i]);
                if(i==17){auto middle=stream;stream=middle;}
            }
            assert(!stream.active()&&stream.index()==64&&!stream.step(resource,{0,0}));histories(stream,graph);histories(copy,graph);
        }
        assert(stream.construct(selector));s::Graph fresh;assert(fresh.construct(selector));histories(stream,fresh);
        s::Visit visit;visit.source={0x400000,0x400000,0x7fffff,controls.firstOrder.rateWords[1],1,0x164000,0x7fffff};visit.mix=0x300000;
        const auto p=s::produce(resource,controls,selector,visit.source);
        const auto hc=c::highcutCoefficients(controls,0,visit.source.unity,visit.source.rate);assert(p&&hc);
        auto invalid=*p;invalid.band.f2=0x800000;assert(!stream.begin(resource,visit,invalid,*hc));
        assert(stream.begin(resource,visit,*p,*hc));auto before=stream;
        auto invalidResource=resource;invalidResource.known[0]=2;
        assert(!stream.step(invalidResource,{12345,-67890})&&stream.index()==0);
        for(unsigned i=0;i<64;++i)assert(stream.step(resource,{12345,-67890})==before.step(resource,{12345,-67890}));
    }
    allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
    std::cout<<"PASS spice20..25 sample stream: 3072 retained vectors,393216 exact output words, all filter/band/gain/countdown histories, copy/reset/retry and zero allocations; "
             <<(argc==1?"synthetic contract resources":"explicit original resources")<<'\n';
}
