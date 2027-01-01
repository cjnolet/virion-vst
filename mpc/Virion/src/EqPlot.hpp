#pragma once

#include "EditorPlotGeometry.hpp"
#include "EqResponse.hpp"

namespace virion_visual {

// Stay within the MPC's 31-character Path display field by using local
// coordinates. Adjacent tiles share their endpoint sample.
inline constexpr int eqTileWidth=128,eqPlotHeight=218;
inline constexpr std::size_t eqTileCount=9,eqSegmentsPerTile=10;
inline constexpr std::size_t eqPathCount=eqTileCount*eqSegmentsPerTile;
using EqualizerPath=std::array<uint64_t,eqPathCount>;

class EqualizerPlot {
    using Point=virion_editor_plot::Point;
    static constexpr std::size_t scale=virion_editor_plot::coordinateScale;
    static constexpr std::size_t steps=eqTileWidth*scale;
    static_assert(steps+1<=virion_editor_plot::maxVertices);
    std::array<std::complex<double>,eqTileCount*steps+1> delays_{};
    double rate_=0.;

public:
    EqualizerPath response(const EqualizerBands& bands,double rate) {
        if(rate_!=rate) {
            for(std::size_t i=0;i<delays_.size();++i)
                delays_[i]=equalizerDelay(equalizerFrequencyAt(double(i)/double(delays_.size()-1)),rate);
            rate_=rate;
        }
        EqualizerPath result{};
        for(std::size_t tile=0;tile<eqTileCount;++tile) {
            std::array<Point,steps+1> points{};
            for(std::size_t x=0;x<=steps;++x) {
                const auto level=equalizerLevel(bands,delays_[tile*steps+x]);
                points[x]={int(x),int(std::lround((1.-level)*scale*(eqPlotHeight-1)))};
            }
            std::array<uint64_t,eqSegmentsPerTile/2> pairs{};
            // Spend the points where the real response bends most. Relax the
            // error only when an unusually steep tile fills its segment slots.
            for(double error=.4;error<=2*eqPlotHeight;error*=1.5)
                if(virion_editor_plot::build(points.data(),points.size(),error,pairs.data(),pairs.size()))break;
            auto slot=tile*eqSegmentsPerTile;
            const auto emit=[&](Point start,Point end) {
                using virion_editor_plot::packPoint;
                using virion_editor_plot::pointBits;
                result[slot++]=packPoint(start)|(packPoint(end)<<pointBits);
            };
            for(const auto pair:pairs) {
                if(!pair)break;
                using virion_editor_plot::readPoint;
                emit(readPoint(pair,0),readPoint(pair,1));
                if(pair&virion_editor_plot::thirdPoint)emit(readPoint(pair,1),readPoint(pair,2));
            }
        }
        return result;
    }
};

inline bool formatEqualizerPath(uint64_t token,std::string& result) {
    result.clear();
    if(!token)return true;
    const auto start=virion_editor_plot::readPoint(token,0);
    const auto end=virion_editor_plot::readPoint(token,1);
    auto edge=end;
    constexpr int width=4;
    constexpr int bottom=virion_editor_plot::coordinateScale*(eqPlotHeight-1);
    if(end.x-start.x>=std::abs(end.y-start.y))
        edge.y+=end.y<=bottom-width?width:-width;
    else
        edge.x+=end.x>=width?-width:width;
    // Native closed Paths render the filled area. Keep one edge exactly on
    // the calculated response and use the other to give it visible width.
    char text[32];
    const int size=std::snprintf(text,sizeof(text),"m %d %d l %d %d %d %d z",
                                 start.x,start.y,end.x,end.y,edge.x,edge.y);
    if(size<=0 || std::size_t(size)>=sizeof(text))return false;
    result.assign(text,std::size_t(size));
    return true;
}

} // namespace virion_visual
