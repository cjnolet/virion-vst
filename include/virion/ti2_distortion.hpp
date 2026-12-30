#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <utility>
#include <dsp_lab/runtime_delay.hpp>
#include <dsp_lab/runtime_filters.hpp>
#include "ti2_filter.hpp"
#include "ti2_analog.hpp"

namespace virion::ti2 {
// Analytic approximations of the TI2 insert's selector-specific transfers.
// Coefficients and shaper nodes are generated here from their control laws.
class LegacyDistortion {
public:
    void prepare(double rate) {
        rate_ = rate;
        for (unsigned i = 0; i < low_.size(); ++i) {
            const auto hz = std::min(0.49 * rate, 32.0 * std::exp2((double(i) - 2.0) / 3.0));
            const auto warped = std::tan(3.14159265358979323846 * hz / rate);
            low_[i] = warped / (1.0 + warped);
        }
        for (unsigned i = 0; i < 21; ++i) rateNodes_[i] = std::exp2(i / 4.0) / 128.0;
        rateNodes_[21] = std::sqrt(.125);
        rateNodes_[22] = 65.0 / 128.0;
        for (auto& delay : wetDelay_) delay.prepare(static_cast<unsigned>(std::ceil(13.2 * rate / 48000.0)) + 3);
        configureHighCut(highCutHz_);
        configureMintFilters();
        (void)mintCurve();
        (void)curveBank();
        (void)gainBank();
        reset();
    }

    void setWaveShaperTables(const FilterTables& tables) {
        waveShaperLoaded_=tables.hasParallelShaper;
        if(waveShaperLoaded_) {
            waveShaperCurve_=tables.shaperCurve;
            waveShaperPreGain_=tables.hardInputGain;
            waveShaperPostGain_=tables.shaperOutputGain;
        }
        if(type_==6)reset();
    }

    void configure(unsigned type, double highCutHz, bool ordinaryImported = false, double tone = 0.0, double treble = 0.0, double rawQuality = -1.0) {
        const auto nextQuality=std::clamp(rawQuality,0.,127.);
        if(nextQuality!=bitQualityRaw_){bitQualityRaw_=nextQuality;lastDrive_=-1.;}
        const bool waveShaper = type == 6 && ordinaryImported && waveShaperLoaded_ &&
            rate_ == 48000.0;
        const auto next = (type >= 1 && type <= 5) || (type >= 7 && type <= 12) ||
            ((type == 19 || (type == 18 && rate_==48000.0)) && ordinaryImported && rawQuality>=0.) || type == 13 || type == 16 || type == 20 || type == 21 || type == 22 || type == 23 || type == 24 || type == 25 || waveShaper ? type : 0;
        const bool changedType = next != type_;
        if (changedType) reset();
        type_ = next;
        if(changedType)configureMintFilters();
        const auto toneRaw=std::clamp(64.0+64.0*tone,0.0,127.0);
        if((type_==20 || type_==22 || type_==23 || type_==24) && (changedType || toneRaw_!=toneRaw)) {
            toneRaw_=toneRaw;onionToneReady_=false;lastDrive_=-1.0;
        }
        const auto trebleRaw=std::clamp(127.*treble,0.,127.);
        if(type_==13 && (changedType || trebleRaw_!=trebleRaw)) {
            trebleRaw_=trebleRaw;onionToneReady_=false;lastDrive_=-1.;
        }
        if (highCutHz != highCutHz_ || changedType) configureHighCut(highCutHz);
    }

    bool enabled() const { return type_ != 0; }
    bool oldRateReducer() const { return type_ == 9; }
    bool waveShaper() const noexcept { return type_ == 6; }
    // Original compiled lists place these inserts and their dry/wet blend
    // before the part's output high-pass (P:$1421/$1442).
    bool precedesOutputHighpass() const noexcept { return type_==18 || type_==19 || type_==13 || type_==20 || type_==21 || type_==22 || type_==23 || type_==24 || type_==25; }
    // Patch Volume follows the nonlinear insert for Light/Soft/Medium too.
    bool volumeFollowsShaper() const noexcept { return (type_ >= 1 && type_ <= 4) || modern(); }

    static double mixWeight(double mix) {
        // Original raw127 expands to 128. Interpolate the last interval
        // during modulation so there is no discontinuity at maximum Mix.
        const auto raw = 127.0 * mix;
        return (raw + std::max(0.0, raw - 126.0)) / 128.0;
    }

    void reset() {
        previousInput_ = {};
        previousOutput_ = {};
        cutState_ = {};
        mintState_ = {};
        pepperState_ = {};
        modernRatePhase_=0;modernRateStarted_=false;
        modernRateHeld_={};modernRatePrevious_={};
        held_ = {};
        phase_ = 0;
        for (auto& delay : wetDelay_) delay.reset();
        lastDrive_ = -1.0;
    }

