#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include <filesystem>
#include <iostream>

namespace {
using namespace virion_adaptive_plot;
using namespace std::chrono_literals;
void check(bool condition,const char* message) {
    if(!condition){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}

struct Host {
    Host(bool usePaths):adaptive(usePaths){}
    bool adaptive;
    std::atomic<unsigned> filterUpdates{0},tableUpdates{0},lfoUpdates{0},switches{0};
    std::atomic<int> visibleLayer{0};

    static VstIntPtr callback(AEffect* effect,VstInt32 opcode,VstInt32 index,VstIntPtr,void*,float value) {
        if(opcode==audioMasterVersion)return 2400;
        if(opcode!=audioMasterAutomate || !effect || !effect->user)return 0;
        auto& self=*static_cast<Host*>(effect->user);
        const auto& plugin=*static_cast<Virion*>(effect->object);
        const int canonical=plugin.canonicalHostParameter(index);
        if(canonical<0)return 0;
        if(canonical==kNativeFilterFrameIndex) {
            const int layer=int(std::lround(value*2));
            check(layer!=self.visibleLayer && (!self.adaptive || layer<2),"filter commits flip hidden layers");
            self.visibleLayer.store(layer);
            ++self.switches;
            return 0;
        }
        const auto address=addresses[size_t(canonical)];
        if(self.adaptive && address>=0) {
            std::array<char,33> text;
            text.fill('?');
            effect->dispatcher(effect,effGetParamDisplay,index,0,text.data(),0);
            check(text.back()=='?' && std::find(text.begin(),text.begin()+32,'\0')!=text.begin()+32,
                  "Path output stays inside the display ABI");
            if(address<tableOffset) {
                check((address%filterCarriers)/filterStride!=self.visibleLayer,
                      "Path updates never modify the visible filter bank");
                ++self.filterUpdates;
            } else ++self.tableUpdates;
            return 0;
        }
        if(canonical==virion_native_graph::parameter(5,0) || canonical==virion_native_graph::parameter(6,0))
            ++self.lfoUpdates;
        if(!self.adaptive) {
            const auto& points=virion_native_graph::parameters();
            const auto first=points.begin()+virion_native_graph::offset(3);
            const auto last=points.begin()+virion_native_graph::offset(5);
            for(const auto& bank:kNativeFilterPreviewParameters)
                if(std::find(bank.begin(),bank.end(),canonical)!=bank.end()) {++self.filterUpdates;return 0;}
            if(std::find(first,last,canonical)!=last)++self.filterUpdates;
        }
        return 0;
    }
};

struct Fixture {
    Host host;
    AEffect* effect;
    Virion& plugin;
    std::array<std::array<float,128>,2> audio{};

    static Virion& instance(AEffect* effect) {
        check(effect && effect->object,"the wrapper accepts the graph profile and host permutation");
        return *static_cast<Virion*>(effect->object);
    }
    explicit Fixture(bool paths):host(paths),effect(createVirionEffect(Host::callback)),
        plugin(instance(effect)) { effect->user=&host; }
    ~Fixture(){effect->dispatcher(effect,effClose,0,0,nullptr,0);}

    void prepare(const virion::Patch& patch) {
        {
            Virion::ChoiceRestoreScope restore(plugin);
            const auto values=valuesForPatch(patch);
            for(int i=0;i<kParamCount;++i)plugin.set(i,values[size_t(i)]);
        }
        plugin.prepare(48000,128);
        set(kEngineThreadIndex,0);
    }
    void set(int index,float value) {
        const int physical=plugin.hostParameter(index);
        check(physical>=0,"the host exposes the control in both profiles");
        effect->setParameter(effect,physical,plugin.param(index).toNormalised(value));
    }
    void render(const mpc::MidiEvent* event=nullptr) {
        float* outputs[]{audio[0].data(),audio[1].data()};
        mpc::ProcessContext context;
        context.outputs=outputs;context.numOutputs=2;context.sampleRate=48000;context.numFrames=128;
        context.midi=event;context.numMidiEvents=event?1:0;
        plugin.process(context);
    }
};

void testGeometry() {
    std::array<Point,9> parabola{};
    for(int i=0;i<9;++i)parabola[size_t(i)]={i*12,2*i*i};
    const auto quad=quadratic(parabola.data(),0,8,2);
    check(quad && kindOf(quad)==Kind::quadratic && pointAt(quad,1)==Point{48,0},"a quantized quadratic retains its curvature");
    std::array<uint64_t,8> chunks{};
    check(build(parabola.data(),int(parabola.size()),1,chunks)==1 && kindOf(chunks[0])==Kind::quadratic,
          "the hybrid fitter emits a single quadratic for a smooth bend");
    const auto straight=pack(Kind::polyline,{1080,100},{1120,170},{1152,191});
    std::string formatted;
    check(format(straight,formatted) && formatted.size()<=31,"a full-width packed polyline fits the display ABI");
    std::array<float,kNativeTablePoints> waveform{};
    for(size_t i=0;i<waveform.size();++i)waveform[i]=float(i%2);
    std::array<uint64_t,tableChunks> tablePaths{};
    table(waveform.data(),.27f,false,tablePaths);
    check(tablePaths.front()!=0 && tablePaths[tableChunks/2]!=0,"both wavetable periods are emitted");
    for(const auto value:tablePaths)check(format(value,formatted),"table chunks are encodable at every viewport offset");
}

}

int main(int argc,char** argv) {
    testGeometry();
    check(argc==4,"expected a profile marker, adaptive projection and disposable scalar fixture");
    namespace fs=std::filesystem;
    const auto content=fs::path(argv[3])/"Content";
    const auto target=content/"virion-adaptive-plot-paths.profile";
    check(!fs::exists(target),"baseline fixture starts in scalar mode");
    setenv("MPC_PLUGIN_FOLDER",argv[3],1);
    Fixture baseline(false);
    fs::copy_file(argv[1],target);
    fs::copy_file(argv[2],content/"virion-mpc-parameters.profile",fs::copy_options::overwrite_existing);
    Fixture candidate(true);
    virion::Patch patch;
    patch.oscillator1=patch.oscillator2=virion::Waveform::classic;
    patch.cutoffHz=650;patch.resonanceQ=1.2;
    patch.filter1Mode=patch.filter2Mode=virion::FilterMode::lowpass12;
    patch.ti2ClassicFilters=false;
    baseline.prepare(patch);candidate.prepare(patch);
    const auto render=[&](const mpc::MidiEvent* event=nullptr) {
        baseline.render(event);candidate.render(event);
        check(baseline.audio==candidate.audio,"renderer selection preserves exact stereo PCM");
    };
    const auto both=[&](int index,float plain){baseline.set(index,plain);candidate.set(index,plain);};
    const auto settle=[&] {
        for(int i=0;i<2500;++i) {
            render();
            if(baseline.plugin.visualsReady() && candidate.plugin.visualsReady())return;
            std::this_thread::sleep_for(4ms);
        }
        check(false,"both renderer profiles publish the latest detailed input");
    };
    settle();
    check(candidate.host.switches.load()>=2 && candidate.host.filterUpdates.load()>0,
          "adaptive filter delivered a preview and complete detailed frame");
    const auto beforeScalar=baseline.host.filterUpdates.load(),beforePaths=candidate.host.filterUpdates.load();
    mpc::MidiEvent note{};
    note.size=3;note.data[0]=0x90;note.data[1]=60;note.data[2]=100;
    render(&note);
    for(int i=0;i<8;++i) {
        both(kFilterBaseCutoffParameters[0],float(350+410*i));
        both(kFilterBaseQParameters[0],.8f+.15f*float(i));
        settle();
    }
    const auto scalar=baseline.host.filterUpdates.load()-beforeScalar;
    const auto paths=candidate.host.filterUpdates.load()-beforePaths;
    check(paths>0 && paths<scalar,"same cutoff and resonance sequence publishes fewer Path updates");
    const auto filterCount=candidate.host.filterUpdates.load();
    const auto lfoCount=candidate.host.lfoUpdates.load();
    candidate.set(kUIGraphRequestParameters[5],1);
    const int wave=candidate.plugin.getInt(kLfoWaveBindings[0].editor)==2?3:2;
    both(kLfoWaveBindings[0].editor,float(wave));
    both(kFilterBaseCutoffParameters[0],2560);
    const auto observationEnd=std::chrono::steady_clock::now()+400ms;
    render();
    while(candidate.host.lfoUpdates.load()==lfoCount && std::chrono::steady_clock::now()<observationEnd)
        std::this_thread::sleep_for(4ms);
    if(candidate.host.lfoUpdates.load()==lfoCount || candidate.host.filterUpdates.load()!=filterCount)
        std::cerr<<"LFO callbacks "<<lfoCount<<" -> "<<candidate.host.lfoUpdates.load()
                 <<", filter callbacks "<<filterCount<<" -> "<<candidate.host.filterUpdates.load()<<'\n';
    check(candidate.host.lfoUpdates.load()>lfoCount && candidate.host.filterUpdates.load()==filterCount,
          "LFO interest delivers the cached waveform and defers hidden filter work");
    for(int i=0;i<500 && candidate.host.filterUpdates.load()==filterCount;++i) {
        render();std::this_thread::sleep_for(4ms);
    }
    settle();
    check(candidate.host.filterUpdates.load()>filterCount,"expired visual interest refreshes deferred inputs");
    check(baseline.plugin.internalSaveState()==candidate.plugin.internalSaveState(),"project state is byte-identical across plot profiles");
    both(kOscillatorTypeParameters[0],2);
    both(kWavetableIdParameters[0],1);
    both(kWavetablePositionParameters[0],31);
    settle();
    const auto initialTable=candidate.host.tableUpdates.load();
    both(kWavetablePositionParameters[0],89);
    settle();
    check(initialTable>0 && candidate.host.tableUpdates.load()>initialTable,
          "the live wavetable shape publishes both before and after Position changes");
    check(baseline.plugin.internalSaveState()==candidate.plugin.internalSaveState(),"table edits save identical project state");
    const int programs=baseline.plugin.numPrograms();
    check(programs==257 && candidate.plugin.numPrograms()==programs,"both hosts expose Init and every EDM preset");
    for(int program=0;program<programs;++program) {
        baseline.plugin.setProgram(program);candidate.plugin.setProgram(program);
        baseline.plugin.reset();candidate.plugin.reset();
        render(&note);
        check(baseline.plugin.ready() && candidate.plugin.ready(),"every factory preset has its native resources");
        check(baseline.plugin.currentProgram()==program && candidate.plugin.currentProgram()==program &&
              virion::samePatch(baseline.plugin.audiblePatch(),candidate.plugin.audiblePatch()),
              "factory preset recall preserves the selected program and native patch fields");
        for(const auto& name:kSoftKnobNameWords)for(int index:name)
            check(baseline.plugin.getNormalised(index)==candidate.plugin.getNormalised(index),
                  "factory preset recall preserves stored Soft Knob names");
    }
    std::cout<<"Eight filter edits: "<<scalar<<" scalar callbacks, "<<paths
        <<" adaptive callbacks; exact edit state, "<<programs
        <<" matching factory patches and PCM; visibility expiry passed\n";
}
