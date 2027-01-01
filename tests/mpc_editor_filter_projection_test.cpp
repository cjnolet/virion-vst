#include "mpc_plugin.h"
#include "../include/virion/engine.hpp"
#include "../include/virion/virus_import.hpp"
#include "../mpc/Virion/src/EditorPlotProjection.hpp"

#include <array>
#include <cassert>
#include <fstream>
#include <iostream>

namespace {
using namespace virion;
using namespace virion_editor_plot;

constexpr auto& bins=virion_native_graph::nativeFilterPoints;
constexpr auto rates=std::array{44100.,48000.,96000.};
constexpr auto resonances=std::array{0u,1u,16u,32u,48u,63u,64u,65u,80u,96u,111u,120u,126u,127u};
constexpr auto routings=std::array{FilterRouting::serial,FilterRouting::serial6,FilterRouting::parallel,FilterRouting::split};

struct Statistics {
    std::size_t cases=0,native=0,overflows=0,narrowNotches=0;
    std::array<std::size_t,filterChunks+1> histogram{};
    std::size_t maxChunks=0,maxSegments=0;
    double maxError=0;

    void print(const char* label) const {
        std::size_t total=0,percentile95=0;
        for(;percentile95<histogram.size();++percentile95) {
            total+=histogram[percentile95];
            if(total*100>=95*cases)break;
        }
        std::cout<<label<<" cases="<<cases<<" native="<<native<<" overflows="<<overflows
                 <<" p95Chunks="<<percentile95<<" maxChunks="<<maxChunks<<" maxSegments="<<maxSegments
                 <<" maxVerticalError="<<maxError<<" narrowNotches="<<narrowNotches<<'\n';
    }
};

std::array<double,virion_visual::filterPoints+1> frequencyGrid(double rate) {
    std::array<double,virion_visual::filterPoints+1> frequencies{};
    for(const auto point:bins)frequencies[std::size_t(point)]=
        virion_visual::filterResponseFrequency(point,virion_visual::filterPoints,rate);
    return frequencies;
}

void checkCurve(Statistics& stats,const Engine& engine,const Patch& patch,unsigned channel,
                double rate,const std::array<double,virion_visual::filterPoints+1>& frequencies) {
    const auto model=engine.staticFilterDisplay(engine.settledFilterDisplay(patch,rate),channel,rate);
    Filter native;
    const bool measured=engine.configureStaticFilter(native,model);
    const virion_visual::ConfiguredFilterResponse configured(native,model.mode,rate);
    std::array<float,bins.size()> samples{};
    virion_native_graph::curve(samples.data(),virion_native_graph::nativeFilterSegments,[&](int index,int) {
        const auto frequency=frequencies[std::size_t(bins[std::size_t(index)])];
        const auto magnitude=measured?configured(frequency):
            virion_visual::response(model.mode,model.cutoff,model.resonance,frequency,rate,model.cascade);
        return virion_visual::filterResponseLevel(magnitude);
    },false);
    std::array<float,virion_visual::filterPoints+1> source{};
    for(std::size_t i=0;i<bins.size();++i)source[std::size_t(bins[i])]=samples[i];
    ++stats.cases;
    stats.native+=measured;
    std::array<uint64_t,filterChunks> strokes{};
    if(!filter(source.data(),strokes)) {
        if(!stats.overflows)std::cerr<<"First overflow: rate="<<rate<<" mode="<<unsigned(model.mode)
                                     <<" cutoff="<<model.cutoff<<" Q="<<model.resonance
                                     <<" channel="<<channel<<" routing="<<unsigned(patch.filterRouting)<<'\n';
        ++stats.overflows;
        return;
    }

    // Recover the two-point/three-point paths and compare against every shown
    // bin. Both curves are linear between those bins, so the vertical bound
    // also holds between them. This compares the already-quantized display,
    // not an independently sampled ideal transfer function.
    std::array<Point,filterChunks*2+1> curve{};
    std::size_t vertices=0,used=0;
    for(const auto stroke:strokes) {
        if(!stroke)break;
        const Point start=readPoint(stroke,0);
        assert(!vertices || curve[vertices-1]==start);
        if(!vertices)curve[vertices++]=start;
        curve[vertices++]=readPoint(stroke,1);
        if(stroke&thirdPoint)curve[vertices++]=readPoint(stroke,2);
        ++used;
    }
    assert(vertices>=2 && used<=filterChunks);
    if(used>stats.maxChunks) {
        std::string encoded;
        for(const auto stroke:strokes)assert(format(stroke,encoded) && encoded.size()<=31);
    }
    ++stats.histogram[used];
    stats.maxChunks=std::max(stats.maxChunks,used);
    stats.maxSegments=std::max(stats.maxSegments,vertices-1);
    const auto pointAt=[&](std::size_t i) {
        return Point{coordinateScale*filterX(bins[i]),editorY(samples[i],filterHeight)};
    };
    assert(curve[0]==pointAt(0) && curve[vertices-1]==pointAt(bins.size()-1));
    std::size_t segment=0;
    for(std::size_t i=0;i<bins.size();++i) {
        const auto point=pointAt(i);
        while(point.x>curve[segment+1].x)++segment;
        const auto first=curve[segment],last=curve[segment+1];
        const int width=last.x-first.x,rise=last.y-first.y;
        assert(width>0 && point.x>=first.x);
        const int error=std::abs((point.y-first.y)*width-(point.x-first.x)*rise);
        assert(error<=coordinateScale*width);
        stats.maxError=std::max(stats.maxError,double(error)/(coordinateScale*width));
        if(model.mode==FilterMode::notch && i && i+1<bins.size() &&
           point.y>std::max(pointAt(i-1).y,pointAt(i+1).y)+4*coordinateScale)++stats.narrowNotches;
    }
}
}