    std::array<double, 2> process(std::array<double, 2> input, double drive) {
        if (drive != lastDrive_) {
            const auto raw = (drive - 1.0) * (127.0 / 19.0);
            update(raw);
            lastDrive_ = drive;
        }
        if(type_==18) {
            for(auto& sample:input)if(!std::isfinite(sample))sample=0.;
            if(driveRaw_==0.)return input;
            // Original part processing starts this clock with the first signal.
            // Advancing it through an arbitrary silent host preroll changes
            // the sampled carrier, especially at the slowest Rate settings.
            // Once started, silence and tails continue the same clock.
            if(!modernRateStarted_) {
                if(input[0]==0. && input[1]==0.)return input;
                modernRateStarted_=true;
            }
            const auto advanced=modernRatePhase_+modernRateIncrement_;
            const bool capture=advanced>=0x800000u;modernRatePhase_=advanced&0x7fffffu;
            std::array<double,2> output{};
            for(unsigned channel=0;channel<2;++channel) {
                if(capture) {
                    if(bitQualityWord_<0x7f0000)modernRatePrevious_[channel]=modernRateHeld_[channel];
                    modernRateHeld_[channel]=int32_t(std::clamp(std::floor(input[channel]*modernBusScale_*8388608.),-8388608.,8388607.));
                }
                auto word=modernRateHeld_[channel];
                if(bitQualityWord_<0x7f0000) {
                    const auto weight=std::clamp(filterFloor(bitQualityWord_*modernRatePhase_,32768),int64_t{-8388608},int64_t{8388607});
                    word=filterWord(int64_t(modernRatePrevious_[channel])*(int64_t{1}<<24)+2*weight*(int64_t(word)-modernRatePrevious_[channel]));
                }
                output[channel]=word/(8388608.*modernBusScale_);
            }
            return output;
        }
        if (type_ == 9) {
            const auto out = held_;
            phase_ += step_;
            if (phase_ >= cycle_) {
                phase_ -= cycle_;
                held_ = input;
            }
            return out;
        }
        std::array<double, 2> out{};
        for (unsigned channel = 0; channel < out.size(); ++channel) {
            auto value = input[channel];
            if (!std::isfinite(value)) value = 0.0;
            if (modern()) {
                out[channel] = processModern(value, channel);
            } else if (type_ == 6) {
                const auto sample = std::clamp(std::floor(value*modernBusScale_*8388608.0),
                                               -8388608.0,8388607.0);
                // The insert doubles the interpolated pre-drive before the
                // shared wrapped table. Its output multiplier is half scale.
                const auto driven = filterWord(4*int64_t(sample)*waveShaperPreWord_);
                const auto wet = shaperSaturation(waveShaperCurve_,driven,waveShaperPostWord_);
                out[channel] = applyHighCut(wet/(8388608.0*modernBusScale_),channel);
            } else if (type_ <= 4) {
                const auto& curve = curveBank()[type_ - 1][value < 0.0 ? 0 : 1];
                const double coordinate = std::min(std::abs(value * preGain_), 256.0);
                const auto bottom = std::min(255u, unsigned(coordinate));
                const auto magnitude = curve[bottom] + (coordinate - bottom) * (curve[bottom + 1] - curve[bottom]);
                out[channel] = std::copysign(postGain_ * magnitude, value);
            } else if (type_ == 5) {
                out[channel] = postGain_ * std::clamp(preGain_ * value, -1.0, 1.0);
            } else if (type_ == 8) {
                const auto u = std::clamp(bitReducerInputScale_ * value, -1.0, 1.0);
                out[channel] = std::nearbyint(u * preGain_) * postGain_;
            } else if (type_ == 12) {
                const auto u = std::clamp(preGain_ * value, -1.0, 1.0);
                out[channel] = postGain_ * u * (2.0 - std::abs(u));
            } else {
                if (type_ == 7) value *= value <= 0.0 ? rectifierLow_ : rectifierHigh_;
                out[channel] = dsp_lab::runtime::biquadValue<dsp_lab::runtime::BiquadArithmetic::sequential>(
                    value, b0_, b1_, 0.0, a1_, 0.0, previousInput_[channel], 0.0,
                    previousOutput_[channel], 0.0);
                previousInput_[channel] = value;
                previousOutput_[channel] = std::abs(out[channel]) < 1e-30 ? 0.0 : out[channel];
            }
            if (type_ <= 5 || type_ == 7 || type_ == 12) {
                const auto wet = out[channel];
                auto& delay = wetDelay_[channel];
                if (shaperDelay_ >= 1.0) out[channel] = delay.read(shaperDelay_);
                else if (shaperDelay_ > 0.0) out[channel] += shaperDelay_ * (delay.read(1.0) - wet);
                delay.write(wet);
            }
        }
        return out;
    }

private:
    bool modern() const noexcept { return type_ == 18 || type_ == 19 || type_ == 13 || type_ == 16 || type_ == 20 || type_ == 21 || type_ == 22 || type_ == 23 || type_ == 24 || type_ == 25; }

    static const std::array<double,65>& mintCurve() {
        static const auto curve = [] {
            std::array<double,65> nodes{};
            for (unsigned i=0;i<nodes.size();++i) {
                const auto t=i/64.0;
                const auto tail=1.0-t;
                // Rational approximation of the bounded odd Mint curve.
                nodes[i]=1.0-tail*tail/(1.0+t*(5.99195+t*(11.17847+t*2.96565)));
            }
            return nodes;
        }();
        return curve;
    }

