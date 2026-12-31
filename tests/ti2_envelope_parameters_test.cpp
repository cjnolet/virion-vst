#include "virion/ti2_envelope_parameters.hpp"
#include "../desktop/DesktopParameters.hpp"
#include "virion/patch_equal.hpp"
#include <cassert>

int main() {
    using namespace virion;
    Patch patch;
    patch.ti2OriginalParameters.present=true;
    patch.ti2OriginalParameters.values.fill(17);
    patch.amplitude={.01,.2,.75,.8};
    patch.filterEnvelope={.03,.4,.5,1.};
    for(bool amplitude:{false,true}) {
        std::array<unsigned,5> migrated{};
        for(unsigned stage=0;stage<5;++stage)migrated[stage]=ti2::envelopeParameter(patch,amplitude,stage);
        assert(ti2::setEnvelopeParameter(patch,amplitude,0,99));
        for(unsigned stage=1;stage<5;++stage)assert(ti2::envelopeParameter(patch,amplitude,stage)==migrated[stage]);
        for(unsigned stage=0;stage<5;++stage)for(unsigned byte=0;byte<128;++byte) {
            const auto before=patch;
            assert(ti2::setEnvelopeParameter(patch,amplitude,stage,byte));
            assert(ti2::envelopeParameter(patch,amplitude,stage)==byte);
            const unsigned ordinal=(amplitude?59:54)+stage;
            assert(patch.ti2OriginalParameters.read(ordinal)==byte);
            for(unsigned i=0;i<512;++i)if(i!=ordinal)
                assert(patch.ti2OriginalParameters.values[i]==before.ti2OriginalParameters.values[i]);
            for(unsigned i=0;i<5;++i)if(i!=stage)
                assert(ti2::envelopeParameter(patch,amplitude,i)==ti2::envelopeParameter(before,amplitude,i));
        }
    }
    const auto before=patch;
    assert(!ti2::setEnvelopeParameter(patch,true,5,0));
    assert(!ti2::setEnvelopeParameter(patch,false,0,128));
    assert(samePatch(before,patch));
    Patch portable;
    assert(ti2::setEnvelopeParameter(portable,true,0,127));
    assert(!portable.ti2OriginalParameters.present);
    for(unsigned raw=0;raw<128;++raw) {
        const auto source=patch.ti2OriginalParameters.values;
        assert(ti2::setAmplitudeVelocityParameter(patch,raw));
        assert(ti2::amplitudeVelocityParameter(patch)==raw);
        assert(patch.ti2AmplitudeVelocityDepth==raw && patch.ti2OriginalParameters.read(188)==raw);
        assert(patch.amplitudeVelocityAmount==(int(raw)-64)/64.);
        for(unsigned i=0;i<512;++i)if(i!=188)assert(patch.ti2OriginalParameters.values[i]==source[i]);
    }
    const auto velocityBefore=patch;
    assert(!ti2::setAmplitudeVelocityParameter(patch,128) && samePatch(velocityBefore,patch));
    portable.amplitudeVelocityAmount=0.;assert(ti2::amplitudeVelocityParameter(portable)==64);
    portable.amplitudeVelocityAmount=-1.;assert(ti2::amplitudeVelocityParameter(portable)==0);
    portable.amplitudeVelocityAmount=1.;assert(ti2::amplitudeVelocityParameter(portable)==127);
    for(unsigned id=40;id<=47;++id) {
        const auto* control=desktop::findParameter(id);
        assert(control && control->minimum==0 && control->maximum==127 && control->steps==127);
        constexpr unsigned offsets[]{0,1,2,4};
        assert(control->ti2OriginalOrdinal==int((id<44?59:54)+offsets[(id-40)%4]));
        for(unsigned byte=0;byte<128;++byte) {
            assert(desktop::setParameter(patch,id,byte/127.));
            assert(control->read(patch)==byte);
            assert(std::abs(desktop::getParameter(patch,id)-byte/127.)<1e-14);
        }
    }
    const auto* phaser=desktop::findParameter(75);
    assert(phaser && phaser->ti2OriginalOrdinal==213 && phaser->steps==127 && phaser->maximum==127);
    for(unsigned raw=0;raw<128;++raw) {
        assert(desktop::setParameter(patch,75,raw/127.));
        assert(patch.effects.ti2PhaserRawValid && patch.effects.ti2PhaserMixRaw==raw);
        assert(patch.ti2OriginalParameters.values[213]==raw && phaser->read(patch)==raw);
        assert(std::abs(desktop::getParameter(patch,75)-raw/127.)<1e-14);
    }

}
