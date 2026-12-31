#include "../include/virion/engine.hpp"
#include "../include/virion/preset_io.hpp"
#include "../mpc/Virion/src/Visuals.hpp"
#include <iostream>
#include <fstream>
#include <memory>
#include <cstdlib>
#include <sstream>

namespace {
void check(bool value,const char* text){if(!value){std::cerr<<"FAIL: "<<text<<'\n';std::exit(1);}}
double idealImpulse(const std::array<int32_t,10>& c,double frequency,double rate,unsigned frames=262144) {
    std::array<double,2> input{},first{},output{};
    const auto rotation=std::polar(1.0,-2*virion::pi*frequency/rate);
    std::complex<double> phase=1,sum=0;
    for(unsigned n=0;n<frames;++n) {
        const double x=n==0?1:0;
        const double middle=(c[0]*x+c[1]*input[0]+c[2]*input[1]+c[3]*first[0]+c[4]*first[1])/4194304.0;
        const double y=(c[5]*middle+c[6]*first[0]+c[7]*first[1]+c[8]*output[0]+c[9]*output[1])/4194304.0;
        input={x,input[0]};first={middle,first[0]};output={y,output[0]};
        sum+=y*phase;phase*=rotation;
    }
    return std::abs(sum);
}
double nativeImpulse(virion::Filter filter,virion::FilterMode mode,double frequency,double rate,double amplitude,unsigned frames=32768) {
    const auto rotation=std::polar(1.0,-2*virion::pi*frequency/rate);
    std::complex<double> phase=1,sum=0;
    for(unsigned n=0;n<frames;++n){sum+=filter.process(n==0?amplitude:0,mode)*phase/amplitude;phase*=rotation;}
    return std::abs(sum);
}
std::array<int32_t,10> resonantLowpass(double frequency,double q,double rate) {
    const double angle=2*virion::pi*frequency/rate,alpha=std::sin(angle)/(2*q),scale=4194304.0/(1+alpha);
    return {int32_t(std::llround((1-std::cos(angle))*.5*scale)),int32_t(std::llround((1-std::cos(angle))*scale)),int32_t(std::llround((1-std::cos(angle))*.5*scale)),
        int32_t(std::llround(2*std::cos(angle)*scale)),int32_t(std::llround(-(1-alpha)*scale)),4194304,0,0,0,0};
}
double analogLinearImpulse(const virion::ti2::AnalogCoefficients& c,unsigned poles,double frequency,double rate) {
    // Independent time recurrence of the existing shaper's zero-level slope.
    // No matrix or frequency-domain algebra from the display is reused.
    std::array<double,5> state{};
    const auto step=[&](double x) {
        state[1]=(c.input*x-c.feedback*state[4]+c.retain*state[1])/8388608.0;
        const double shaped=state[1]*(c.drive/128.0);
        state[2]=(c.retain*state[2]+c.coupling*shaped)/8388608.0;
        state[3]=(c.retain*state[3]+c.g*state[2])/8388608.0;
        state[4]=(c.retain*state[4]+c.g*state[3])/8388608.0;
        return poles==1?shaped*(c.onePoleGain/8388608.0):state[poles];
    };
    const auto rotation=std::polar(1.0,-2*virion::pi*frequency/rate);
    std::complex<double> phase=1,sum=0;
    for(unsigned n=0;n<65536;++n) {
        const double x=n==0?1:0;
        step((x+state[0])*.5);const double y=step(x);state[0]=x;
        sum+=y*phase;phase*=rotation;
    }
    return std::abs(sum);
}

void filterViewportEdges(const virion::ti2::FilterTables* tables=nullptr) {
    using namespace virion;
    using namespace virion_visual;
    if(tables && !tables->hasFullVoiceSaturation)return;
    auto engine=std::make_unique<Engine>();
    if(tables)check(engine->setTI2FilterTables(*tables),"the viewport test uses the production coefficient tables");
    constexpr int segments=filterPoints;
    constexpr int previewFineStart=216, previewCoarseStride=12, previewFineStride=6;
    constexpr std::array cutoffs{20.,18000.,20480.};
    for(const double rate:{44100.,48000.}) {
        const auto frequency=[&](int point){return filterResponseFrequency(point,segments,rate);};
        check(frequency(0)>0 && frequency(0)<=5 && frequency(segments)>20480 && frequency(segments)<rate*.5,
              "the chart extends beyond both cutoff endpoints without exceeding Nyquist");
        check(frequency(segments*15/16)>18000,
              "the upper cutoff has room left for its visible roll-off");
        constexpr double step=1e-5;
        const auto logFrequency=[&](double x){return std::log(filterResponseFrequencyAt(x,rate));};
        const double atKnee=logFrequency(filterAxisKnee);
        check(std::abs(((logFrequency(filterAxisKnee+step)-atKnee)-
                        (atKnee-logFrequency(filterAxisKnee-step)))/step)<.001,
              "frequency spacing changes smoothly into the upper chart");
        for(int point=1;point<=segments;++point) {
            const double ratio=frequency(point)/frequency(point-1);
            check(ratio>1,"frequency increases across the entire filter display");
            if(point<=segments*filterAxisKnee)
                check(std::abs(ratio-frequency(1)/frequency(0))<1e-12,
                      "equal octaves use equal space through the main plot");
        }

        for(size_t index=0;index<(tables?cutoffs.size():cutoffs.size()-1);++index)
        for(const bool highpass:{false,true})
        for(const auto routing:{FilterRouting::serial,FilterRouting::serial6}) {
            Patch patch;
            patch.ti2OscillatorMix=patch.tiModulation.enabled=tables!=nullptr;
            patch.filter1Mode=highpass?FilterMode::highpass12:FilterMode::lowpass12;
            patch.filter2Mode=FilterMode::lowpass12;
            patch.filterRouting=routing;
            patch.cutoffHz=cutoffs[index];
            patch.resonanceQ=.707;
            const auto model=engine->staticFilterDisplay(engine->settledFilterDisplay(patch,rate),0,rate);
            Filter filter;
            const bool configured=engine->configureStaticFilter(filter,model);
            check(configured==(tables!=nullptr),"viewport probes use the intended portable or TI2 backend");
            const ConfiguredFilterResponse nativeResponse(filter,model.mode,rate);
            const auto level=[&](int point) {
                const double hz=frequency(point);
                const double gain=configured?nativeResponse(hz):
                    response(model.mode,model.cutoff,model.resonance,hz,rate,model.cascade);
                return 20*std::log10(std::max(1e-12,gain));
            };
            const double pass=level(highpass?segments:0), stop=level(highpass?0:segments);
            check(pass>filterDbMin+20 && pass-stop>15,
                  "at each cutoff extreme the visible passband and opposite stopband remain distinct");
            // Six-point sampling in the upper preview band must carry an
            // actual transition above the clipped dB floor before the edge.
            bool transition=false;
            for(int point=previewCoarseStride;point<segments;
                point+=point<previewFineStart?previewCoarseStride:previewFineStride) {
                const double db=level(point);
                if(db>filterDbMin+2 && db<pass-3)transition=true;
            }
            check(transition,"the preview samples retain a visible filter shoulder inside the plot");
        }
    }
}

void filterMotionExtrema() {
    using namespace virion;
    using namespace virion_visual;
    constexpr auto bins=[] {
        std::array<int,31> result{};
        size_t index=0;
        for(int bin=0;bin<216;bin+=12)result[index++]=bin;
        for(int bin=216;bin<=filterPoints;bin+=6)result[index++]=bin;
        return result;
    }();
    for(const double rate:{44100.,48000.})for(const bool notch:{false,true}) {
        const auto mode=notch?FilterMode::notch:FilterMode::lowpass24;
        const double cutoff=filterResponseFrequency(150,filterPoints,rate);
        const auto level=[&](double bin) {
            const double hz=filterResponseFrequencyAt(bin/filterPoints,rate);
            return filterResponseLevel(response(mode,cutoff,notch?3.:10.,hz,rate));
        };
        std::array<double,bins.size()> samples{};
        for(size_t i=0;i<bins.size();++i)samples[i]=level(bins[i]);
        const auto extreme=[&]{return notch?*std::min_element(samples.begin(),samples.end()):
                                          *std::max_element(samples.begin(),samples.end());};
        const double before=extreme();
        unsigned probes=0;
        refineFilterMotion(samples,bins,notch,[&](double bin){++probes;return level(bin);});
        const double after=extreme(),range=filterDbMax-filterDbMin;
        check(probes>0 && probes<=10,"the motion view bounds its extra response evaluations");
        check((notch?before-after:after-before)*range>6.,
              "narrow peaks and notches stay visible between moving preview bins");
        if(!notch)check(std::abs(after-level(150))*range<2.,
                        "a moving LP24 resonance retains its measured peak height");
    }
}

void effectiveFilterSlopes(const virion::ti2::FilterTables* tables=nullptr) {
    using namespace virion;
    if(tables && !tables->hasFullVoiceSaturation)return;
    auto engine=std::make_unique<Engine>();
    if(tables)check(engine->setTI2FilterTables(*tables),"the slope test loads the production TI2 coefficient resource");

    const auto responseIndex=virion_visual::filterResponseIndex;
    check(responseIndex(FilterMode::bandpass,false,false)==4 &&
          responseIndex(FilterMode::bandpass,true,true)==11 &&
          responseIndex(FilterMode::notch,false,false)==5 &&
          responseIndex(FilterMode::notch,true,true)==12 &&
          responseIndex(FilterMode::bypass,true,false)==6,
          "band-pass and notch reflect the actual cascade while bypass remains bypass");
    for(unsigned poles=1;poles<=4;++poles) {
        const auto mode=FilterMode(unsigned(FilterMode::analog1)+poles-1);
        check(responseIndex(mode,true,true)==int(mode) && responseIndex(mode,false,false)==13,
              "analog response reports its own pole tap or unavailable resources");
    }

    struct Probe {
        FilterMode shallow,deep;
        double cutoff,stopbandFrequency;
        bool highpass;
    };
    const std::array<Probe,2> probes{{
        {FilterMode::lowpass12,FilterMode::lowpass24,1000.,2500.,false},
        {FilterMode::highpass12,FilterMode::highpass24,1200.,400.,true},
    }};
    for(const double rate:{44100.,48000.})for(const auto& probe:probes) {
        Patch patch;
        patch.ti2OscillatorMix=patch.tiModulation.enabled=tables!=nullptr;
        patch.filterCutoffLink=false;
        patch.cutoffHz=patch.cutoff2Hz=probe.cutoff;
        patch.resonanceQ=patch.resonance2Q=.707;
        const auto compare=[&](FilterMode stored,FilterRouting routing,unsigned which,FilterMode shownMode,
                               std::uint8_t overrides=0) {
            patch.filterRouting=routing;
            patch.filter1Mode=patch.filter2Mode=stored;
            patch.filterSlopeOverrides=overrides;
            const auto settled=engine->settledFilterDisplay(patch,rate);
            const auto model=engine->staticFilterDisplay(settled,which,rate);
            check(model.recovered==(tables!=nullptr),"portable and routed TI2 slope probes use their intended engine backend");
            check(responseIndex(model.mode,model.cascade,model.recovered)==int(shownMode),
                  "the slope shown for a filter agrees with its effective engine mode and cascade");

            Filter filter;
            const bool configured=engine->configureStaticFilter(filter,model);
            std::array<int32_t,10> coefficients{};
            if(configured) {
                check(filter.recoveredCoefficients(coefficients),"the TI2 slope display has native coefficients");
                const bool cascaded=coefficients[5]!=4194304 ||
                    std::any_of(coefficients.begin()+6,coefficients.end(),[](int32_t word){return word!=0;});
                check(cascaded==(shownMode==probe.deep),"the rendered TI2 stopband uses the expected number of sections");
            } else filter.configure(model.cutoff,model.resonance,rate,model.cascade);
            const virion_visual::ConfiguredFilterResponse nativeResponse(filter,model.mode,rate);
            std::array<double,2> levels{};
            for(size_t bin=0;bin<levels.size();++bin) {
                const double frequency=probe.stopbandFrequency*(1u<<bin);
                const double displayed=configured?nativeResponse(frequency):
                    virion_visual::response(model.mode,model.cutoff,model.resonance,frequency,rate,model.cascade);
                const double independent=configured?idealImpulse(coefficients,frequency,rate,32768):
                    nativeImpulse(filter,model.mode,frequency,rate,1.);
                check(std::abs(displayed-independent)<2e-7*std::max(1.,independent),
                      "both octave probe points agree with the filter's independent time-domain response");
                levels[bin]=20*std::log10(displayed);
            }
            const double shoulder=levels[probe.highpass?1:0];
            check(shoulder>virion_visual::filterDbMin && shoulder<virion_visual::filterDbMax,
                  "the stopband shoulder is visible before the deep attenuation clips at the plot floor");
            const double slope=(probe.highpass?1.:-1.)*(levels[1]-levels[0]);
            const double nominal=shownMode==probe.deep?24.:12.;
            check(std::abs(slope-nominal)<2.5,
                  "the measured stopband changes by approximately its nominal dB per octave");
            return levels;
        };
        if(tables) {
            // The legacy stored shape aliases have the same response in a
            // fixed TI2 route. F1 gains a section through Serial 6, while
            // F2 keeps one even when its gain/resonance coupling changes.
            const auto serial4=compare(probe.shallow,FilterRouting::serial,0,probe.shallow);
            check(serial4==compare(probe.deep,FilterRouting::serial,0,probe.shallow),
                  "stored slope aliases do not override recovered TI2 routing");
            compare(probe.shallow,FilterRouting::serial6,0,probe.deep);
            compare(probe.deep,FilterRouting::serial6,1,probe.shallow);
        } else {
            for(unsigned which=0;which<2;++which) {
                compare(probe.shallow,FilterRouting::serial,which,probe.shallow);
                compare(probe.deep,FilterRouting::serial,which,probe.deep);
            }
            compare(probe.shallow,FilterRouting::serial6,0,probe.deep);
            compare(probe.shallow,FilterRouting::serial6,1,probe.shallow);
        }
        compare(probe.shallow,FilterRouting::serial6,0,probe.shallow,1);
        compare(probe.deep,FilterRouting::serial,0,probe.deep,1);
        compare(probe.deep,FilterRouting::serial6,1,probe.deep,2);
        compare(probe.shallow,FilterRouting::serial6,1,probe.shallow,2);
        compare(probe.shallow,FilterRouting::serial6,0,probe.deep,2);
        compare(probe.deep,FilterRouting::serial,0,tables?probe.shallow:probe.deep,2);
    }
}

void filterSlopePresetState() {
    using namespace virion;
    Patch original;
    original.filterRouting=FilterRouting::serial6;
    original.filter1Mode=FilterMode::lowpass12;
    original.filter2Mode=FilterMode::highpass24;
    auto explicitSlopes=original;
    explicitSlopes.filterSlopeOverrides=3;
    check(!samePatch(original,explicitSlopes),"explicit filter slopes participate in patch identity");

    for(const auto write:{savePreset,saveSparsePreset}) {
        std::ostringstream output;
        check(write(output,explicitSlopes),"explicit filter slopes save in both preset encodings");
        std::istringstream encoded(output.str());
        Patch restored;
        check(loadPreset(encoded,restored) && restored.filterSlopeOverrides==3 &&
              restored.filterRouting==original.filterRouting && restored.filter1Mode==original.filter1Mode &&
              restored.filter2Mode==original.filter2Mode,"preset recall retains each slope and the routing");

        auto withoutOverride=output.str();
        const std::string overrideLine="filterSlopeOverrides 3\n";
        const auto position=withoutOverride.find(overrideLine);
        check(position!=std::string::npos,"the saved preset explicitly stores the filter slope overrides");
        withoutOverride.erase(position,overrideLine.size());
        std::istringstream previous(withoutOverride);
        check(loadPreset(previous,restored) && restored.filterSlopeOverrides==0,
              "presets without an override return to the automatic slope");
    }
}

void configuredResponses(const virion::ti2::FilterTables* tables=nullptr) {
    using namespace virion;
    for(const double rate:{44100.,48000.}) {
        const auto coefficients=resonantLowpass(20,10,rate);
        Filter filter;filter.configureTI2(coefficients);
        for(const double frequency:{20.,20.4,27.,80.,1000.}) {
            const double expected=idealImpulse(coefficients,frequency,rate);
            const double shown=virion_visual::configuredResponse(filter,FilterMode::lowpass12,frequency,rate);
            check(std::abs(shown-expected)<2e-7*std::max(1.0,expected),"direct native clean response matches independent long time recurrence at low cutoff/high Q");
        }
        const double position=20*32768/rate;const unsigned bin=unsigned(position);const double fraction=position-bin;
        const auto complexAt=[&](double frequency) {
            const auto z=std::polar(1.0,-2*pi*frequency/rate);
            return (double(coefficients[0])+double(coefficients[1])*z+double(coefficients[2])*z*z)/
                (4194304.0-double(coefficients[3])*z-double(coefficients[4])*z*z);
        };
        const double chord=std::abs(complexAt(bin*rate/32768)*(1-fraction)+complexAt((bin+1)*rate/32768)*fraction);
        check(20*std::log10(virion_visual::configuredResponse(filter,FilterMode::lowpass12,20,rate)/chord)>1,"native peak display does not inherit the old FFT-bin chord attenuation");
        auto untouched=filter;
        for(unsigned n=0;n<256;++n) {
            (void)virion_visual::configuredResponse(filter,FilterMode::lowpass12,20+n,rate);
            check(filter.process(n==0?.25:0,FilterMode::lowpass12)==untouched.process(n==0?.25:0,FilterMode::lowpass12),"clean response analysis never advances native audio state");
        }
        check(virion_visual::configuredResponse(filter,FilterMode::bypass,1000,rate)==1,"configured bypass response is exactly unity");
        check(virion_visual::configuredResponse(filter,FilterMode::lowpass12,rate,rate)==0,"native response does not extrapolate above Nyquist");
        for(const int drive:{128,256,384})for(const int feedback:{0,524288})for(unsigned poles=1;poles<=4;++poles) {
            ti2::AnalogCoefficients c;c.g=c.input=c.coupling=2097152;c.retain=6291456;c.feedback=feedback;c.drive=drive;c.onePoleGain=6291456;
            const auto mode=FilterMode(unsigned(FilterMode::analog1)+poles-1);
            Filter analog;analog.configureAnalog(c);
            for(const double frequency:{20.,500.,5000.}) {
                const double shown=virion_visual::configuredResponse(analog,mode,frequency,rate);
                const double expected=analogLinearImpulse(c,poles,frequency,rate);
                check(std::abs(shown-expected)<1e-9*std::max(1.0,expected),"analog response matches independent two-substep linearized time recurrence and pole gain");
            }
            auto reference=analog;
            for(unsigned n=0;n<128;++n) {
                (void)virion_visual::configuredResponse(analog,mode,80+n,rate);
                check(analog.process(n==0?.01:0,mode)==reference.process(n==0?.01:0,mode),"analog response analysis never advances ladder/dither state");
            }
            if(drive==256 && feedback==0) {
                Filter clean;clean.configureAnalog(c);
                const double shown=virion_visual::configuredResponse(clean,mode,500,rate);
                const double actual=nativeImpulse(clean,mode,500,rate,1./64);
                check(std::abs(shown-actual)<.03*std::max(1.0,shown),"small finite-level native analog impulse agrees within its rounding/nonlinearity bound");
            }
        }
        ti2::AnalogCoefficients critical;critical.g=critical.input=critical.coupling=4194304;critical.retain=4194304;critical.feedback=8388607;critical.drive=8388607;
        Filter near;near.configureAnalog(critical);
        for(unsigned poles=1;poles<=4;++poles)for(const double frequency:{0.,20.,1000.,rate*.5}) {
            const double shown=virion_visual::configuredResponse(near,FilterMode(unsigned(FilterMode::analog1)+poles-1),frequency,rate);
            check(std::isfinite(shown) && shown>=0 && shown<=1e12,"near-resonant or unstable small-signal display values remain finite and bounded");
        }
        if(tables) {
            for(unsigned mode=0;mode<=10;++mode)for(const double cutoff:{20.,80.,1200.,20480.})for(const double q:{.5,10.})for(const unsigned drive:{0u,64u,127u}) {
                Filter native;configureTI2FilterModel(native,*tables,cutoff,q,FilterMode(mode),mode==0,rate,drive);
                for(const double frequency:{20.,80.,1200.,18000.}) {
                    const double shown=virion_visual::configuredResponse(native,FilterMode(mode),frequency,rate);
                    check(std::isfinite(shown) && shown>=0 && shown<=1e12,"actual-resource static filter sweep remains finite at both rates and all modes/drive/cutoff/Q endpoints");
                }
            }
            for(const auto mode:{FilterMode::lowpass12,FilterMode::lowpass24,FilterMode::highpass12,FilterMode::highpass24,FilterMode::bandpass,FilterMode::notch})for(const bool serial6:{false,true}) {
                Filter native;configureTI2FilterModel(native,*tables,1200,.707,mode,serial6,rate,64);
                for(const double frequency:{100.,1000.,4000.}) {
                    const double shown=virion_visual::configuredResponse(native,mode,frequency,rate);
                    const double actual=nativeImpulse(native,mode,frequency,rate,.5);
                    check(std::abs(shown-actual)<.005*std::max(1.0,shown),"actual recovered clean-filter impulse agrees with coefficient response above its quantization floor");
                }
            }
            for(unsigned poles=1;poles<=4;++poles) {
                const auto mode=FilterMode(unsigned(FilterMode::analog1)+poles-1);
                Filter native;configureTI2FilterModel(native,*tables,1200,.5,mode,false,rate,64);
                for(const double frequency:{80.,1000.,4000.}) {
                    const double shown=virion_visual::configuredResponse(native,mode,frequency,rate);
                    const double expected=analogLinearImpulse(native.analogCoefficients(),poles,frequency,rate);
                    check(std::abs(shown-expected)<1e-7*std::max(1.0,expected),"actual analog coefficients match independent small-signal state impulse at each pole tap");
                }
            }
        }
    }
}
}