    struct FirstOrder {
        double currentInput, previousInput, feedback;
    };

    void configureMintFilters() {
        onionToneReady_=false;
        // Reference discrete sections at the oscillator engine's native 48 kHz.
        mintFilters_ = {{{3.3951975,-3.3587136,.8680552},
                         {.26451992988586426,.26451992988586426,.4709596633911133},
                         {.19002102,.19002102,.61995796},
                         {.99680238,-.99680238,.99360476},
                         {.2404083166475175,.2404083166475175,.519183366704965}}};
        if (rate_==48000.0) return;
        constexpr double maxAngle=3.14159265358979323846*.49;
        for (auto& filter : mintFilters_) {
            const auto low=(filter.currentInput+filter.previousInput)/(1.0-filter.feedback);
            const auto high=(filter.currentInput-filter.previousInput)/(1.0+filter.feedback);
            const auto warped=(1.0-filter.feedback)/(1.0+filter.feedback);
            const auto g=std::tan(std::min(maxAngle,std::atan(warped)*48000.0/rate_));
            filter = {(low*g+high)/(1.0+g),(low*g-high)/(1.0+g),(1.0-g)/(1.0+g)};
        }
    }

    FirstOrder spiceLowPass(double pitch) const {
        // Generate the one-semitone coefficient nodes, then interpolate them
        // at the firmware control coordinate (rather than interpolating Hz).
        const auto node=std::floor(pitch);
        const auto coefficient=[this](double n) {
            const auto g=std::tan(.5*3.14159265358979323846*std::exp2((n-128.)/12.)*48000./rate_);
            return g/(1.0+g);
        };
        const auto a=coefficient(node),b=coefficient(node+1.0);
        const auto low=a+(pitch-node)*(b-a);
        return {low,low,1.0-2.0*low};
    }

    void configureCurry(double raw) {
        constexpr std::array<double,5> nodes{{0,21,38,51,84}};
        const auto position=std::clamp(raw/32.0,0.0,3.999999);
        const auto index=unsigned(position);
        const auto amount=.5*(nodes[index]+(position-index)*(nodes[index+1]-nodes[index]));
        const auto lowGain=std::exp2((64.0/3.0)*((98.0-.25*amount)/128.0-1.0));
        const auto highGain=std::exp2((64.0/3.0)*((98.0+.25*amount)/128.0-1.0));
        const auto shelf=spiceLowPass(amount+5.0591888427734375+24.70672607421875);
        const auto low=.5*shelf.currentInput,high=.5*(1.0-shelf.currentInput);
        mintFilters_[0]={64.0*(low*lowGain+high*highGain),
                         64.0*(low*lowGain-high*highGain),shelf.feedback};
        mintFilters_[1]=spiceLowPass(62.057037353515625+24.70672607421875);
        const auto hp=spiceLowPass(5.9996337890625+24.70672607421875);
        mintFilters_[2]={1.0-hp.currentInput,hp.currentInput-1.0,hp.feedback};
    }

    void configureBounceTreble() {
        if(onionToneReady_)return;
        const auto amount=.5*trebleRaw_;
        const auto lowGain=std::exp2((64./3.)*((98.-.25*amount)/128.-1.));
        const auto highGain=std::exp2((64./3.)*((98.+.25*amount)/128.-1.));
        const auto shelf=spiceLowPass(amount+5.0591888427734375+24.70672607421875);
        const auto low=.5*shelf.currentInput,high=.5*(1.-shelf.currentInput);
        mintFilters_[0]={64.*(low*lowGain+high*highGain),64.*(low*lowGain-high*highGain),shelf.feedback};
        onionToneReady_=true;
    }

