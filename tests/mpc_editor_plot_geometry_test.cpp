#include "../mpc/Virion/src/EditorPlotGeometry.hpp"

#include <array>
#include <cassert>
#include <iostream>
#include <limits>
#include <sstream>
#include <vector>

namespace {
using namespace virion_editor_plot;

template<std::size_t Count> std::vector<Point> unpack(const std::array<uint64_t,Count>& chunks) {
    std::vector<Point> curve;
    bool endSeen=false;
    for(auto token:chunks) {
        std::string text="unwritten";
        assert(format(token,text));
        assert(text.size()<=31);
        if(!token) {
            assert(text.empty());
            endSeen=true;
            continue;
        }
        assert(!endSeen);
        std::istringstream input(text);
        Point first{},second{},third{};
        char line=0;
        assert(input>>first.x>>first.y>>line>>second.x>>second.y);
        assert(line=='l');
        if(curve.empty())curve.push_back(first);
        else assert(curve.back()==first);
        assert(!(first==second));
        curve.push_back(second);
        if(token&thirdPoint) {
            assert(input>>third.x>>third.y);
            assert(!(second==third));
            curve.push_back(third);
        }
        input>>std::ws;
        assert(input.eof());
    }
    return curve;
}

void checkFilterError(const std::array<Point,maxVertices>& points,const std::vector<Point>& curve) {
    assert(curve.front()==points.front() && curve.back()==points.back());
    std::size_t segment=0;
    for(const auto point:points) {
        while(point.x>curve[segment+1].x)++segment;
        const auto first=curve[segment],last=curve[segment+1];
        const int width=last.x-first.x,rise=last.y-first.y;
        assert(width>0 && point.x>=first.x);
        const int error=std::abs((point.y-first.y)*width-(point.x-first.x)*rise);
        assert(error<=coordinateScale*width);
    }
}
}

int main() {
    using namespace virion_editor_plot;
    std::array<uint64_t,oscillatorChunks> scope{};
    std::array<uint64_t,filterChunks> filter{};

    // A full two-interval stroke fits even when all six coordinates need four
    // digits. The same transport also supports a final single interval.
    const std::array<Point,3> large{{{2045,1023},{2046,1022},{2047,1021}}};
    assert(build(large.data(),large.size(),0,scope.data(),scope.size()));
    assert(unpack(scope)==std::vector<Point>(large.begin(),large.end()));
    std::string text;
    assert(format(scope[0],text) && text=="2045 1023 l 2046 1022 2047 1021" && text.size()==31);
    assert(build(large.data(),2,0,scope.data(),scope.size()));
    assert(unpack(scope)==std::vector<Point>(large.begin(),large.begin()+2));
    assert(!format(thirdPoint,text) && text.empty());

    // The oscillator path retains the original 96 intervals and vertical
    // discontinuities. Repeated points do not create zero-length strokes.
    std::array<Point,97> waveform{};
    for(std::size_t i=0;i<waveform.size();++i)
        waveform[i]={int(i/2)*12,int(i%2)*390};
    assert(build(waveform.data(),waveform.size(),0,scope.data(),scope.size()));
    assert(unpack(scope)==std::vector<Point>(waveform.begin(),waveform.end()));
    assert(!build(waveform.data(),waveform.size(),0,scope.data(),scope.size()-1));
    assert(std::all_of(scope.begin(),scope.end()-1,[](uint64_t value){return value==0;}));
    const std::array<Point,4> duplicates{{{0,0},{0,0},{0,1},{4,1}}};
    assert(build(duplicates.data(),duplicates.size(),0,scope.data(),scope.size()));
    assert(unpack(scope)==std::vector<Point>(duplicates.begin()+1,duplicates.end()));
    assert(!build(duplicates.data(),duplicates.size(),1,scope.data(),scope.size()));

    // A notch or resonance peak one full bin wide must survive adaptive
    // reduction. Test the rounded sample grid at every input X.
    std::array<Point,maxVertices> samples{};
    for(std::size_t i=0;i<samples.size();++i)
        samples[i]={int(i)*3,(i<101?7:i<193?7+int(i-101)*2:191)};
    samples[137].y=388;
    samples[184].y=0;
    assert(build(samples.data(),samples.size(),1,filter.data(),filter.size()));
    const auto adaptive=unpack(filter);
    checkFilterError(samples,adaptive);
    assert(std::find(adaptive.begin(),adaptive.end(),samples[137])!=adaptive.end());
    assert(std::find(adaptive.begin(),adaptive.end(),samples[184])!=adaptive.end());
    assert(adaptive.size()<20);

    // Exactly 32 segments fit. A curve requiring one more reports overflow
    // without leaving a misleading partial plot.
    for(std::size_t i=0;i<samples.size();++i)
        samples[i]={int(i)*3,int(i%2)*390};
    assert(build(samples.data(),33,1,filter.data(),filter.size()));
    assert(unpack(filter).size()==33);
    assert(!build(samples.data(),34,1,filter.data(),filter.size()));
    assert(unpack(filter).empty());
    const std::array<Point,2> outside{{{0,0},{2048,0}}},descending{{{3,4},{2,8}}};
    assert(!build(outside.data(),outside.size(),0,filter.data(),filter.size()));
    assert(!build(descending.data(),descending.size(),0,filter.data(),filter.size()));
    assert(!build(large.data(),large.size(),std::numeric_limits<double>::quiet_NaN(),filter.data(),filter.size()));
    assert(build(nullptr,0,0,filter.data(),filter.size()));
    assert(unpack(filter).empty());
    std::cout<<"PASS: 31-byte editor strokes, exact oscillator points, filter error bound and full rollback on overflow\n";
}
