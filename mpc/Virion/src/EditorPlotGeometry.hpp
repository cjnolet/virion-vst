#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <string>

namespace virion_editor_plot {

constexpr int coordinateScale=2;
constexpr std::size_t maxVertices=289;
constexpr std::size_t oscillatorChunks=48,filterChunks=16;
constexpr int maxX=2047,maxY=1023;

struct Point {
    int x,y;
    constexpr bool operator==(Point other) const {return x==other.x && y==other.y;}
};

// Three 21-bit points (X:11, Y:10), followed by a bit for the third point.
// A pair of distinct, nonnegative points cannot encode as the empty token 0.
constexpr unsigned pointBits=21;
constexpr uint64_t thirdPoint=uint64_t{1}<<63;

inline uint64_t packPoint(Point point) {
    return (uint64_t(point.x)<<10)|uint64_t(point.y);
}

inline Point readPoint(uint64_t token,unsigned position) {
    const auto point=token>>(pointBits*position);
    return {int((point>>10)&maxX),int(point&maxY)};
}

// Build open strokes in pairs of intervals. The optional reduction measures
// vertical error against the original rounded polyline in logical pixels.
// A zero tolerance preserves its vertices, including vertical joins. Empty
// input clears the curve. Invalid input or overflow leaves only empty chunks.
inline bool build(const Point* points,std::size_t pointCount,double verticalTolerance,
                  uint64_t* output,std::size_t capacity) {
    if(capacity && !output)return false;
    if(capacity)std::fill_n(output,capacity,uint64_t{0});
    if(!std::isfinite(verticalTolerance) || verticalTolerance<0)return false;
    if(!pointCount)return true;
    if(!points || pointCount<2 || pointCount>maxVertices || !capacity)return false;

    std::array<uint16_t,maxVertices> vertices{};
    std::size_t vertexCount=0;
    for(std::size_t i=0;i<pointCount;++i) {
        const auto point=points[i];
        if(point.x<0 || point.x>maxX || point.y<0 || point.y>maxY)return false;
        if(i && point==points[i-1])continue;
        if(i && (point.x<points[i-1].x ||
                 (verticalTolerance>0 && point.x==points[i-1].x)))return false;
        vertices[vertexCount++]=uint16_t(i);
    }
    if(vertexCount<2)return false;

    std::array<uint16_t,maxVertices> reduced{};
    if(verticalTolerance>0) {
        // Keep the farthest point in every interval that exceeds the bound.
        // Visit the left half first so endpoints are emitted in display order.
        std::array<uint16_t,maxVertices> pending{};
        std::size_t pendingCount=1,kept=1;
        pending[0]=uint16_t(vertexCount-1);
        reduced[0]=vertices[0];
        std::size_t left=0;
        while(pendingCount) {
            const std::size_t right=pending[pendingCount-1];
            const Point first=points[vertices[left]],last=points[vertices[right]];
            const int width=last.x-first.x,rise=last.y-first.y;
            int largestError=0;
            std::size_t split=left;
            for(std::size_t i=left+1;i<right;++i) {
                const Point point=points[vertices[i]];
                const int error=std::abs((point.y-first.y)*width-(point.x-first.x)*rise);
                if(error>largestError) {
                    largestError=error;
                    split=i;
                }
            }
            if(largestError>verticalTolerance*coordinateScale*width) {
                pending[pendingCount++]=uint16_t(split);
            } else {
                reduced[kept++]=vertices[right];
                left=right;
                --pendingCount;
            }
        }
        vertices=reduced;
        vertexCount=kept;
    }

    if(vertexCount/2>capacity)return false;
    for(std::size_t i=0;i+1<vertexCount;i+=2) {
        uint64_t token=packPoint(points[vertices[i]])|(packPoint(points[vertices[i+1]])<<pointBits);
        if(i+2<vertexCount)token|=thirdPoint|(packPoint(points[vertices[i+2]])<<(2*pointBits));
        output[i/2]=token;
    }
    return true;
}

inline bool format(uint64_t token,std::string& result) {
    result.clear();
    if(!token)return true;
    const Point start=readPoint(token,0),end=readPoint(token,1);
    if(start==end || start.x>end.x)return false;
    char text[32];
    int length;
    // JUCE starts in move mode. Omitting "m " makes even six four-digit
    // coordinates fit in the MPC's 31-byte parameter display text.
    if(token&thirdPoint) {
        const Point last=readPoint(token,2);
        if(end==last || end.x>last.x)return false;
        length=std::snprintf(text,sizeof(text),"%d %d l %d %d %d %d",start.x,start.y,end.x,end.y,last.x,last.y);
    } else {
        if(token>>(2*pointBits))return false;
        length=std::snprintf(text,sizeof(text),"%d %d l %d %d",start.x,start.y,end.x,end.y);
    }
    if(length<=0 || std::size_t(length)>=sizeof(text))return false;
    result.assign(text,std::size_t(length));
    return true;
}

} // namespace virion_editor_plot
