#include "virion/effects.hpp"
#include "allocation_probe.hpp"
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>

namespace {
using namespace virion;
using Audio = std::array<Stereo, 3001>;
void check(bool value, const char* message) {
    if (!value) { std::cerr << "FAIL: " << message << '\n'; std::exit(1); }
}
bool near(double a, double b) { return std::abs(a-b) < 1e-13; }
struct Case {
    unsigned mode = 2;
    bool imported = true, curve = false;
    double mix = 1, feedback = 0, bandwidth = 20;
    Stereo input{.25, .125};
};
EffectsSettings settings(const Case& c) {
    EffectsSettings s;
    s.expanded = false;
    s.chorusMix = s.reverbMix = s.distortionMix = s.phaserMix = 0;
    s.delayMode = static_cast<std::uint8_t>(c.mode);
    s.delayType = 0; s.delaySeconds = .02; s.delaySync = false;
    s.delayMix = c.mix; s.delayFeedback = c.feedback;
    s.delayModDepthMs = s.delayColor = 0;
    s.delayBandwidthHz = c.bandwidth;
    return s;
}
Audio pulse(const Case& c) {
    Effects fx;
    fx.prepare(48000);
    std::array<std::int32_t,33> curve{};
    for (unsigned i=0; i<curve.size(); ++i) curve[i]=std::int32_t(i*i*8191);
    fx.setTI2SendCurve(c.curve ? &curve : nullptr, true, false);
    fx.setSettings(settings(c), 120, true, c.imported);
    Audio result{};
    allocation_probe::allocations=0; allocation_probe::trackAllocations=true;
    for (std::size_t i=0; i<result.size(); ++i)
        result[i]=fx.process(i==0 ? c.input : Stereo{});
    allocation_probe::trackAllocations=false;
    check(!allocation_probe::allocations, "Classic pulse processing allocates nothing");
    for (const auto frame : result)
        check(std::isfinite(frame.left) && std::isfinite(frame.right), "finite Classic pulse");
    return result;
}
void same(const Audio& a, const Audio& b, const char* message) {
    for (std::size_t i=0; i<a.size(); ++i)
        check(a[i].left==b[i].left && a[i].right==b[i].right, message);
}
}

int main() {
    Case c;
    const auto ratio=pulse(c);
    for (unsigned i=0; i<ratio.size(); ++i) {
        check(near(ratio[i].left, i==960 ? .1875 : 0), "2:1 left tap reads the mono input at full delay");
        check(near(ratio[i].right, i==480 ? .1875 : 0), "2:1 right tap reads the same mono input at half delay");
    }
    c.mode=1;
    const auto simple=pulse(c);
    for (unsigned i=0; i<simple.size(); ++i)
        check(near(simple[i].left, i==960 ? .1875 : 0) &&
              near(simple[i].right, i==960 ? .1875 : 0), "Simple delay returns dual mono");

    c.mode=2; c.input={.25,-.25};
    const auto cancelled=pulse(c);
    for (auto frame : cancelled)
        check(frame.left==0 && frame.right==0, "opposite-polarity input cancels in the mono send");
    c=Case{}; c.imported=false;
    const auto native=pulse(c);
    check(native[480].left==0 && native[480].right==0 &&
          near(native[960].left,.25) && near(native[960].right,.125),
          "native-authored fallback keeps its existing stereo timing");

    c=Case{}; c.input={.25,0}; c.feedback=.95*(64./127.);
    for (unsigned mode : {1u,2u}) {
        c.mode=mode;
        const auto feedback=pulse(c);
        check(near(feedback[960].left,.125) && near(feedback[1920].left,.0625) &&
              near(feedback[2880].left,.03125), "raw64 feedback halves each full-delay cycle");
        if (mode==1)
            check(near(feedback[960].right,.125) && near(feedback[1920].right,.0625),
                  "Simple delay shares the mono feedback history");
        else
            check(near(feedback[480].right,.125) && near(feedback[1440].right,.0625) &&
                  near(feedback[2400].right,.03125), "2:1 reads offset taps from the long feedback cycle");
    }
    for (unsigned raw : {19u,55u,95u,123u}) {
        c=Case{}; c.curve=true; c.mix=raw/127.; c.mode=1;
        const auto first=pulse(c);
        c.mode=2;
        const auto second=pulse(c);
        check(first[960].right==second[480].right,
              "Simple and 2:1 use the same nonlinear TI send response");
        check(first[0].left==second[0].left && first[0].right==second[0].right,
              "Simple and 2:1 use the same dry send weight");
    }
    c=Case{}; c.curve=true;
    const auto narrow=pulse(c);
    c.bandwidth=18000;
    same(narrow,pulse(c),"inactive tape bandwidth cannot change ordinary Classic 2:1");
    c.mix=0;
    const auto off=pulse(c);
    check(off[0].left==c.input.left && off[0].right==c.input.right,
          "zero send retains exact dry stereo");
    for (unsigned i=1; i<off.size(); ++i)
        check(off[i].left==0 && off[i].right==0, "zero send has no new tail");

    Effects a,b;
    a.prepare(48000); b.prepare(48000);
    c=Case{}; c.feedback=.95*(64./127.);
    auto active=settings(c), previous=active; previous.delayMode=1;
    a.setSettings(active,120,true,true); b.setSettings(previous,120,true,true);
    allocation_probe::allocations=0; allocation_probe::trackAllocations=true;
    for (unsigned i=0; i<3001; ++i) {
        if (i==600) b.setSettings(active,120,true,true);
        const auto input=i==0 ? c.input : Stereo{};
        const auto x=a.process(input), y=b.process(input);
        if (i>=600) check(x.left==y.left && x.right==y.right,
                          "changing Simple to 2:1 retains the common mono feedback history");
    }
    allocation_probe::trackAllocations=false;
    check(!allocation_probe::allocations,"held Classic mode edit allocates nothing");
    std::cout << "PASS: imported Classic mono send, 2:1 timing, Q7 feedback, shared send curve, profile nulls and allocation-free held edits\n";
}
