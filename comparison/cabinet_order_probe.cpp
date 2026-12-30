// TI-specific original-output -> existing Cabinet prediction adapter.
// No file/transport framework or alternative filter implementation.
#include "virion/extended_effects.hpp"
#include <cstddef>

extern "C" void virionCabinetPrediction(const float* input,float* output,
                                        std::size_t frames,double rate,
                                        double amount,double tuneHz) {
    virion::ExtendedEffects cabinet;
    cabinet.prepare(rate);
    cabinet.setTICabinetProfile(true);
    virion::EffectsSettings settings;
    settings.characterEnabled=true;
    settings.characterType=8;
    settings.characterAmount=amount;
    settings.characterTuneHz=tuneHz;
    cabinet.setSettings(settings,120.);
    for(std::size_t frame=0;frame<frames;++frame) {
        const auto next=cabinet.processTICharacter({input[2*frame],input[2*frame+1]});
        output[2*frame]=static_cast<float>(next.left);
        output[2*frame+1]=static_cast<float>(next.right);
    }
}