    void configurePepper(double raw) {
        const auto position=std::clamp(raw/32.,0.,3.999999);const auto i=unsigned(position);
        const auto f=position-i;
        constexpr std::array<double,5> resonance{{34,50,50,58,61}},shelfAmounts{{106,106,88,64,0}};
        const auto res=resonance[i]+f*(resonance[i+1]-resonance[i]);
        const auto amount=.5*(shelfAmounts[i]+f*(shelfAmounts[i+1]-shelfAmounts[i]));
        const auto lowGain=std::exp2((64./3.)*((98.-.25*amount)/128.-1.));
        const auto highGain=std::exp2((64./3.)*((98.+.25*amount)/128.-1.));
        constexpr double offset=24.70672607421875;
        const auto shelf=spiceLowPass(amount+5.0591888427734375+offset);
        const auto low=.5*shelf.currentInput,high=.5*(1.-shelf.currentInput);
        mintFilters_[0]={64.*(low*lowGain+high*highGain),64.*(low*lowGain-high*highGain),shelf.feedback};
        // Recreate the original integer frequency/resonance grid analytically,
        // then bilinearly interpolate its coefficient (not Q or frequency).
        const auto pitch=39.+offset,frequencyNode=std::floor(pitch),frequencyFraction=pitch-frequencyNode;
        const auto resonancePosition=std::clamp((res-16.)/4.,0.,25.);
        const auto resonanceNode=std::min(24.,std::floor(resonancePosition));
        const auto resonanceFraction=resonancePosition-resonanceNode;
        const auto omega=[this](double n){return 3.14159265358979323846*std::exp2((n-128.)/12.)*48000./rate_;};
        const auto rounded=[](double v){return std::nearbyint(v*8388608.)/8388608.;};
        const auto node=[&](double n,double r) {
            const auto alpha=std::sin(omega(n))/(2.*std::exp2(2.*r/3.-8.));
            return rounded(.5*(alpha-1.)/(alpha+1.));
        };
        const auto first=node(frequencyNode,resonanceNode)+frequencyFraction*(node(frequencyNode+1.,resonanceNode)-node(frequencyNode,resonanceNode));
        const auto second=node(frequencyNode,resonanceNode+1.)+frequencyFraction*(node(frequencyNode+1.,resonanceNode+1.)-node(frequencyNode,resonanceNode+1.));
        const auto damping=first+resonanceFraction*(second-first);
        const auto cosine=rounded(std::cos(omega(frequencyNode)))+frequencyFraction*(rounded(std::cos(omega(frequencyNode+1.)))-rounded(std::cos(omega(frequencyNode))));
        pepperB0_=.5+damping;pepperA1_=-cosine*(1.-2.*damping);pepperA2_=-2.*damping;
        if(!onionToneReady_) {
            const auto tonePosition=std::min(127.99998474121094,2.*toneRaw_)/32.;
            const auto ti=std::min(3u,unsigned(tonePosition));const auto tf=tonePosition-ti;
            constexpr std::array<double,5> nodes{{33,42,65,70,87}};
            mintFilters_[1]=spiceLowPass(nodes[ti]+tf*(nodes[ti+1]-nodes[ti])+offset);
            onionToneReady_=true;
        }
    }

    void configureMintTone() {
        if(onionToneReady_)return;
        // The original shifts Tone left once with a signed-word transfer
        // before interpolating its five post-filter frequency controls.
        const auto position=std::min(127.99998474121094,2.*toneRaw_)/32.;
        const auto index=std::min(3u,unsigned(position));
        const auto fraction=position-index;
        constexpr std::array<double,5> pitches{{34.060638427734375,40.053558349609375,
            44.06083679199219,50.049224853515625,70.06063842773438}};
        mintFilters_[2]=spiceLowPass(pitches[index]+fraction*(pitches[index+1]-pitches[index])+24.70672607421875);
        onionToneReady_=true;
    }

    void configureSaffronTone() {
        if(onionToneReady_)return;
        constexpr double offset=24.70672607421875,amount=40.;
        const auto lowGain=std::exp2((64./3.)*((98.-.25*amount)/128.-1.));
        const auto highGain=std::exp2((64./3.)*((98.+.25*amount)/128.-1.));
        const auto shelf=spiceLowPass(amount+5.0591888427734375+offset);
        const auto low=.5*shelf.currentInput,high=.5*(1.-shelf.currentInput);
        mintFilters_[0]={64.*(low*lowGain+high*highGain),
                         64.*(low*lowGain-high*highGain),shelf.feedback};
        const auto position=toneRaw_/32.;const auto index=std::min(3u,unsigned(position));
        const auto fraction=position-index;
        constexpr std::array<double,5> decreasing{{127.99998474121094,82,70,40,18}};
        constexpr std::array<double,5> increasing{{0,20,44,70,88}};
        const auto lpGain=(decreasing[index]+fraction*(decreasing[index+1]-decreasing[index]))/128.;
        const auto hpGain=(increasing[index]+fraction*(increasing[index+1]-increasing[index]))/128.;
        const auto lp=spiceLowPass(27.+offset),hp=spiceLowPass(48.+offset);
        mintFilters_[1]={lp.currentInput*lpGain,lp.previousInput*lpGain,lp.feedback};
        mintFilters_[2]={(1.-hp.currentInput)*hpGain,(hp.currentInput-1.)*hpGain,hp.feedback};
        const auto final=spiceLowPass(94.+offset);
        constexpr double finalGain=32.*0x0b504f/8388608.;
        mintFilters_[3]={finalGain*final.currentInput,finalGain*final.previousInput,final.feedback};
        onionToneReady_=true;
    }

    void configureOnionTone() {
        if(onionToneReady_)return;
        const auto position=toneRaw_/32.;
        const auto index=std::min(3u,unsigned(position));
        const auto fraction=position-index;
        constexpr std::array<double,5> decreasing{{127.99998474121094,96,72,43,16}};
        constexpr std::array<double,5> increasing{{0,21,50,80,116}};
        const auto lowGain=(decreasing[index]+fraction*(decreasing[index+1]-decreasing[index]))/128.;
        const auto highGain=(increasing[index]+fraction*(increasing[index+1]-increasing[index]))/128.;
        constexpr double offset=24.70672607421875;
        mintFilters_[0]=spiceLowPass(35.+offset);
        const auto hp=spiceLowPass(16.+offset);
        mintFilters_[1]={1.-hp.currentInput,hp.currentInput-1.,hp.feedback};
        const auto lpPost=spiceLowPass(37.+offset);
        mintFilters_[2]={lpPost.currentInput*lowGain,lpPost.previousInput*lowGain,lpPost.feedback};
        const auto hpPost=spiceLowPass(53.+offset);
        mintFilters_[3]={(1.-hpPost.currentInput)*highGain,(hpPost.currentInput-1.)*highGain,hpPost.feedback};
        const auto final=spiceLowPass(90.+offset);
        mintFilters_[4]={2.*final.currentInput,2.*final.previousInput,final.feedback};
        onionToneReady_=true;
    }

