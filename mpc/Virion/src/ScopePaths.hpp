#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <string>

// Opt-in OSC-only Path transport. MAIN keeps the existing scalar curve data.
// Coordinates use the MPC's 2x native Path cache and the current OSC viewport.
namespace virion_scope_paths {
constexpr int intervals=96,levels=512,lastCode=levels*levels-1;
constexpr int step=4,height=204,padding=4,cacheScale=2;
constexpr int tileWidth=step+2*padding;
constexpr double radius=2.0*cacheScale; // Four logical pixels, square end caps.
struct Point {int x=0,y=0;};
inline int code(float value) {
    return int(std::lround((std::isfinite(value)?std::clamp(double(value),0.0,1.0):0.0)*lastCode));
}
inline float pack(float first,float second) {
    const auto level=[](float value) {
        return int(std::lround((std::isfinite(value)?std::clamp(double(value),0.0,1.0):0.5)*(levels-1)));
    };
    return float(level(first)*levels+level(second))/lastCode;
}
inline std::array<Point,4> vertices(float packed) {
    const int encoded=code(packed);
    const auto y=[](int level) {
        // Match native size-one handle rounding, with full stroke clearance.
        const float scaled=float(height-2*padding-1)*float(level)/float(levels-1);
        return cacheScale*(padding+height-2*padding-1-int(std::ceil(scaled)))+1;
    };
    const double x0=cacheScale*padding,x1=cacheScale*(padding+step);
    const double y0=y(encoded/levels),y1=y(encoded%levels);
    const double length=std::hypot(x1-x0,y1-y0);
    const double tx=radius*(x1-x0)/length,ty=radius*(y1-y0)/length;
    const double nx=-ty,ny=tx;
    const auto point=[](double x,double value){return Point{int(std::lround(x)),int(std::lround(value))};};
    return {{point(x0-tx+nx,y0-ty+ny),point(x1+tx+nx,y1+ty+ny),
             point(x1+tx-nx,y1+ty-ny),point(x0-tx-nx,y0-ty-ny)}};
}
inline bool format(float packed,std::string& result) {
    const auto p=vertices(packed);
    char text[32];
    // JUCE's string parser starts in move mode. Omitting that first 'm '
    // keeps every token whitespace-delimited and the closed quadrilateral
    // within the SDK's 31-character display ABI, even at three-digit Y.
    const int n=std::snprintf(text,sizeof(text),"%d %d l %d %d %d %d %d %d z",
        p[0].x,p[0].y,p[1].x,p[1].y,p[2].x,p[2].y,p[3].x,p[3].y);
    if(n<=0 || size_t(n)>=sizeof(text))return false;
    result.assign(text,size_t(n));return true;
}
}
