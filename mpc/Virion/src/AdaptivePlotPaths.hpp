#pragma once
#include "EditorPlotProjection.hpp"

namespace virion_adaptive_plot {
using virion_editor_plot::Point;
constexpr int mainFilterChunks=8,detailFilterChunks=16,tableChunks=(kNativeTablePoints-1)/2;
constexpr int filterStride=mainFilterChunks+detailFilterChunks;
constexpr int filterCarriers=2*filterStride;
constexpr int lfoChoices=68;
constexpr int tableCarriers=2*tableChunks;
constexpr int tableOffset=2*filterCarriers;
constexpr int carrierCount=tableOffset+2*tableCarriers;
inline constexpr auto addresses=[] {
    std::array<int16_t,kParamCount> result{};
    for(auto& entry:result)entry=-1;
    for(int channel=0;channel<2;++channel) {
        for(int i=0;i<filterCarriers;++i)
            result[size_t(virion_native_graph::parameter(3+channel,
                virion_native_graph::nativeFilterPoints[size_t(i)]))]=int16_t(channel*filterCarriers+i);
        for(int i=0;i<tableCarriers;++i)
            result[size_t(kNativeTableParameters[size_t(channel)][virion_native_graph::tableActiveStart+i])]=
                int16_t(tableOffset+channel*tableCarriers+i);
    }
    return result;
}();
constexpr unsigned bits=20;
constexpr uint64_t tagShift=3*bits;
enum class Kind : uint64_t { line=1, polyline, quadratic };

// One output command per existing readonly visual carrier. The payload
// stays atomic and its formatted VST value fits the 32-byte display buffer.
inline uint64_t pack(Kind kind,Point a,Point b,Point c={}) {
    const auto point=[](Point p){return (uint64_t(p.x)<<9)|uint64_t(p.y);};
    return (uint64_t(kind)<<tagShift)|point(a)|(point(b)<<bits)|(point(c)<<(2*bits));
}
inline Point pointAt(uint64_t value,unsigned position) {
    value>>=position*bits;
    return {int((value>>9)&2047),int(value&511)};
}
inline Kind kindOf(uint64_t value) {return Kind(value>>tagShift);}
inline int write(uint64_t value,char (&text)[32]) {
    const auto a=pointAt(value,0),b=pointAt(value,1),c=pointAt(value,2);
    switch(kindOf(value)) {
        case Kind::line:return std::snprintf(text,sizeof(text),"m %d %d l %d %d",a.x,a.y,b.x,b.y);
        case Kind::polyline:return std::snprintf(text,sizeof(text),"m %d %d l %d %d %d %d",a.x,a.y,b.x,b.y,c.x,c.y);
        case Kind::quadratic:return std::snprintf(text,sizeof(text),"m %d %d q %d %d %d %d",a.x,a.y,b.x,b.y,c.x,c.y);
        default:return 0;
    }
}
inline bool format(uint64_t value,std::string& result) {
    char text[32];
    result.clear();
    const int size=write(value,text);
    if(!value)return true;
    if(size<=0 || size>=int(sizeof(text)))return false;
    result.assign(text,size_t(size));
    return true;
}

// Constrain the quantized control point against every reference knot, then
// check where the curve can deviate most between each pair of knots.
inline uint64_t quadratic(const Point* points,int first,int last,double tolerance) {
    const auto a=points[first],b=points[last];
    const int dx=b.x-a.x;
    if(dx<=0 || dx%2 || last<=first+1)return 0;
    double low=std::min(a.y,b.y),high=std::max(a.y,b.y),dot=0,norm=0;
    for(int i=first+1;i<last;++i) {
        const double t=double(points[i].x-a.x)/dx, v=1-t, w=2*t*v;
        if(w<=0)return 0;
        const double residual=points[i].y-v*v*a.y-t*t*b.y;
        low=std::max(low,(residual-tolerance)/w);
        high=std::min(high,(residual+tolerance)/w);
        if(low>high)return 0;
        dot+=w*residual;
        norm+=w*w;
    }
    const int minControl=int(std::ceil(low)),maxControl=int(std::floor(high));
    if(minControl>maxControl)return 0;
    const int control=std::clamp(int(std::lround(dot/norm)),minControl,maxControl);
    const double curve2=a.y+b.y-2*control,curve1=2*(control-a.y);
    if(curve2!=0)for(int i=first;i<last;++i) {
        const double left=double(points[i].x-a.x)/dx,right=double(points[i+1].x-a.x)/dx;
        if(right<=left)return 0;
        const double slope=(points[i+1].y-points[i].y)/(right-left);
        const double extremum=(slope-curve1)/(2*curve2);
        if(extremum>left && extremum<right &&
           std::abs(a.y+extremum*(curve1+extremum*curve2)-points[i].y-(extremum-left)*slope)>tolerance)
            return 0;
    }
    return pack(Kind::quadratic,a,{a.x+dx/2,control},b);
}

template<size_t Size>
inline size_t build(const Point* points,int count,double pixels,std::array<uint64_t,Size>& output) {
    std::array<uint64_t,virion_editor_plot::maxVertices/2+1> linear{};
    const bool hasLinear=virion_editor_plot::build(points,size_t(count),pixels,linear.data(),linear.size());
    size_t linearCount=0;
    while(linearCount<linear.size() && linear[linearCount])++linearCount;
    std::array<uint64_t,Size> fitted{};
    size_t used=0;
    for(int left=0;left+1<count && used<Size;) {
        uint64_t fit=0;
        int right=std::min(left+32,count-1);
        while(right>left+1 && !(fit=quadratic(points,left,right,pixels*2)))--right;
        if(!fit) {
            right=std::min(left+2,count-1);
            fit=right==left+1?pack(Kind::line,points[left],points[right]):
                pack(Kind::polyline,points[left],points[left+1],points[right]);
        }
        fitted[used++]=fit;
        if(right==count-1) {
            if(!hasLinear || used<=linearCount) {output=fitted;return used;}
            break;
        }
        left=right;
    }
    output.fill(0);
    if(!hasLinear || linearCount>Size)return 0;
    for(size_t i=0;i<linearCount;++i) {
        const auto value=linear[i];
        using virion_editor_plot::readPoint;
        output[i]=value&virion_editor_plot::thirdPoint?
            pack(Kind::polyline,readPoint(value,0),readPoint(value,1),readPoint(value,2)):
            pack(Kind::line,readPoint(value,0),readPoint(value,1));
    }
    return linearCount;
}

template<size_t Size>
inline void filter(const float* detail,const float* preview,bool main,std::array<uint64_t,Size>& output) {
    std::array<Point,virion_native_graph::nativeFilterPoints.size()> points{};
    int count=0;
    const auto append=[&](int bin,float sample) {
        if(!main || bin%12==0)
            points[size_t(count++)]={2*(main?bin*5/6:virion_editor_plot::filterX(bin)),
                                     virion_editor_plot::editorY(sample,main?58:112)};
    };
    if(preview) {
        const auto& bins=virion_native_graph::nativeFilterPreviewPoints;
        for(size_t i=0;i<bins.size();++i)append(bins[i],preview[i]);
    } else for(const auto bin:virion_native_graph::nativeFilterPoints)append(bin,detail[bin]);
    // Exotic shapes may need a looser fit to stay in the fixed viewport budget.
    // Relax only the display error, and keep the complete frequency domain.
    for(double pixels=1.5;pixels<=192;pixels*=2)
        if(build(points.data(),count,pixels,output))return;
}

inline void table(const float* samples,float focus,bool main,std::array<uint64_t,tableChunks>& output) {
    constexpr int intervals=(kNativeTablePoints-1)/2;
    static_assert(intervals==12);
    const int depth=std::clamp(int(std::lround(focus*8)),0,8);
    const int stride=main?48+2*depth:72+3*depth;
    const int first=virion_editor_plot::roundQuarter(stride);
    const int second=virion_editor_plot::roundQuarter(2*stride)-first;
    const int left=(main?9:14)*(8-depth);
    output.fill(0);
    for(int period=0;period<2;++period) {
        std::array<Point,intervals+1> points{};
        for(int step=0;step<=intervals;++step) {
            const int x=2*(left+period*6*(first+second)+std::min(step,6)*first+std::max(0,step-6)*second);
            points[size_t(step)]={x,virion_editor_plot::editorY(samples[2*step],main?152:204)};
        }
        std::array<uint64_t,tableChunks/2> chunks{};
        build(points.data(),int(points.size()),.5,chunks);
        std::copy(chunks.begin(),chunks.end(),output.begin()+period*chunks.size());
    }
}
}
