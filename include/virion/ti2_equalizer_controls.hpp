#pragma once
#include <algorithm>
#include <array>
#include <cmath>

namespace virion::ti2 {
// TI Mid EQ control-domain approximation calibrated with authored tones.
// Stored native fields remain their existing carriers; conversion belongs at
// the imported-TI coefficient boundary, including continuously modulated gain.
// This is not recovered firmware arithmetic or complete EQ-chain equivalence.
struct MidEqualizerControls {double frequencyHz=1000,q=.707;};

// An independently measured first-order shelf model. These are effective
// bilinear pole frequencies from +4dB authored controls, not firmware tables.
// Persisted low/high frequency and gain carriers retain their existing units.
inline double shelfEqualizerPole(double frequencyCarrier,double gainDb,double rate,bool high) {
    constexpr std::array<double,11> highRaw{{0,16,32,48,64,80,96,112,120,124,127}};
    constexpr std::array<double,9> lowCarrier{{32,45,63,89,124,174,244,341,458}};
    constexpr std::array<double,11> high48{{
        1686.5560888149412,2389.2769763032911,3371.4810031600873,4775.2506525432864,
        6740.7707170731064,9551.8219368909831,13501.218563022636,19233.788758651706,
        21854.046652953024,22912.703144605184,23242.020983706581}};
    constexpr std::array<double,11> high44{{
        1690.8098008820402,2378.8434863871012,3378.9753758081411,4757.2017426243874,
        6756.7361974334453,9513.8249913990221,13569.38808353569,19001.273581124777,
        21050.458955809154,21607.342533048926,21607.342533048926}};
    constexpr std::array<double,9> low48{{
        26.314840147728095,37.334911570960998,52.713872585683532,74.791053862174209,
        105.60798392368721,149.76804106066041,211.2635722578178,299.32049400071367,
        412.25756741744726}};
    constexpr std::array<double,9> low44{{
        26.4628613181677,37.179517731431631,52.859048368189114,74.204864350623069,
        105.50600933133447,148.31444917756264,211.20310863389182,297.10389577840482,
        413.78309088716207}};
    double center=0;
    if(high) {
        const auto raw=std::clamp(std::log(frequencyCarrier/1000.)*(127./std::log(20.)),0.,127.);
        const auto& values=rate==44100.?high44:high48;
        unsigned i=0;while(i+2<values.size() && raw>highRaw[i+1])++i;
        const double fraction=(raw-highRaw[i])/(highRaw[i+1]-highRaw[i]);
        center=std::exp(std::log(values[i])+fraction*std::log(values[i+1]/values[i]));
        if(gainDb<0) {
            // Original cuts shift the analog-domain pole before the digital
            // mapping. The upper boost controls already approach Nyquist;
            // retain their unbounded octave trajectory before a cut shifts it
            // back into band, rather than reusing the clipped boost pole.
            if(raw>112)center=values[7]*std::exp2((std::min(raw,126.)-112.)/32.);
            center*=std::exp2(gainDb/6.);
        }
    } else {
        const auto carrier=std::clamp(frequencyCarrier,lowCarrier.front(),lowCarrier.back());
        const auto& values=rate==44100.?low44:low48;
        unsigned i=0;while(i+2<values.size() && carrier>lowCarrier[i+1])++i;
        const double fraction=std::log(carrier/lowCarrier[i])/std::log(lowCarrier[i+1]/lowCarrier[i]);
        center=std::exp(std::log(values[i])+fraction*std::log(values[i+1]/values[i]));
        if(gainDb<0)center*=std::exp2(-gainDb/6.);
    }
    const double tangent=std::tan(3.14159265358979323846*std::min(center,rate*.4999)/rate);
    return (1-tangent)/(1+tangent);
}

inline double midEqualizerQ(double raw,double gainDb) {
    constexpr std::array<double,6> pole{{
        .37170784538627055,.5512795016948316,.6911638257441951,
        .7465940758116246,.8490884917731347,.9121985607227366
    }};
    const double coordinate=std::clamp(raw,0.,127.)*(5./128.);
    const auto index=static_cast<unsigned>(coordinate);
    const double coefficient=pole[index]+(pole[index+1]-pole[index])*(coordinate-index);
    const double qAtFourDb=.10287070174205931*(1+coefficient)/(1-coefficient);
    return qAtFourDb*std::pow(10.,(4.-gainDb)/40.);
}

// Inputs are the existing finite, sanitized native carrier values. No saved
// parameter, public bound, control ID or native-authored coefficient is changed.
// Rate corrections describe measured physical centers/Q, rather than tuning
// oscillator pitch or fitting rendered preset levels. Outside the measured
// 99..8000Hz control range the nearest correction is held, not extrapolated.
inline MidEqualizerControls midEqualizerControls(double frequencyCarrier,double qCarrier,
                                                double gainDb,double rate) {
    const double rawFrequency=frequencyCarrier>=20000.?127.:
        std::clamp(std::log2(frequencyCarrier/20.)*(127./10.),0.,127.);
    const double rawQ=std::clamp(std::log(qCarrier/.1)*(127./std::log(120.)),0.,127.);
    const double nominal=std::max(20.,1000.*std::exp2((rawFrequency-72.)/12.));
    const double x=std::clamp(nominal,99.21256574801247,8000.)/rate;
    std::array<double,3> center{{1,0,0}},width{{1,0,0}};
    if(rate==48000.) {
        center={{1.0043907796780636,.0006460799303778367,-.07042847930357164}};
        width={{.9984365894442698,.02911281987252776,.06994889341410782}};
    } else if(rate==44100.) {
        center={{1.0112019205545613,-.002370900845324634,-.07778887798853827}};
        width={{1.0016791780585133,.08844872995517443,-.23375418078796298}};
    }
    const double frequency=nominal*(center[0]+x*(center[1]+x*center[2]));
    const double q=midEqualizerQ(rawQ,gainDb)*(width[0]+x*(width[1]+x*width[2]));
    return {std::clamp(frequency,10.,rate*.4999),std::clamp(q,.1,12.)};
}
} // namespace virion::ti2
