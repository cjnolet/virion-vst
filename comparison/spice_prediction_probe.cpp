// TI2 insert prediction: original Distortion-Off audio is the controlled input.
#include "virion/ti2_distortion.hpp"
#include "virion/virus_calibration.hpp"
#include "virion/ti2_output_highpass.hpp"
#include <cstddef>
#include <dsp_lab/runtime_filters.hpp>
extern "C" int virionSpicePrediction(const float* input,float* output,std::size_t frames,
                                      unsigned type,unsigned drive,unsigned volume,unsigned outputHighpass,unsigned tone,unsigned treble,unsigned quality,unsigned highcut) {
    virion::ti2::LegacyDistortion effect;
    effect.prepare(48000.0);
    effect.configure(type,std::min(20000.,20.*std::pow(2.,double(highcut)/12.7)),true,(double(tone)-64.)/64.,double(treble)/127.,double(quality));
    if(!effect.enabled())return 1;
    const auto level=virion::virusPatchVolume(volume)/virion::virusPatchVolume(123);
    std::array<double,2> inverseInput{}, inverseOutput{}, priorShaped{}, priorResult{};
    std::array<virion::ti2::OutputHighpass,2> wordHighpass{};
    // Shared resource's canonical S1 high-pass coefficients, supplied by the
    // same frozen resource cohort as the Engine. This is an exploratory
    // de-embedding arm, never a replacement for the raw primary comparison.
    constexpr double b0=4190254.0/4194304.0,b1=-4190255.0/4194304.0,fb=4186206.0/4194304.0;
    for(std::size_t frame=0;frame<frames;++frame) {
        std::array<double,2> incoming{input[2*frame]/level,input[2*frame+1]/level};
        if(outputHighpass)for(unsigned ch=0;ch<2;++ch) {
            const auto y=incoming[ch];
            incoming[ch]=(y-fb*inverseOutput[ch]-b1*inverseInput[ch])/b0;
            inverseInput[ch]=incoming[ch];inverseOutput[ch]=y;
        }
        auto wet=effect.process(incoming,1.0+19.0*drive/127.0);
        for(unsigned ch=0;ch<2;++ch) {
            if(outputHighpass==2) {
                // Declared supplementary original-word-domain observation.
                // Retain the existing bus calibration; do not fit its scale.
                constexpr double busScale=.30545;
                const auto word=int32_t(std::clamp(std::llround(wet[ch]*busScale*8388608.),-8388608LL,8388607LL));
                wet[ch]=wordHighpass[ch].sample({4190254,-4190255,4186206},word)/(8388608.*busScale);
            } else if(outputHighpass) {
                const auto next=dsp_lab::runtime::biquadValue<dsp_lab::runtime::BiquadArithmetic::sequential>(
                    wet[ch],b0,b1,0.0,-fb,0.0,priorShaped[ch],0.0,priorResult[ch],0.0);
                priorShaped[ch]=wet[ch];priorResult[ch]=next;wet[ch]=next;
            }
            output[2*frame+ch]=static_cast<float>(wet[ch]*level);
        }
    }
    return 0;
}
