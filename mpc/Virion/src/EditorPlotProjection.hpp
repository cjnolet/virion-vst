#pragma once
#include "EditorPlotGeometry.hpp"
#include "NativeGraph.hpp"

// Pixel layouts for the compact editor profile. MAIN keeps its scalar graphs.
namespace virion_editor_plot {

constexpr int oscillatorWidth=580,oscillatorHeight=204,waveStep=6;
constexpr int filterWidth=434,filterHeight=112;
constexpr size_t filterBankCount=2;
constexpr size_t firstFilterChunk=oscillatorChunks;
constexpr size_t filterBankSelector=firstFilterChunk+filterBankCount*filterChunks;
static_assert(filterBankSelector<virion_native_graph::tableFocusDepth);

inline int editorY(float level,int height) {
    const float scaled=float(height-1)*std::clamp(level,0.f,1.f);
    return coordinateScale*(height-1-int(std::ceil(scaled)))+coordinateScale/2;
}

inline int filterX(int point) {
    constexpr int dense=virion_native_graph::nativeFilterDenseStart;
    constexpr std::array<int,6> steps{{0,1,2,3,5,7}};
    if(point<dense)return point*3/2;
    const int offset=point-dense;
    return dense*3/2+(offset/6)*9+steps[size_t(offset%6)];
}

inline bool filter(const float* source,std::array<uint64_t,filterChunks>& chunks) {
    constexpr auto& samples=virion_native_graph::nativeFilterPoints;
    std::array<Point,samples.size()> points{};
    for(size_t i=0;i<samples.size();++i)
        points[i]={coordinateScale*filterX(samples[i]),editorY(source[samples[i]],filterHeight)};
    return build(points.data(),points.size(),1.0,chunks.data(),chunks.size());
}

inline bool waveform(const float* source,std::array<uint64_t,oscillatorChunks>& chunks) {
    constexpr int intervals=96;
    constexpr int inset=(oscillatorWidth-waveStep*intervals)/2;
    std::array<Point,intervals+1> points{};
    for(int i=0;i<=intervals;++i)
        points[size_t(i)]={coordinateScale*(inset+waveStep*i),editorY(source[i],oscillatorHeight)};
    return build(points.data(),points.size(),0.,chunks.data(),chunks.size());
}

// Round ties to even, like the native skin's reference-path projector.
inline int roundQuarter(int numerator) {
    const int whole=numerator/4,remainder=numerator%4;
    return whole+int(remainder>2 || (remainder==2 && whole%2));
}

inline bool table(const float* samples,float focus,std::array<uint64_t,oscillatorChunks>& chunks) {
    constexpr int focusIntervals=kNativeTableFocusLayouts-1;
    constexpr int periodIntervals=(kNativeTablePoints-1)/2;
    constexpr int inset=(oscillatorWidth-(1+2*(kNativeTablePoints-1)*12))/2;
    static_assert(focusIntervals==8 && periodIntervals==12);
    const int depth=std::clamp(int(std::lround(focus*focusIntervals)),0,focusIntervals);
    const int average=72+3*depth;
    const int firstStep=roundQuarter(average);
    const int secondStep=roundQuarter(2*average)-firstStep;
    const int periodLength=6*(firstStep+secondStep);
    const int left=inset+112-14*depth;
    std::array<Point,2*(periodIntervals+1)> points{};
    for(int period=0;period<2;++period)for(int i=0;i<=periodIntervals;++i) {
        const int x=left+period*periodLength+std::min(i,6)*firstStep+std::max(0,i-6)*secondStep;
        points[size_t(period*(periodIntervals+1)+i)]={coordinateScale*x,editorY(samples[2*i],oscillatorHeight)};
    }
    return build(points.data(),points.size(),0.,chunks.data(),chunks.size());
}

}