    double mintFilter(double value,unsigned channel,unsigned stage) {
        const auto& coefficients=mintFilters_[stage];
        auto& state=mintState_[channel][stage];
        const auto next=std::clamp(coefficients.currentInput*value+
            coefficients.previousInput*state[0]+coefficients.feedback*state[1],-1.0,1.0);
        state={value,std::abs(next)<1e-30 ? 0.0 : next};
        return next;
    }

    double processModern(double value,unsigned channel) {
        const auto inputWord=std::clamp(value*modernBusScale_,-1.0,1.0);
        double wet;
        if(type_==19) {
            if(driveRaw_==0.)return value;
            // P:$5C128: the quality-controlled fractional correction and
            // two mantissa/exponent gains form an unamplified quantizer.
            const auto sample=int64_t(std::floor(inputWord*8388608.));
            const auto a=filterFloor(2*sample*bitPre_,int64_t{1}<<bitPreShift_);
            const auto coarse=filterFloor(a,int64_t{1}<<24);
            const auto remainder=uint64_t(a)&0xffffffu;
            const auto correction=std::clamp(filterFloor(2*bitQualityWord_*(int64_t(remainder)-8388608)*256,int64_t{1}<<24),int64_t{-8388608},int64_t{8388607});
            auto result=filterFloor(2*bitPost_*(8388608+correction),int64_t{1}<<24)+2*bitPost_*coarse;
            if(bitPostShift_>=0)result*=int64_t{1}<<bitPostShift_;
            else result=filterFloor(result,int64_t{1}<<(-bitPostShift_));
            wet=double(filterWord(result))/(8388608.*modernBusScale_);
        } else if (type_==13) {
            const auto input=trebleRaw_==0. ? inputWord : mintFilter(inputWord,channel,0);
            if(driveRaw_==0.)wet=input/modernBusScale_;
            else {
                const auto u=std::clamp(input*preGain_,-1.,1.);
                const auto coordinate=192.*u;
                const auto first=std::floor(coordinate),fraction=coordinate-first;
                const auto a=std::sin(3.14159265358979323846*first/128.);
                const auto b=std::sin(3.14159265358979323846*(first+1.)/128.);
                wet=postGain_*(a+fraction*(b-a))/modernBusScale_;
            }
        } else if (type_==16) {
            const auto position=1.0+inputWord*preGain_;
            const auto wrapped=position-4.0*std::floor(position*.25);
            wet=postGain_*(1.0-std::abs(wrapped-2.0));
            wet=value+shapeAmount_*(wet-value);
        } else if (type_==22) {
            const auto input=mintFilter(inputWord,channel,0);
            const auto coordinate=std::min(64.,std::abs(input*preGain_));
            const auto bottom=std::min(63u,static_cast<unsigned>(coordinate));
            const auto& curve=mintCurve();
            const auto magnitude=curve[bottom]+(coordinate-bottom)*(curve[bottom+1]-curve[bottom]);
            const auto shaped=std::copysign(postGain_*magnitude,input);
            const auto low=mintFilter(shaped,channel,1),high=mintFilter(shaped,channel,2);
            wet=mintFilter(std::clamp(low+high,-1.,1.),channel,3)/modernBusScale_;
        } else if (type_==24) {
            const auto input=mintFilter(inputWord,channel,0);
            auto& state=pepperState_[channel];
            const auto band=std::clamp(dsp_lab::runtime::biquadValue<dsp_lab::runtime::BiquadArithmetic::sequential>(
                input,pepperB0_,0.,-pepperB0_,pepperA1_,pepperA2_,state[0],state[1],state[2],state[3]),-1.,1.);
            state={input,state[0],band,state[2]};
            const auto u=std::clamp(band*preGain_,-1.,1.);
            wet=mintFilter(postGain_*u*(2.-std::abs(u)),channel,1)/modernBusScale_;
        } else if (type_==23) {
            const auto filtered=mintFilter(mintFilter(inputWord,channel,0),channel,1);
            const auto u=std::clamp(filtered*preGain_,-1.0,1.0);
            const auto shaped=postGain_*u*(2.-std::abs(u));
            // Both branches read the same shaper output. The half-scale
            // parallel MAC is doubled by S1 at the destination word store;
            // it must not become part of the HP feedback history.
            const auto low=mintFilter(shaped,channel,2);
            const auto high=mintFilter(shaped,channel,3);
            wet=mintFilter(std::clamp(high+low,-1.,1.),channel,4)/modernBusScale_;
        } else if (type_==25) {
            // Chili uses the original bounded parabolic shaper, followed by
            // its fixed first-order low pass; it is not a normalized tanh.
            const auto u=std::clamp(inputWord*preGain_,-1.0,1.0);
            wet=mintFilter(postGain_*u*(2.0-std::abs(u)),channel,4)/modernBusScale_;
        } else {
            auto input=mintFilter(mintFilter(inputWord,channel,0),channel,1);
            if(type_==21)input=mintFilter(input,channel,2);
            const auto coordinate=std::min(64.0,std::abs(input*preGain_));
            const auto bottom=std::min(63u,static_cast<unsigned>(coordinate));
            const auto& curve=mintCurve();
            const auto magnitude=curve[bottom]+(coordinate-bottom)*(curve[bottom+1]-curve[bottom]);
            const auto normalized=std::copysign(postGain_*magnitude,input);
            wet=(type_==21 ? normalized : mintFilter(mintFilter(normalized,channel,2),channel,3))/modernBusScale_;
        }
        return applyHighCut(wet,channel);
    }