int main(int argc,char** argv) {
    configuredResponses();
    effectiveFilterSlopes();
    filterSlopePresetState();
    filterViewportEdges();
    filterMotionExtrema();
    if(argc==2) {
        std::ifstream input(argv[1]);auto tables=std::make_unique<virion::ti2::FilterTables>();
        check(virion::ti2::loadFilterTables(input,*tables) && tables->hasAnalog,"actual filter response resource loads");
        configuredResponses(tables.get());
        effectiveFilterSlopes(tables.get());
        filterViewportEdges(tables.get());
    }
    // Compare the display transfer function with the actual native DSP impulse
    // response, independently of its analytic formula and UI encoding.
    for(const double rate:{44100.,48000.})for(int mode=0;mode<=6;++mode)
    for(const double cutoff:{80.,1200.,16000.})for(const double q:{.5,.707,3.,10.}) {
        virion::Filter filter;filter.configure(cutoff,q,rate);
        std::array<std::complex<double>,4> sum{},phase{},rotation{};
        constexpr std::array<double,4> frequencies{80,800,8000,18000};
        for(size_t f=0;f<frequencies.size();++f){phase[f]=1;rotation[f]=std::polar(1.,-2*virion::pi*frequencies[f]/rate);}
        for(int sample=0;sample<65536;++sample) {
            const double value=filter.process(sample==0?1.:0.,virion::FilterMode(mode));
            for(size_t f=0;f<frequencies.size();++f){sum[f]+=value*phase[f];phase[f]*=rotation[f];}
        }
        for(size_t f=0;f<frequencies.size();++f) {
            const double actual=std::abs(sum[f]);
            const double shown=virion_visual::response(virion::FilterMode(mode),cutoff,q,frequencies[f],rate);
            if(std::abs(actual-shown)>2e-6*std::max(1.,actual)) {
                std::cerr<<"FAIL: filter plot/DSP mismatch: "<<mode<<" cutoff "<<cutoff<<" Q "<<q<<" frequency "<<frequencies[f]<<" shown "<<shown<<" actual "<<actual<<'\n';return 1;
            }
        }
    }
    for(int mode=7;mode<=10;++mode)if(virion_visual::response(virion::FilterMode(mode),1000,1,1000,48000)!=0)return 2;
    const double peak=20*std::log10(virion_visual::response(virion::FilterMode::lowpass24,1000,10,1000,48000));
    if(peak>virion_visual::filterDbMax || peak<39)return 3;
    std::cout<<"PASS: viewport edge shoulders, effective LP/HP slopes, generic and native coefficient responses, low-cutoff peaks, analog taps, state isolation and finite display bounds at 44.1/48 kHz\n";
}
