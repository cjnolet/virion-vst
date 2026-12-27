#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include <iostream>
#include <memory>
#include <filesystem>

static void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
int main(int argc,char** argv) {
    check(argc==3,"candidate and baseline fixture paths are required");
    setenv("MPC_PLUGIN_FOLDER",argv[2],1);
    auto baseline=std::make_unique<Virion>(true);
    // The SDK caches pluginFolder() for the process. Both instances must use
    // this disposable fixture; activate the candidate markers only after the
    // baseline has loaded its resources and captured its profile flags.
    for(const auto* name:{"virion-wavetable-paths.profile","virion-scope-paths.profile"})
        std::filesystem::copy_file(std::filesystem::path(argv[1])/"Content"/name,
            std::filesystem::path(argv[2])/"Content"/name);
    auto subject=std::make_unique<Virion>(true);
    baseline->prepare(48000,128);subject->prepare(48000,128);
    for(auto* plugin:{baseline.get(),subject.get()}) {
        plugin->set(kEngineThreadIndex,0);
    }
    std::array<float,128> al{},ar{},bl{},br{};
    float* a[]{al.data(),ar.data()};float* b[]{bl.data(),br.data()};
    mpc::ProcessContext ctx;ctx.numOutputs=2;ctx.numFrames=128;ctx.sampleRate=48000;
    const auto render=[&](const mpc::MidiEvent* event) {
        ctx.midi=event;ctx.numMidiEvents=event?1:0;
        ctx.outputs=a;baseline->process(ctx);ctx.outputs=b;subject->process(ctx);
        check(al==bl && ar==br,"Path transport must not change either audio channel");
    };
    for(const int type:{0,1,0}) {
        for(auto* plugin:{baseline.get(),subject.get()})
            for(size_t source=0;source<3;++source)plugin->set(kOscillatorTypeParameters[source],float(type));
        for(int attempt=0;attempt<800;++attempt) {
            render(nullptr);
            if(baseline->visualsReady() && subject->visualsReady())break;
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
        check(baseline->visualsReady() && subject->visualsReady(),"both visual frames settle");
        for(int source=0;source<3;++source)for(int point=0;point<96;++point) {
            const int first=virion_native_graph::parameter(source,point);
            const int next=virion_native_graph::parameter(source,point+1);
            check(subject->get(first)==baseline->get(first),"MAIN scalar samples remain identical");
            const int target=kNativeTableParameters[size_t(source)][size_t(point)];
            const float expected=virion_scope_paths::pack(subject->get(first),subject->get(next));
            check(subject->get(target)==expected,"every OSC interval transports both current endpoints");
            std::string text;check(subject->formatValue(target,subject->get(target),text),"Path formatter is enabled");
            check(text.size()<=31 && !text.empty() && text.back()=='z',"Path display is closed and within ABI bounds");
            check(!baseline->formatValue(target,baseline->get(target),text),"ordinary profile retains scalar reference semantics");
        }
        mpc::MidiEvent on{};on.size=3;on.data[0]=0x90;on.data[1]=60;on.data[2]=100;
        double energy=0;
        for(int block=0;block<96;++block) {
            render(block==0?&on:nullptr);
            for(float value:bl){check(std::isfinite(value),"finite audio");energy+=value*value;}
        }
        check(energy>0,"audio equivalence comparison is audible");
    }
    std::cout<<"PASS: Classic/HyperSaw/Classic switches, 288 current interval texts per frame, identical MAIN samples and exact stereo note audio\n";
}