int main(int argc,char** argv) {
    if(argc!=1 && argc!=2)return 2;
    auto engine=std::make_unique<Engine>();
    if(argc==2) {
        const auto tables=std::make_unique<ti2::FilterTables>();
        std::ifstream resource(argv[1]);
        if(!ti2::loadFilterTables(resource,*tables) || !tables->hasFullVoiceSaturation ||
           !engine->setTI2FilterTables(*tables))return 2;
    }
    Statistics portable,native,analog,linked;
    for(const double rate:rates) {
        const auto frequencies=frequencyGrid(rate);
        for(const bool authored:{false,true}) {
            if(authored && argc==1)continue;
            Patch patch;
            patch.ti2OscillatorMix=patch.tiModulation.enabled=authored;
            patch.ti2ClassicFilters=authored;
            patch.filterCutoffLink=false;
            for(const auto routing:routings) {
                if(!authored && routing!=FilterRouting::serial && routing!=FilterRouting::serial6)continue;
                patch.filterRouting=routing;
                for(unsigned mode=0;mode<=(authored?10u:6u);++mode) {
                    patch.filter1Mode=FilterMode(mode);
                    const bool ladder=analogFilterMode(patch.filter1Mode);
                    patch.filter2Mode=ladder?FilterMode::lowpass12:patch.filter1Mode;
                    if(ladder && routing!=FilterRouting::serial && routing!=FilterRouting::serial6)continue;
                    patch.filterSlopeOverrides=routing==FilterRouting::serial6?0:3;
                    for(const unsigned drive:{0u,64u,127u}) {
                        if(!ladder && drive!=0)continue;
                        patch.analogDriveRaw=uint8_t(drive);
                        if(ladder) {
                            patch.oscillatorSectionGain=double(drive)/64.;
                            const auto settled=engine->settledFilterDisplay(patch,rate);
                            assert(engine->staticFilterDisplay(settled,0,rate).drive==drive);
                        }
                        for(unsigned cutoff=0;cutoff<128;++cutoff) {
                            patch.cutoffHz=patch.cutoff2Hz=virusFilterCutoff(cutoff);
                            for(const auto resonance:resonances) {
                                patch.resonanceQ=patch.resonance2Q=.5+9.5*std::pow(resonance/127.,2);
                                auto& stats=ladder?analog:authored?native:portable;
                                checkCurve(stats,*engine,patch,0,rate,frequencies);
                                if(!ladder)checkCurve(stats,*engine,patch,1,rate,frequencies);
                            }
                        }
                    }
                }
            }
        }
        if(argc==2) {
            Patch patch;
            patch.ti2OscillatorMix=patch.tiModulation.enabled=patch.filterCutoffLink=true;
            patch.filterRouting=FilterRouting::serial;
            patch.filter1Mode=FilterMode::lowpass12;
            for(const auto mode:{FilterMode::lowpass12,FilterMode::highpass12,FilterMode::bandpass,FilterMode::notch}) {
                patch.filter2Mode=mode;
                for(const double offset:{-64.,0.,63.}) {
                    patch.filter2OffsetSemitones=offset;
                    for(unsigned cutoff=0;cutoff<128;++cutoff) {
                        patch.cutoffHz=virusFilterCutoff(cutoff);
                        for(const auto raw:{0u,64u,111u,127u}) {
                            patch.resonanceQ=patch.resonance2Q=.5+9.5*std::pow(raw/127.,2);
                            checkCurve(linked,*engine,patch,1,rate,frequencies);
                        }
                    }
                }
            }
        }
    }
    portable.print("portable");native.print("authored-ti2");analog.print("analog");linked.print("linked-ti2");
    if(portable.overflows || native.overflows || analog.overflows || linked.overflows)return 1;
    assert(portable.cases && portable.native==0);
    if(argc==2)assert(native.native && analog.native && linked.native);
    assert(portable.narrowNotches);
}
