#include "virion/ti2_pitch_parameters.hpp"
#include "virion/preset_io.hpp"
#include "virion/patch_equal.hpp"
#include "../desktop/DesktopParameters.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>

namespace {
void check(bool good,const char* message) {
    if(!good) {std::cerr<<"FAIL "<<message<<'\n';std::exit(1);}
}
}
int main() {
    using namespace virion;
    namespace pp=ti2::pitch_parameters;
    using Axis=pp::Axis;
    Patch original;
    original.ti2PitchControls=true;original.ti2UnisonMix=true;
    original.ti2CoarseRaw={{13,117}};original.ti2FineRaw=127;
    original.ti2TransposeRaw=35;original.ti2UnisonDetuneRaw=121;
    original.ti2PanRaw=0;original.ti2UnisonSpreadRaw=127;
    original.ti2OriginalParameters.present=true;
    original.ti2OriginalParameters.values.fill(42);
    original.ti2OriginalParameters.values[171]=99;
    original.ti2OriginalParameters.values[339]=original.modulationEnvelopeSlopes[0];
    original.ti2OriginalParameters.values[344]=original.modulationEnvelopeSlopes[1];
    std::size_t checks=0;
    for(unsigned transpose=0;transpose<128;++transpose)for(unsigned axis=0;axis<pp::ordinals.size();++axis)
        for(unsigned raw=0;raw<128;++raw) {
            auto patch=original;
            check(pp::setParameter(patch,Axis::transpose,transpose),"transpose accepted");
            const auto before=patch;
            check(pp::setParameter(patch,Axis(axis),raw),"native coordinate accepted");
            check(pp::parameter(patch,Axis(axis))==raw,"all native coordinates remain distinct");
            const auto canonical=patch.ti2OriginalParameters.values;
            check(canonical[pp::ordinals[axis]]==raw,"authored byte synchronized");
            for(unsigned i=0;i<canonical.size();++i)if(i!=pp::ordinals[axis])
                check(canonical[i]==before.ti2OriginalParameters.values[i],"unrelated original byte preserved");
            const int shift=int(patch.ti2TransposeRaw)-64;
            check(patch.oscillator1Semitones==int(patch.ti2CoarseRaw[0])-64+shift,"first coarse is independent of transpose");
            check(patch.oscillator2Semitones==int(patch.ti2CoarseRaw[1])-64+shift,"second coarse is independent of transpose");
            check(patch.oscillator3Semitones==int(canonical[171])-64+shift,"third coarse is independent of transpose");
            const auto sanitized=virion::sanitized(patch,48000.);
            check(sanitized.oscillator1Semitones==patch.oscillator1Semitones &&
                  sanitized.oscillator2Semitones==patch.oscillator2Semitones &&
                  sanitized.oscillator3Semitones==patch.oscillator3Semitones,"native combined tuning is not clipped by portable ranges");
            checks+=8;
        }
    constexpr std::array<std::pair<unsigned,Axis>,6> desktopAxes{{
        {2,Axis::panorama},{15,Axis::coarse1},{16,Axis::coarse2},
        {17,Axis::fine},{61,Axis::unisonDetune},{62,Axis::unisonSpread}}};
    for(const auto& [id,axis]:desktopAxes)for(unsigned raw=0;raw<128;++raw) {
        auto patch=original;
        const auto* control=desktop::findParameter(id);
        check(control && control->steps==127 && control->minimum==0 && control->maximum==127,"desktop native domain");
        check(control->ti2CoordinateOrdinal==int(pp::ordinals[unsigned(axis)]) && control->ti2OriginalOrdinal==-1,
              "coordinate evidence does not invent a backend guard");
        check(desktop::setParameter(patch,id,raw/127.),"desktop edit accepted");
        check(pp::parameter(patch,axis)==raw && control->read(patch)==raw,"desktop exact endpoint and interior readback");
        check(std::abs(desktop::getParameter(patch,id)-raw/127.)<1e-15,"desktop normalized readback");
        checks+=5;
    }
    auto invalid=original;
    check(!pp::setParameter(invalid,Axis::coarse1,128) && samePatch(invalid,original),"out-of-range edit is atomic");
    check(!pp::setParameter(invalid,Axis(8),64) && samePatch(invalid,original),"unknown axis is atomic");
    Patch legacy;
    legacy.oscillator1Semitones=-12;legacy.oscillator2Semitones=7;
    legacy.detuneCents=100.;legacy.unisonDetuneCents=0.;legacy.pan=1.;legacy.unisonStereoSpread=0.;
    check(pp::setParameter(legacy,Axis::transpose,127),"legacy enters native coordinate mode");
    check(legacy.ti2CoarseRaw[0]==52 && legacy.ti2CoarseRaw[1]==71 && legacy.ti2FineRaw==127,
          "legacy migration happens before the new transpose");
    check(!legacy.ti2OriginalParameters.present,"legacy migration does not manufacture an original Single");
    for(unsigned raw:{0u,127u}) {
        auto patch=original;
        for(unsigned axis=0;axis<pp::ordinals.size();++axis)check(pp::setParameter(patch,Axis(axis),raw),"serialization input");
        std::stringstream stream;
        check(savePreset(stream,patch),"native coordinates serialize");
        Patch recalled;
        check(loadPreset(stream,recalled),"native coordinates reload");
        check(samePatch(patch,recalled),"native coordinates and full combined pitch survive state recall");
    }
    allocation_probe::allocations=0;
    allocation_probe::trackAllocations=true;
    auto realtime=original;
    for(unsigned raw=0;raw<128;++raw)for(unsigned axis=0;axis<pp::ordinals.size();++axis)
        pp::setParameter(realtime,Axis(axis),raw);
    allocation_probe::trackAllocations=false;
    check(allocation_probe::allocations==0,"live coordinate edits allocate nothing");
    std::cout<<"PASS TI2 pitch coordinates, independent transpose, original-byte isolation, desktop endpoints, state and no allocations: "<<checks<<" checks\n";
}