    double applyHighCut(double wet,unsigned channel) {
        if (!cutActive_) return wet;
        auto& state=cutState_[channel];
        return dsp_lab::runtime::biquadTransposed(wet,cutB0_,2.0*cutB0_,cutB0_,
            cutA1_,cutA2_,state[0],state[1],1e-30);
    }

    void configureHighCut(double hz) {
        highCutHz_ = hz;
        // The original new reducers bypass this control, including at
        // nonzero Drive. Original h0/h64/h127 buffers are identical.
        if(type_==18 || type_==19){cutActive_=false;cutState_={};return;}
        const auto position = hz >= 20000.0 ? 127.0 :
            std::clamp(12.7 * std::log2(hz / 20.0), 0.0, 127.0);
        if (modern() || type_ == 6) {
            // These inserts use a two-pole Butterworth low pass after
            // shaping. Higher High Cut values lower its corner frequency.
            constexpr auto pi = 3.14159265358979323846;
            const auto corner = 33400.0 * std::exp2(-position / 24.0);
            cutActive_ = position >= 12.0 && corner < rate_ * .5;
            if (cutActive_) {
                const auto g = std::tan(pi * corner / rate_);
                const auto g2 = g * g;
                const auto k = std::sqrt(2.0) * g;
                const auto normalize = 1.0 / (1.0 + k + g2);
                cutB0_ = g2 * normalize;
                cutA1_ = 2.0 * (g2 - 1.0) * normalize;
                cutA2_ = (1.0 - k + g2) * normalize;
            } else cutState_ = {};
            return;
        }
        // Interpolate the measured wet group delay at the control points.
        // High Cut zero bypasses this stage. This models the delay component
        // of High Cut.
        constexpr std::array<double, 7> raw{{0, 1, 16, 40, 64, 96, 127}};
        constexpr std::array<double, 7> delay{{0, .01, .14, .86, 1.98, 5.22, 13.2}};
        const auto next = std::upper_bound(raw.begin() + 1, raw.end() - 1, position);
        const auto i = static_cast<unsigned>(next - raw.begin() - 1);
        const auto fraction = (position - raw[i]) / (raw[i + 1] - raw[i]);
        shaperDelay_ = (delay[i] + fraction * (delay[i + 1] - delay[i])) * rate_ / 48000.0;
    }

    using CurveBank = std::array<std::array<std::array<double, 257>, 2>, 4>;
    static const CurveBank& curveBank() {
        static const auto curves = [] {
            constexpr double shape[4][2][2]{
                {{.625,.085},{.3125,.17}}, {{1.05,.05},{.13125,.4}},
                {{.375,.2},{.09375,.8}}, {{.1625,.8},{.08125,1.6}}
            };
            CurveBank result{};
            for (unsigned type = 0; type < result.size(); ++type)
                for (unsigned side = 0; side < 2; ++side)
                    for (unsigned node = 0; node < result[type][side].size(); ++node)
                        result[type][side][node] = shape[type][side][0] *
                            (2.0 / 3.14159265358979323846) * std::atan(shape[type][side][1] * node);
            return result;
        }();
        return curves;
    }

    using GainBank = std::array<std::array<double, 9>, 6>;
    static const GainBank& gainBank() {
        static const auto gains = [] {
            // The four voicing curves express attenuation in dB at the
            // control knots. Digital uses its own gain curve.
            constexpr double profile[4][3]{
                {-11.502877,-4.544533,4.520526}, {-11.794839,-3.756171,4.553773},
                {-10.576509,1.411610,2.136188}, {-5.578676,.370376,1.107828}
            };
            GainBank result{};
            for (unsigned i = 0; i < 9; ++i) {
                const double t = i / 8.0;
                result[0][i] = .125 * std::pow(10.0, .9 * t);
                for (unsigned curve = 0; curve < 4; ++curve) {
                    const auto& c = profile[curve];
                    result[curve + 1][i] = std::pow(10.0, t * (c[0] + t * (c[1] + t * c[2])) / 20.0);
                }
                const double digitalDb = t * (6.825543 + t * (-71.786791 + t * (108.456235 - 47.295701 * t)));
                result[5][i] = (3.0 / 128.0) * std::pow(10.0, digitalDb / 20.0);
            }
            return result;
        }();
        return gains;
    }

