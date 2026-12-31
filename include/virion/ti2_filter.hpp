#pragma once
#include "ti2_kernels.hpp"
#include <istream>
#include <string>

namespace virion::ti2 {
enum class FilterShape { lowpass, highpass, bandpass, notch };
// Local user-extracted resources; no table contents are distributed here.
struct FilterTables {
    std::array<int32_t,288> feedback{};
    std::array<int32_t,32> frequency{};
    std::array<std::array<int32_t,9>,4> gain{};
    std::array<int32_t,17> analogResonance{};
    std::array<int32_t,18> analogWarp{};
    std::array<int32_t,65> exponential{};
    std::array<int32_t,9> balanceCurve{};
    std::array<int32_t,6> parallelProfile{}; // X/Y pairs at $B3D..$B3F
    std::array<int32_t,9> hardInputGain{},hardOutputGain{};
    std::array<int32_t,514> hardCurve{};
    std::array<int32_t,9> shaperOutputGain{};
    std::array<int32_t,130> shaperCurve{};
    std::array<int32_t,9> digitalOutputGain{};
    std::array<std::array<int32_t,9>,3> softerOutputGain{};
    std::array<std::array<int32_t,514>,3> softerCurve{};
    std::array<int32_t,9> voiceSaturationBitGain{};
    std::array<int32_t,23> voiceSaturationRate{};
    std::array<int32_t,64> voiceSaturationFilter{};
    // Rate clock and filter cutoff corrections for 48 kHz then 44.1 kHz.
    std::array<int32_t,4> voiceSaturationRateCompensation{};
    bool hasFullVoiceSaturation=false;
    bool hasParallelShaper=false, hasSerialDigital=false, hasSerialSoft=false;
    bool hasAnalog=false,hasParallelMix=false,hasHardVoiceSaturation=false;
};
inline bool loadFilterTables(std::istream& input,FilterTables& output,std::string* error=nullptr) {
    const auto fail=[&](){if(error)*error="Invalid TI2 filter resource";return false;};
    std::string magic;unsigned version=0;
    if(!(input>>magic>>version)||magic!="VirionFilterTables"||(version<1 || version>8))return fail();
    FilterTables candidate;
    const auto words=[&](auto& data) {
        for(auto& word:data){int64_t value=0;if(!(input>>value)||value< -8388608||value>8388607)return false;word=int32_t(value);}
        return true;
    };
    const auto section=[&](const std::string& expected,auto& data) {
        std::string name;
        return (input>>name) && name==expected && words(data);
    };
    if(!section("feedback",candidate.feedback)||!section("frequency",candidate.frequency))return fail();
    for(unsigned i=0;i<4;++i)if(!section("gain"+std::to_string(i),candidate.gain[i]))return fail();
    if(version>=2) {
        if(!section("analogResonance",candidate.analogResonance)||!section("analogWarp",candidate.analogWarp)||
           !section("exponential",candidate.exponential))return fail();
        candidate.hasAnalog=true;
    }
    if(version>=3) {
        if(!section("balanceCurve",candidate.balanceCurve)||!section("parallelProfile",candidate.parallelProfile))return fail();
        candidate.hasParallelMix=true;
    }
    if(version>=4) {
        if(!section("hardInputGain",candidate.hardInputGain)||!section("hardOutputGain",candidate.hardOutputGain)||
           !section("hardCurve",candidate.hardCurve))return fail();
        candidate.hasHardVoiceSaturation=true;
    }
    if(version>=5) {
        if(!section("shaperOutputGain",candidate.shaperOutputGain)||
           !section("shaperCurve",candidate.shaperCurve))return fail();
        candidate.hasParallelShaper=true;
    }
    if(version>=6) {
        if(!section("digitalOutputGain",candidate.digitalOutputGain))return fail();
        candidate.hasSerialDigital=true;
    }
    if(version>=7) {
        std::string first;
        if(!(input>>first))return fail();
        if(version==7 && first=="softOutputGain") {
            if(!words(candidate.softerOutputGain[1]) || !section("softCurve",candidate.softerCurve[1]))return fail();
            candidate.hasSerialSoft=true;
        } else {
            // The private preview used V7 with the same labeled body as V8.
            if(first!="lightOutputGain" || !words(candidate.softerOutputGain[0]) ||
               !section("lightCurve",candidate.softerCurve[0]))return fail();
            constexpr std::array<const char*,3> curves{{"light","soft","middle"}};
            for(unsigned i=1;i<curves.size();++i) {
                const std::string name=curves[i];
                if(!section(name+"OutputGain",candidate.softerOutputGain[i]) ||
                   !section(name+"Curve",candidate.softerCurve[i]))return fail();
            }
            if(!section("voiceSaturationBitGain",candidate.voiceSaturationBitGain) ||
               !section("voiceSaturationRate",candidate.voiceSaturationRate) ||
               !section("voiceSaturationFilter",candidate.voiceSaturationFilter) ||
               !section("voiceSaturationRateCompensation",candidate.voiceSaturationRateCompensation))return fail();
            candidate.hasFullVoiceSaturation=true;
        }
    }
    std::string extra;if(input>>extra||input.bad())return fail();
    output=candidate;if(error)error->clear();return true;
}
// Arithmetic shifts are expressed as floor division, including negatives.
inline int64_t filterFloor(int64_t value,int64_t divisor) {
    const auto q=value/divisor;return q-(value%divisor<0);
}
inline int32_t filterWord(int64_t accumulator) {
    return int32_t(std::clamp(dsp_lab::sign_extend(uint64_t(accumulator)>>24,40),int64_t{-8388608},int64_t{8388607}));
}
inline std::array<int64_t,2> filterCutoffPairAccumulators(
    const std::array<int32_t,64>& pairs,int32_t cutoff) noexcept {
    constexpr int64_t unit=int64_t{1}<<23;
    const int64_t coordinate=31*int64_t(std::clamp(cutoff,0,0x7fffff));
    const auto index=size_t(coordinate/unit)*2;
    const auto fraction=coordinate%unit;
    return {unit*pairs[index]+fraction*(pairs[index+2]-pairs[index]),
            unit*pairs[index+1]+fraction*(pairs[index+3]-pairs[index+1])};
}
// Classic Delay Color uses the same coefficient table as the voice filter
// inserts. Keep both fractions until after the original signed transfers.
inline std::array<int32_t,3> classicDelayColorWords(
    const std::array<int32_t,64>& pairs,unsigned raw,int32_t rateOffset) noexcept {
    const int signedRaw=int(std::min(raw,127u))-64;
    const bool highpass=signedRaw>0;
    constexpr int64_t unit=int64_t{1}<<23;
    const auto cutoff=int32_t(signedRaw*98304+rateOffset+(highpass?0:unit));
    const auto gain=filterCutoffPairAccumulators(pairs,cutoff);
    const auto b0=highpass?gain[0]:gain[1];
    return {int32_t(filterFloor(2*(gain[0]-gain[1]),unit)),
            int32_t(filterFloor(highpass?-2*b0:2*b0,unit)),
            int32_t(filterFloor(2*b0,unit))};
}
// The free, assignable LFO 2 → Filter 1 receiver truncates its waveform
// to Q13, then rounds the bipolar depth product down in raw cutoff units.
inline int32_t assignedLfo2Cutoff1Offset(double waveform,int depth) noexcept {
    const auto wave=int32_t(std::floor(std::clamp(waveform,-1.,0x7fffff/8388608.)*8192.));
    const auto depthWord=depth==63?0x7fffff:depth*0x20000;
    return int32_t(filterFloor(int64_t(wave)*depthWord,0x4000));
}
struct HardVoiceSaturationDrive { int32_t pre=0,post=0; };

// Hard and Shaper share the section drive's pre-filter curve.
inline HardVoiceSaturationDrive voiceSaturationDrive(const FilterTables& tables,
                                                      const std::array<int32_t,9>& post,unsigned raw) {
    const unsigned coordinate=std::max(64u,std::min(raw,127u))-64;
    const unsigned index=coordinate/8;
    const int64_t fraction=coordinate%8;
    const auto lookup=[&](const std::array<int32_t,9>& nodes) {
        return int32_t(filterFloor(8*int64_t(nodes[index])+fraction*(nodes[index+1]-nodes[index]),8));
    };
    return {lookup(tables.hardInputGain),lookup(post)};
}
inline HardVoiceSaturationDrive hardVoiceSaturationDrive(const FilterTables& tables,unsigned raw) {
    return voiceSaturationDrive(tables,tables.hardOutputGain,raw);
}
inline HardVoiceSaturationDrive shaperVoiceSaturationDrive(const FilterTables& tables,unsigned raw) {
    return voiceSaturationDrive(tables,tables.shaperOutputGain,raw);
}

// P:$B62–$B89, ordinary scaling mode. The centered resource maps a signed
// 24-bit filter sample to -256..255 with 15-bit interpolation followed by
// a signed Q23 output gain. Bounds also admit both signed-word endpoints.
template<size_t N>
inline int32_t voiceSaturationLookup(const std::array<int32_t,N>& curve,int64_t coordinate,
                                      int32_t postGain) noexcept {
    constexpr int64_t cells=(N-2)/2;
    constexpr int64_t divisor=0x800000/cells;
    const auto index=filterFloor(coordinate,divisor);
    const auto offset=size_t(index+cells);
    const auto fraction=coordinate-index*divisor;
    const auto a=curve[offset],b=curve[offset+1];
    const auto interpolated=filterFloor(divisor*a+fraction*(b-a),divisor);
    return filterWord(2*interpolated*postGain);
}
inline int32_t hardVoiceSaturation(const FilterTables& tables,int32_t sample,int32_t postGain) {
    return voiceSaturationLookup(tables.hardCurve,std::clamp(sample,-8388608,8388607),postGain);
}
inline int32_t shaperSaturation(const std::array<int32_t,130>& curve,int32_t sample,int32_t postGain) {
    // The left shift wraps in the signed 24-bit table coordinate.
    const auto coordinate=dsp_lab::sign_extend((uint32_t(sample)<<6)&0xffffff,24);
    return voiceSaturationLookup(curve,coordinate,postGain);
}
inline int32_t shaperVoiceSaturation(const FilterTables& tables,int32_t sample,int32_t postGain) {
    return shaperSaturation(tables.shaperCurve,sample,postGain);
}
// Digital uses the measured pre-drive twice and a separate post-drive table.
inline int32_t digitalVoiceSaturation(int32_t sample,const HardVoiceSaturationDrive& drive) {
    const auto narrowed=filterWord(128*int64_t(sample)*drive.pre);
    const auto scaled=filterWord(int64_t(narrowed)*(int64_t{1}<<28));
    return filterWord(8*int64_t(scaled)*drive.post);
}
// Helper $1BD, shared by the cutoff link, depth and balance controls.
inline int64_t expandedFilterControl(int32_t rawQ23) {
    int64_t expanded=std::clamp(rawQ23,0,0x7f0000);
    if(expanded>=0x7e0000)expanded=2*expanded-0x7e0000;
    return std::min(expanded,int64_t{0x7fffff});
}
template<std::size_t N>
inline int64_t filterControlInterpolation(const std::array<int32_t,N>& table,int64_t coordinate) {
    const unsigned index=unsigned(coordinate>>24);
    const int64_t fraction=coordinate&0xffffff;
    return int64_t(table[index])*(int64_t{1}<<24)+fraction*(table[index+1]-table[index]);
}
// Original port of helper $1BD/$1C7 and parallel profile control at $9C3-$9CE.
inline int32_t filterBalanceCoordinate(const FilterTables& tables,int32_t rawQ23) {
    return filterWord(filterControlInterpolation(tables.balanceCurve,expandedFilterControl(rawQ23)*16));
}
// Ordinary TI Serial4 crossfeed. input/first are signed24 filter words;
// coordinate is signed Q23 in [-0x800000,0x7fffff]. Negative balance adds
// the F1 output tap; positive balance introduces dry input before F2. The
// stateless transfer retains filterWord rounding/saturation and allocates
// nothing. Preserve established F2 history at the exact F1-only endpoint.
inline int32_t serialFilter2Input(int32_t input,int32_t first,int32_t coordinate) noexcept {
    constexpr int32_t unity=0x800000;
    if(coordinate==-unity)return first;
    const auto direct=std::max(coordinate,0);
    const auto through=unity-std::abs(coordinate);
    return filterWord(2*(int64_t(first)*through+int64_t(input)*direct));
}
// first/second use the Engine's linear filter-output scale, same coordinate.
inline double serialFilterOutput(double first,double second,int32_t coordinate) noexcept {
    constexpr int32_t unity=0x800000;
    if(coordinate==-unity)return first;
    return second+first*(-std::min(coordinate,0)/double(unity));
}
// Helper $1C2 uses the signed curve at $4847D. Its ordinates are exact
// signed units of 1/16, with the positive endpoint limited to a word.
inline int32_t filterSignedOffset(int32_t rawQ23) {
    constexpr int32_t unit=0x80000;
    constexpr std::array<int32_t,9> curve{{-16*unit,-8*unit,-4*unit,-unit,0,
                                         unit,4*unit,8*unit,0x7fffff}};
    return filterWord(filterControlInterpolation(curve,expandedFilterControl(rawQ23)*16));
}
inline int32_t filterDepthControl(const FilterTables& tables,int32_t rawQ23,bool positive) {
    // $1D1 addresses the positive half of the $48486 curve. The setter
    // adds one high-word unit before applying the stored polarity.
    constexpr int64_t word=int64_t{1}<<24;
    const auto depth=filterControlInterpolation(tables.balanceCurve,4*word+expandedFilterControl(rawQ23)*8)+word;
    return filterWord(positive?depth:-depth);
}
inline int32_t filterVelocityWord(unsigned velocity) {
    return int32_t(std::min(velocity,127u)*66052u);
}
inline int32_t filterDepthVelocity(const FilterTables& tables,int32_t rawDepthVelocity,int32_t velocityWord) {
    const auto coefficient=filterBalanceCoordinate(tables,rawDepthVelocity);
    return int32_t(0x7f0000-std::max(coefficient,0)+filterFloor(int64_t(coefficient)*velocityWord,8388608));
}
inline std::array<int32_t,2> parallelMixControls(const FilterTables& tables,int32_t balanceQ23) {
    const auto& p=tables.parallelProfile;
    const unsigned slope=balanceQ23<0?2:4;
    return {filterWord(int64_t(p[0])*(int64_t{1}<<24)+2*int64_t(balanceQ23)*p[slope]),
            filterWord(int64_t(p[1])*(int64_t{1}<<24)+2*int64_t(balanceQ23)*p[slope+1])};
}
// The firmware's S1 mixer scales the first branch relative to the second.
// Normalize the profile's neutral sum to preserve the existing end-to-end
// center-balance volume calibration. This is an adapter, not a reconstruction
// of oscillator ingress, saturation, filter-coefficient gain placement or the
// complete firmware output chain. Component checks cover control words only.
inline std::array<double,2> parallelMixWeights(const FilterTables& tables,int32_t rawQ23) {
    const auto controls=parallelMixControls(tables,filterBalanceCoordinate(tables,rawQ23));
    const double center=2.0*tables.parallelProfile[0]+tables.parallelProfile[1];
    if(center<=0)return {0,0};
    return {2.0*controls[0]/center,controls[1]/center};
}
// The Split profile at X/Y:$B40..$B42 uses the same balance coordinate as
// Parallel, with independent gains for the two filter inputs/outputs.
inline std::array<double,2> splitMixWeights(const FilterTables& tables,int32_t rawQ23) {
    constexpr int32_t center=0x5a7efa, outsideSlope=0x800000-center;
    constexpr int64_t word=int64_t{1}<<24;
    const int32_t balance=filterBalanceCoordinate(tables,rawQ23);
    const int32_t left=filterWord(center*word-2*int64_t(balance)*(balance<0?outsideSlope:center));
    const int32_t right=filterWord(center*word+2*int64_t(balance)*(balance<0?center:outsideSlope));
    return {std::max(left,0)/8388608.0,std::max(right,0)/8388608.0};
}
// P:$9E2-$9FF, recovered ordinary serial near-cutoff resonance damping.
inline int32_t serialResonance(unsigned cutoff1,int32_t resonance1,unsigned cutoff2,int32_t resonance2,
                              bool serial6=false) {
    const auto separation=std::abs(int(cutoff1)-int(cutoff2))-(serial6?256:128);
    if(separation>=0)return resonance2;
    const auto tilt=separation*24576;
    const auto reduction=filterWord(2*int64_t(resonance2)*tilt);
    // The four-pole filter feeds its already-scaled resonance to F2.
    if(serial6)resonance1=filterWord(2*int64_t(resonance1)*0x500000);
    return filterWord(int64_t(resonance2)*16777216+2*int64_t(reduction)*resonance1);
}
// P:$5011D-$50139. The analog stage supplies cutoff, without the classic Q1 factor.
inline int32_t analogSerialResonance(unsigned cutoff1,unsigned cutoff2,int32_t resonance2) {
    const auto separation=std::min(std::abs(int(cutoff1)-int(cutoff2))-256,0);
    const auto tilt=separation*32768;
    return std::min(0x640000,filterWord(int64_t(resonance2)*16777216+2*int64_t(resonance2)*tilt));
}
inline int32_t filterGain(const FilterTables& tables,FilterShape shape,int32_t resonance,bool cascade,
                          int32_t ingressGain=0x7fffff) {
    const unsigned which=shape==FilterShape::bandpass?(cascade?3:1):shape==FilterShape::notch?2:0;
    const auto coordinate=uint32_t(std::clamp(resonance,0,0x7fffff));
    const auto index=coordinate>>20;const int64_t fraction=coordinate&0xfffff;
    const auto& data=tables.gain[which];
    const auto interpolated=filterFloor(int64_t(data[index])*1048576+int64_t(data[index+1]-data[index])*fraction,1048576);
    return filterWord(2*interpolated*ingressGain);
}
// Original native port of P:$A05-$A90 / $50238-$50248. Inputs are the live
// generator coordinates, not Hz/Q. Ordinary SR mode, cutoff <= 7935, nonnegative
// signed-word resonance/gain. Accumulator fractions persist until transfers.
inline std::array<int32_t,5> filterSection(const FilterTables& tables,unsigned cutoff,
    int32_t resonance,int32_t gain,FilterShape shape) {
    cutoff=std::min(cutoff,7935u);resonance=std::clamp(resonance,0,0x7fffff);gain=std::clamp(gain,0,0x7fffff);
    const unsigned column=cutoff>>8,r=unsigned(resonance)>>12,row=(r>>3)&0xfe0;
    const int64_t fraction=(cutoff&255u)<<15,resFraction=(r&255u)<<15;
    const unsigned base=row+column;
    int64_t a=int64_t(tables.feedback[base])*(int64_t{1}<<24)+2*fraction*(tables.feedback[base+1]-tables.feedback[base]);
    const int64_t next=int64_t(tables.feedback[base+32])*(int64_t{1}<<24)+2*fraction*(tables.feedback[base+33]-tables.feedback[base+32]);
    a+=2*resFraction*filterWord(next-a);a=-a;
    std::array<int32_t,5> c{};c[4]=filterWord(a);
    const auto curve=filterWord(int64_t(tables.frequency[column])*(int64_t{1}<<24)+
        2*fraction*(tables.frequency[column+1]-tables.frequency[column]));
    int64_t b=(int64_t{0x400000}<<24)-a;
    if(shape==FilterShape::notch) {
        const int32_t wide=filterWord(b);b=filterFloor(b,2);
        a=2*int64_t(curve)*wide;c[3]=filterWord(a);a=-a;
        c[1]=filterWord(2*int64_t(gain)*filterWord(a));
        c[0]=c[2]=filterWord(2*int64_t(gain)*filterWord(b));
    } else if(shape==FilterShape::bandpass) {
        c[3]=filterWord(2*int64_t(curve)*filterWord(b));
        a=a*2+(int64_t{0x800000}<<24);
        a=2*int64_t(gain)*filterWord(a)*16;
        c[0]=filterWord(a);c[1]=0;c[2]=filterWord(-a);
    } else {
        const int32_t wide=filterWord(b);a=filterFloor(a,2);
        b=2*int64_t(curve)*wide;c[3]=filterWord(b);b=filterFloor(b,2);
        if(shape==FilterShape::lowpass){a+=b;b=(int64_t{0x200000}<<24)-a;}
        else {a-=b;b=-(int64_t{0x200000}<<24)+a;}
        b=2*int64_t(gain)*filterWord(b);c[1]=filterWord(b);b=filterFloor(b,2);
        if(shape==FilterShape::highpass)b=-b;
        c[0]=c[2]=filterWord(b);
    }
    return c;
}
inline unsigned filterCutoff(int32_t rawQ23,int32_t rateOffset) {
    const auto input=std::clamp(int64_t(rawQ23)+filterFloor(4*int64_t(0x44a000)*rateOffset,int64_t{1}<<24),int64_t{0},int64_t{0x7fffff});
    return unsigned(256+filterFloor(input*0x1e00,8388608));
}
inline std::array<int32_t,10> filterCoefficients(const FilterTables& tables,unsigned cutoff,
    int32_t resonance,FilterShape shape,bool cascade,int32_t ingressGain=0x7fffff,int32_t gainResonance=-1) {
    const auto gain=filterGain(tables,shape,gainResonance>=0?gainResonance:resonance,cascade,ingressGain);
    const auto effective=cascade?filterWord(2*int64_t(resonance)*0x500000):resonance;
    const auto c=filterSection(tables,cutoff,effective,cascade?(shape==FilterShape::bandpass?0x080000:0x7fffff):gain,shape);
    std::array<int32_t,10> result{};
    for(unsigned i=0;i<5;++i)result[i]=c[i];
    if(cascade){
        for(unsigned i=0;i<3;++i)result[i]=filterWord(2*int64_t(c[i])*gain);
        for(unsigned i=0;i<5;++i)result[i+5]=c[i];
    } else result[5]=4194304; // exact identity second section
    return result;
}
} // namespace virion::ti2
