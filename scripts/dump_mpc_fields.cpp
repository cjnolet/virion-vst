// Build-time inspection only: enumerate every serializable native patch field.
#include "../include/virion/preset_io.hpp"
#include "../include/virion/virus_sysex.hpp"
#include "../include/virion/ti2_live_parameter_bindings.hpp"
#include "../desktop/DesktopParameters.hpp"
#include <fstream>
#include <iostream>
#include <iomanip>
#include <type_traits>

template<class T> const char* choices() {
    using namespace virion;
    if constexpr(std::is_same_v<T,KeyMode>)return "Poly|Mono 1|Mono 2|Mono 3 (Legato)|Mono 4 (Legato)|Hold";
    if constexpr(std::is_same_v<T,Oscillator3Routing>)return "Legacy|Off|Slave|Classic";
    if constexpr(std::is_same_v<T,MatrixMode>)return "Automatic|TI|Native";
    if constexpr(std::is_same_v<T,Waveform>)return "Sine|Saw|Pulse|Triangle|Wavetable|Classic";
    if constexpr(std::is_same_v<T,FilterMode>)return "LP12|LP24|HP12|HP24|Bandpass|Notch|Bypass|Analog 1 Pole|Analog 2 Pole|Analog 3 Pole|Analog 4 Pole";
    if constexpr(std::is_same_v<T,FilterRouting>)return "Serial 4|Parallel 4|Serial 6|Split (approx)";
    if constexpr(std::is_same_v<T,SubWaveform>)return "Sine|Square|Triangle";
    if constexpr(std::is_same_v<T,FmMode>)return "Off|Linear|Exponential";
    if constexpr(std::is_same_v<T,UnisonCount>)return "1|2|3|4|5|6|7|8";
    if constexpr(std::is_same_v<T,ArpMode>)return "Off|Up|Down|Up Down|As Played|Random|Chord|Matrix";
    if constexpr(std::is_same_v<T,LfoWave>)return "Sine|Triangle|Saw|Square|Sample Hold";
    if constexpr(std::is_same_v<T,ModSource>)return "Off|LFO 1|LFO 2|Filter Env|Mod Env 1|Mod Env 2|Velocity|Key|Mod Wheel|Aftertouch|Amp Env|Arp Input";
    if constexpr(std::is_same_v<T,ModDestination>)return "Pitch|Cutoff 1|Cutoff 2|Pulse Width (legacy)|Osc Mix|Amplitude|Pan|WT Position 1|WT Position 2|Off|Classic Shape 1|Classic Shape 2|Off|Off";
    return "";
}
int main(int argc,char** argv) {
    if(argc==2 && std::string(argv[1])=="--ti2-byte-bindings") {
        std::cout<<"[";bool first=true;
        for(const auto& binding:virion::ti2::live_controls::parameterBindings) {
            if(!first)std::cout<<',';first=false;
            std::cout<<"{\"id\":"<<std::quoted(std::string(binding.id))<<",\"ordinal\":"<<binding.ordinal
                <<",\"min\":"<<binding.minimum<<",\"max\":"<<binding.maximum<<",\"offset\":"<<binding.offset<<'}';
        }
        std::cout<<"]\n";return 0;
    }
    if(argc==2 && std::string(argv[1])=="--desktop-controls") {
        std::cout<<"[";bool first=true;
        for(const auto& parameter:virion::desktop::parameters) {
            if(!first)std::cout<<',';first=false;
            std::cout<<"{\"id\":"<<parameter.id<<",\"name\":"<<std::quoted(parameter.title)
                <<",\"min\":"<<parameter.minimum<<",\"max\":"<<parameter.maximum<<",\"steps\":"<<parameter.steps
                <<",\"unit\":"<<std::quoted(parameter.units)<<",\"legacy_storage_only\":"<<(parameter.legacyStorageOnly?"true":"false")
                <<",\"native_enforced_ordinal\":"<<parameter.ti2OriginalOrdinal
                <<",\"original_coordinate_ordinal\":"<<(parameter.ti2CoordinateOrdinal>=0?
                    parameter.ti2CoordinateOrdinal:parameter.ti2OriginalOrdinal)<<'}';
        }
        std::cout<<"]\n";return 0;
    }
    if(argc==3 && std::string(argv[1])=="--presets") {
        std::cout<<"[";bool first=true;
        for(int bank=1;bank<=2;++bank) {
            std::ifstream input(std::string(argv[2])+"/EDM-Soundbank-"+std::to_string(bank)+".mid",std::ios::binary);
            virion::VirusBank data;if(!virion::loadVirusBank(input,data)||data.patches.size()!=128)return 1;
            for(size_t i=0;i<data.patches.size();++i) {
                if(!first)std::cout<<',';first=false;
                char prefix[16];std::snprintf(prefix,sizeof(prefix),"%d:%03u ",bank,unsigned(i+1));
                std::cout<<"{\"name\":"<<std::quoted(std::string(prefix)+data.patches[i].name())<<",\"categories\":["<<int(data.patches[i].parameters[251])<<','<<int(data.patches[i].parameters[252])<<"]}";
            }
        }
        std::cout<<"]\n";return 0;
    }
    virion::Patch patch;patch.arpeggiator.pattern=0;
    std::cout << "[\n";bool first=true;
    virion::detail::visitPatch(patch,[&](const auto& name,const auto& field) {
        using T=std::decay_t<decltype(field)>;
        if(!first)std::cout << ",\n";first=false;
        std::string labels=choices<T>();
        std::cout << "{\"field\":" << std::quoted(std::string(name))
          << ",\"default\":" << std::setprecision(17) << double(field)
          << ",\"kind\":" << std::quoted(std::is_same_v<T,bool>?"bool":std::is_enum_v<T>?"choice":std::is_integral_v<T>?"int":"float")
          << ",\"choices\":" << std::quoted(labels);
        if constexpr(std::is_same_v<T,virion::ModDestination>) {
            using virion::ModDestination;
            std::cout << ",\"menuValues\":[";
            for(int value=0;value<=int(ModDestination::none);++value) {
                const auto destination=ModDestination(value);
                // Older native patches can route pulse width to both oscillators.
                // The TI picker offers the oscillator-specific destinations.
                if(!virion::hasNativeMatrixDestination(destination) || destination==ModDestination::pulseWidth)continue;
                if(value)std::cout << ',';
                std::cout << value;
            }
            std::cout << ']';
        }
        std::cout << '}';
    });
    std::cout << "\n]\n";
}