    void update(double raw) {
        driveRaw_=raw;
        const double q = raw / 128.0;
        if (type_ == 6) {
            const double position = 8.0*q;
            const auto index = std::min(7u,unsigned(position));
            const double fraction = position-index;
            const auto interpolate = [index,fraction](const auto& nodes) {
                return nodes[index]+fraction*(nodes[index+1]-nodes[index]);
            };
            waveShaperPreWord_=int32_t(std::floor(interpolate(waveShaperPreGain_)));
            waveShaperPostWord_=int32_t(std::floor(.5*interpolate(waveShaperPostGain_)));
            return;
        }
        if(type_==18 || type_==19) {
            const auto qp=(bitQualityRaw_+std::max(0.,bitQualityRaw_-126.))/4.;
            const auto qi=std::min(31u,unsigned(qp));const auto qf=qp-qi;
            const auto qnode=[](unsigned n){return n>=30?8388607LL:std::llround(8388608./std::pow(16.-.5*n,2.));};
            bitQualityWord_=int64_t(std::floor(qnode(qi)+qf*(qnode(qi+1)-qnode(qi))));
            if(type_==18) {
                constexpr int64_t unit=int64_t{1}<<24;
                const auto pitch=int64_t(std::floor(0x6d0f86-raw*65536.));
                const auto rateOffset=int64_t(std::llround(0x18b4ec+12.*65536.*std::log2(48000./rate_)));
                auto coordinate=int64_t{0x2aaaab}*unit+2*int64_t{0x555555}*(pitch+rateOffset);
                if(coordinate>=int64_t{0x800000}*unit || coordinate< -int64_t{0x800000}*unit)coordinate=int64_t{0x7fffff}*unit;
                coordinate=filterFloor(coordinate,524288);
                static const auto tables=[] {FilterTables t;for(unsigned i=0;i<65;++i)t.exponential[i]=int32_t(std::min(8388607LL,std::llround(4194304.*std::exp2(i/64.))));return t;}();
                modernRateIncrement_=uint32_t(filterWord(analogExpLookup(tables,coordinate,15)));
                return;
            }
            constexpr std::array<double,9> nodes{{0,49,53,57,61,63,65,67,69}};
            const auto x=std::clamp(raw,0.,127.)/16.;const auto i=std::min(7u,unsigned(x));
            const auto driveWord=int64_t(std::floor((nodes[i]+(x-i)*(nodes[i+1]-nodes[i]))*65536.));
            const auto negative=std::min(int64_t{0},int64_t{0x164000}-2*driveWord);
            const auto e=[&](int64_t argument) {
                constexpr int64_t unit=int64_t{1}<<24;
                const auto word=std::clamp(argument,int64_t{-8388608},int64_t{8388607});
                const auto coordinate=filterFloor(int64_t{0x2aaaab}*unit+2*int64_t{0x555555}*word,262144);
                const auto exponent=filterFloor(coordinate,unit);
                const auto fraction=uint64_t(coordinate)&0xffffffu,index=fraction>>18;
                const auto node=[](uint64_t n){return std::min(int64_t{8388607},int64_t(std::llround(4194304.*std::exp2(double(n)/64.))));};
                const auto value=node(index)*unit+int64_t(fraction&0x3ffffu)*64*(node(index+1)-node(index));
                const auto shift=31-int(exponent);
                const auto quantized=filterFloor(value,int64_t{1}<<shift)*(int64_t{1}<<shift);
                return std::pair<int64_t,int>{filterFloor(quantized,unit),shift};
            };
            const auto pre=e(0x7fffff+negative);
            const auto post=e(0x7fffff-std::clamp(negative,int64_t{-8388608},int64_t{8388607})-0x780000);
            bitPre_=pre.first;bitPreShift_=pre.second;bitPost_=post.first;bitPostShift_=20-post.second;
            return;
        }
        if (modern()) {
            // Continuous form of the original powers-of-two gain setup.
            // Convert the input to the fold coordinate where four units
            // span one period and convert the output to the effect bus.
            const auto k = std::max(-.080078125, .625 * q - .09375);
            const auto a = std::max(0.0, .328125 - k);
            const auto compensation = a > .375 ? a - .1875 : (4.0 / 3.0) * a * a;
            preGain_ = std::exp2((64.0 / 3.0) * k + 41.0 / 24.0);
            // Mint uses one-quarter of the pre-gain word and 64 signed nodes.
            if (type_ == 20 || type_ == 21 || type_ == 22) preGain_ = (k == -.080078125 ? 31.0 : std::floor(32.0 * preGain_)) * .25;
            postGain_ = std::min(1.0,std::exp2((64.0 / 3.0) * (compensation - .140625) - 41.0 / 24.0));
            if (type_ == 13) {
                configureBounceTreble();
                constexpr double descriptor=0x0d7356/65536.;
                preGain_=std::exp2((64./3.)*k+41./24.-descriptor/6.);
            }
            if (type_ == 20) configureMintTone();
            if (type_ == 21) configureCurry(raw);
            if (type_ == 22) configureSaffronTone();
            if (type_ == 23) configureOnionTone();
            if (type_ == 24) configurePepper(raw);
            if (type_ == 23 || type_ == 24 || type_ == 25) preGain_ = std::exp2((64.0 / 3.0) * k + 17.0 / 24.0);
            if (type_ == 16) postGain_ /= modernBusScale_;
            shapeAmount_ = std::clamp(raw,0.0,1.0);
            return;
        }
        if (type_ <= 5 || type_ == 8) {
            const double position = 8.0 * q;
            const auto node = std::min(7u, unsigned(position));
            const auto interpolate = [node, position](const auto& knots) {
                return knots[node] + (position - node) * (knots[node + 1] - knots[node]);
            };
            if (type_ == 8) {
                constexpr std::array<double, 9> steps{{512,256,128,64,128.0/3.0,32,64.0/3.0,16,8}};
                preGain_ = interpolate(steps);
                postGain_ = 1.0 / (preGain_ * bitReducerInputScale_);
            } else {
                const auto& gains = gainBank();
                const auto input = interpolate(gains[0]);
                const auto output = interpolate(gains[type_]);
                if (type_ == 5) {
                    preGain_ = 2048.0 * input * input * digitalInputScale_;
                    postGain_ = 2.0 * output / digitalInputScale_;
                } else {
                    // Shared physical scale from controlled tone probes of
                    // the four voicings, across Drive and oscillator levels.
                    preGain_ = 153.0 * input;
                    postGain_ = 1.61 * output;
                }
            }
            return;
        }
        if (type_ == 12) {
            const double k = std::max(0.0, .625 * q - .09375);
            const double a = std::max(0.0, .328125 - k);
            preGain_ = std::exp2((64.0 / 3.0) * k - 1.0);
            postGain_ = std::min(1.0, std::exp2((64.0 / 3.0) * ((4.0 / 3.0) * a * a - .140625)));
            return;
        }
        if (type_ == 9) {
            const auto position = 22.0 * std::min(1.0, (1.0 - q) * (1.0 + 129.0 / 16384.0));
            const auto bottom = std::min(21u, unsigned(position));
            const auto increment = rateNodes_[bottom] +
                (position - bottom) * (rateNodes_[bottom + 1] - rateNodes_[bottom]);
            step_ = increment >= .5 ? cycle_ :
                static_cast<std::uint32_t>(std::llround(std::min(1.0, increment * 46875.0 / rate_) * cycle_));
            return;
        }
        constexpr auto cutoffAdjustment = -26908.0 / 65536.0;
        const auto position = type_ == 7 ? 0.0 :
            std::clamp(((type_ == 11 ? raw : 128.0 - raw) + cutoffAdjustment) * (31.0 / 128.0), 0.0, 31.0);
        const auto bottom = std::min(30u, unsigned(position));
        const auto low = low_[bottom] + (position - bottom) * (low_[bottom + 1] - low_[bottom]);
        const bool highPass = type_ != 10;
        b0_ = highPass ? 1.0 - low : low;
        b1_ = highPass ? -b0_ : b0_;
        a1_ = 2.0 * low - 1.0;
        rectifierLow_ = 1.0 + q;
        rectifierHigh_ = rectifierLow_ * (1.0 - 2.0 * q);
    }

    std::array<double, 32> low_{};
    std::array<int32_t,130> waveShaperCurve_{};
    std::array<int32_t,9> waveShaperPreGain_{},waveShaperPostGain_{};
    int32_t waveShaperPreWord_=0,waveShaperPostWord_=0;
    bool waveShaperLoaded_=false,onionToneReady_=false;
    std::uint32_t modernRatePhase_=0,modernRateIncrement_=0;
    std::array<int32_t,2> modernRateHeld_{},modernRatePrevious_{};
    double bitQualityRaw_=127.;int64_t bitQualityWord_=8388607;int64_t bitPre_=0,bitPost_=0;int bitPreShift_=0,bitPostShift_=0;
    double toneRaw_=64.,trebleRaw_=0.,driveRaw_=0.,pepperB0_=0.,pepperA1_=0.,pepperA2_=0.;
    std::array<std::array<double,4>,2> pepperState_{};
    std::array<double, 23> rateNodes_{};
    std::array<double, 2> previousInput_{}, previousOutput_{}, held_{};
    std::array<std::array<double,2>,2> cutState_{};
    std::array<FirstOrder,5> mintFilters_{};
    std::array<std::array<std::array<double,2>,5>,2> mintState_{};
    std::array<dsp_lab::runtime::DelayLine<double>, 2> wetDelay_;
    static constexpr std::uint32_t cycle_ = 1u << 23;
    // Measured at raw Patch Volume 123 from the TI2 shaper input bus.
    static constexpr double modernBusScale_ = .30545;
    static constexpr double digitalInputScale_ = .28;
    static constexpr double bitReducerInputScale_ = 2.0 * digitalInputScale_;
    std::uint32_t phase_ = 0, step_ = cycle_;
    bool modernRateStarted_=false;
    unsigned type_ = 0;
    double rate_ = 48000.0, highCutHz_ = 20.0, shaperDelay_ = 0.0, rectifierLow_ = 1.0, rectifierHigh_ = 1.0;
    double lastDrive_ = -1.0, b0_ = 0.0, b1_ = 0.0, a1_ = 0.0;
    double preGain_ = 1.0, postGain_ = 1.0, shapeAmount_ = 1.0;
    bool cutActive_ = false;
    double cutB0_ = 0.0, cutA1_ = 0.0, cutA2_ = 0.0;
};
} // namespace virion::ti2
