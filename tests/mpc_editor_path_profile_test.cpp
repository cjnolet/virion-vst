#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include <filesystem>
#include <iostream>
#include <sstream>

namespace {
using namespace virion_editor_plot;

constexpr int bankSelector=kNativeTableParameters[0][filterBankSelector];
using OscillatorFrame=std::array<std::string,oscillatorChunks>;
using FilterFrame=std::array<std::array<std::string,filterChunks>,2>;
using AudioBlock=std::array<std::array<float,128>,2>;

void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}

std::string display(AEffect* effect,int hostIndex) {
    std::array<char,33> buffer;
    buffer.fill('?');
    effect->dispatcher(effect,effGetParamDisplay,hostIndex,0,buffer.data(),0);
    check(buffer.back()=='?' && std::find(buffer.begin(),buffer.begin()+32,'\0')!=buffer.begin()+32,
          "VST display string is terminated inside the 32-byte buffer");
    return buffer.data();
}

void checkPath(const std::string& path) {
    if(path.empty())return;
    check(path.size()<=31,"editor Path stays within the VST display ABI");
    std::istringstream input(path);
    char line=0;
    Point start{},end{};
    check(bool(input>>start.x>>start.y>>line>>end.x>>end.y) && line=='l',
          "a nonempty editor chunk starts with an open line segment");
    const auto inside=[](Point point){return point.x>=0 && point.x<=maxX && point.y>=0 && point.y<=maxY;};
    check(inside(start) && inside(end) && start.x<=end.x && !(start==end),
          "editor path endpoints are bounded and ordered");
    input>>std::ws;
    if(!input.eof()) {
        Point last{};
        check(bool(input>>last.x>>last.y) && inside(last) && end.x<=last.x && !(end==last),
              "the optional third point is bounded, ordered and distinct");
        input>>std::ws;
        check(input.eof(),"editor geometry ends after the third point");
    }
}

struct Host {
    std::mutex mutex;
    std::array<OscillatorFrame,2> oscillators{};
    std::array<FilterFrame,2> filters{};
    std::array<std::atomic<unsigned>,3> mainScopeCallbacks{};
    std::atomic<unsigned> commits{0};
    std::atomic<unsigned> pathCallbacks{0};
    int bank=-1;
    const bool editor;

    explicit Host(bool editorProfile):editor(editorProfile) {}

    static VstIntPtr callback(AEffect* effect,VstInt32 opcode,VstInt32 index,VstIntPtr,void*,float value) {
        if(opcode==audioMasterVersion)return 2400;
        if(opcode!=audioMasterAutomate || !effect || !effect->object || !effect->user)return 0;
        auto& self=*static_cast<Host*>(effect->user);
        const auto& plugin=*static_cast<Virion*>(effect->object);
        const int canonical=plugin.canonicalHostParameter(index);
        for(int source=0;source<3;++source) {
            if(canonical>=virion_native_graph::parameter(source,0) &&
               canonical<=virion_native_graph::parameter(source,virion_native_graph::segments(source)))
                self.mainScopeCallbacks[size_t(source)].fetch_add(1,std::memory_order_relaxed);
        }
        if(!self.editor)return 0;
        const std::lock_guard<std::mutex> lock(self.mutex);
        if(canonical==bankSelector) {
            const int next=value>=.5f?1:0;
            check(next!=self.bank,"the editor selector changes only after a new filter frame");
            for(size_t filter=0;filter<2;++filter)for(size_t slot=0;slot<filterChunks;++slot) {
                const int carrier=kNativeTableParameters[filter][firstFilterChunk+size_t(next)*filterChunks+slot];
                const int physical=plugin.hostParameter(carrier);
                check(physical>=0,"all filter Path chunks are published");
                check(self.filters[size_t(next)][filter][slot]==display(effect,physical),
                      "both filters reach the host cache before their bank becomes visible");
            }
            self.bank=next;
            self.commits.fetch_add(1,std::memory_order_release);
            return 0;
        }
        for(size_t source=0;source<2;++source) {
            const int slot=canonical-kNativeTableParameters[source][0];
            if(slot<0 || size_t(slot)>=filterBankSelector)continue;
            self.pathCallbacks.fetch_add(1,std::memory_order_relaxed);
            const auto text=display(effect,index);
            checkPath(text);
            if(size_t(slot)<oscillatorChunks)self.oscillators[source][size_t(slot)]=text;
            else {
                const size_t offset=size_t(slot)-firstFilterChunk;
                const auto next=offset/filterChunks;
                check(int(next)!=self.bank,"the plugin never rewrites a visible filter Path chunk");
                self.filters[next][source][offset%filterChunks]=text;
            }
        }
        return 0;
    }
};

struct Fixture {
    Host host;
    AEffect* effect;
    Virion& plugin;
    AudioBlock output{};

    explicit Fixture(bool editor):host(editor),effect(createVirionEffect(Host::callback)),
        plugin(*checkedEffect(effect)) {effect->user=&host;}
    ~Fixture(){effect->dispatcher(effect,effClose,0,0,nullptr,0);}

    static Virion* checkedEffect(AEffect* effect) {
        check(effect && effect->object,"the VST effect exposes the selected parameter profile");
        return static_cast<Virion*>(effect->object);
    }

    void prepare(const virion::Patch& patch) {
        const auto values=valuesForPatch(patch);
        {
            Virion::ChoiceRestoreScope restore(plugin);
            for(int parameter=0;parameter<kParamCount;++parameter)plugin.set(parameter,values[size_t(parameter)]);
        }
        plugin.prepare(48000,128);
        plugin.set(kEngineThreadIndex,0);
    }

    void set(int parameter,float plain) {
        const int hostIndex=plugin.hostParameter(parameter);
        check(hostIndex>=0,"the test uses published MPC controls");
        effect->setParameter(effect,hostIndex,plugin.param(parameter).toNormalised(plain));
    }

    void render(const mpc::MidiEvent* event) {
        float* outputs[]{output[0].data(),output[1].data()};
        mpc::ProcessContext context;
        context.outputs=outputs;context.numOutputs=2;context.numFrames=128;context.sampleRate=48000;
        context.midi=event;context.numMidiEvents=event?1:0;
        plugin.process(context);
    }

    OscillatorFrame oscillator(size_t source) {
        const std::lock_guard<std::mutex> lock(host.mutex);
        return host.oscillators[source];
    }

    FilterFrame visibleFilters() {
        const std::lock_guard<std::mutex> lock(host.mutex);
        check(host.bank>=0,"the host has a committed editor filter bank");
        return host.filters[size_t(host.bank)];
    }

    std::vector<uint8_t> state(int preset) {
        void* data=nullptr;
        const auto bytes=effect->dispatcher(effect,effGetChunk,preset,0,&data,0);
        check(bytes>0 && data,"the VST effect writes durable state");
        const auto* begin=static_cast<const uint8_t*>(data);
        return {begin,begin+bytes};
    }
};

template<class Predicate>
void settle(Fixture& baseline,Fixture& candidate,Predicate ready) {
    for(int attempt=0;attempt<1500;++attempt) {
        baseline.render(nullptr);
        candidate.render(nullptr);
        check(baseline.output==candidate.output,"the editor profile preserves stereo samples");
        if(baseline.plugin.visualsReady() && candidate.plugin.visualsReady() && ready())return;
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    check(false,"the requested editor frame reaches a settled host state");
}

template<class Frame>
bool hasPath(const Frame& frame) {
    return std::any_of(frame.begin(),frame.end(),[](const std::string& path){return !path.empty();});
}

void sameMainScope(const Fixture& baseline,const Fixture& candidate,int source) {
    for(int point=0;point<=virion_native_graph::segments(source);++point) {
        const int parameter=virion_native_graph::parameter(source,point);
        check(baseline.plugin.get(parameter)==candidate.plugin.get(parameter),
              "ordinary MAIN scope samples are identical with the compact editor");
    }
}
}

int main(int argc,char** argv) {
    check(argc==3,"expected candidate folder and disposable baseline fixture folder");
    const auto candidateContent=std::filesystem::path(argv[1])/"Content";
    const auto baselineContent=std::filesystem::path(argv[2])/"Content";
    check(!std::filesystem::equivalent(candidateContent,baselineContent),
          "the candidate assets and disposable baseline fixture must be distinct");
    check(!std::filesystem::exists(baselineContent/"virion-editor-paths.profile"),
          "the baseline fixture starts without an editor profile marker");
    setenv("MPC_PLUGIN_FOLDER",argv[2],1);
    const auto denseMarker="virion-wavetable-paths.profile";
    const auto editorMarker="virion-editor-paths.profile";
    if(!std::filesystem::exists(baselineContent/denseMarker))
        std::filesystem::copy_file(candidateContent/denseMarker,baselineContent/denseMarker);
    Fixture baseline(false);
    // The SDK caches the fixture folder per process. The baseline has already
    // read its markers and projection, so only the second effect sees these.
    std::filesystem::copy_file(candidateContent/editorMarker,baselineContent/editorMarker);
    const auto projection="virion-mpc-parameters.profile";
    if(std::filesystem::exists(candidateContent/projection))
        std::filesystem::copy_file(candidateContent/projection,baselineContent/projection,
                                   std::filesystem::copy_options::overwrite_existing);
    Fixture candidate(true);

    virion::Patch patch;
    patch.oscillator1=patch.oscillator2=virion::Waveform::classic;
    patch.filter1Mode=patch.filter2Mode=virion::FilterMode::lowpass12;
    patch.filterCutoffLink=false;patch.cutoffHz=450;patch.cutoff2Hz=900;
    patch.resonanceQ=.8;patch.resonance2Q=1.3;patch.ti2ClassicFilters=false;
    baseline.prepare(patch);
    candidate.prepare(patch);
    const auto set=[&](int parameter,float plain){baseline.set(parameter,plain);candidate.set(parameter,plain);};
    settle(baseline,candidate,[&] {
        return candidate.host.commits.load()>0 && hasPath(candidate.oscillator(0)) && hasPath(candidate.oscillator(1));
    });
    std::string ordinary;
    const int first=kNativeTableParameters[0][0];
    check(!baseline.plugin.formatValue(first,baseline.plugin.get(first),ordinary),
          "the ordinary profile retains scalar reference semantics");
    for(int source=0;source<3;++source)sameMainScope(baseline,candidate,source);
    const auto firstFilterFrame=candidate.visibleFilters();
    check(hasPath(firstFilterFrame[0])&&hasPath(firstFilterFrame[1]),"both active filters draw nonempty curves");

    const auto oldClassic=candidate.oscillator(0);
    const auto oldMainCallbacks=candidate.host.mainScopeCallbacks[0].load();
    set(kClassicUIShapeParameters[0],84);
    settle(baseline,candidate,[&] {
        return candidate.oscillator(0)!=oldClassic && candidate.host.mainScopeCallbacks[0].load()>oldMainCallbacks;
    });
    sameMainScope(baseline,candidate,0);
    const auto classic=candidate.oscillator(0);
    set(kOscillatorTypeParameters[0],2);
    set(kWavetableIdParameters[0],1);
    set(kWavetablePositionParameters[0],13);
    settle(baseline,candidate,[&] {
        return candidate.plugin.getBool(kNativeTableAvailableParameters[0]) &&
               candidate.oscillator(0)!=classic && hasPath(candidate.oscillator(0));
    });
    const auto table=candidate.oscillator(0);
    const auto unused=std::find(table.begin(),table.end(),std::string());
    check(unused!=table.end(),"short wavetable strokes clear unused OSC Path chunks");
    const int unusedParameter=kNativeTableParameters[0][size_t(unused-table.begin())];
    check(display(candidate.effect,candidate.plugin.hostParameter(unusedParameter)).empty(),
          "unused OSC chunks format as an empty VST display string");
    set(kWavetablePositionParameters[0],86);
    settle(baseline,candidate,[&]{return candidate.oscillator(0)!=table;});
    const auto tableSample=kNativeTableParameters[0][virion_native_graph::tableActiveStart];
    check(baseline.plugin.get(tableSample)==candidate.plugin.get(tableSample),
          "MAIN wavetable highlight samples are preserved");

    const auto filterBeforeCutoff=candidate.visibleFilters();
    const auto commitsBeforeCutoff=candidate.host.commits.load();
    set(kFilterBaseCutoffParameters[0],4500);
    settle(baseline,candidate,[&] {
        return candidate.host.commits.load()>commitsBeforeCutoff && candidate.visibleFilters()[0]!=filterBeforeCutoff[0];
    });
    check(candidate.visibleFilters()[1]==filterBeforeCutoff[1],"independent filter cutoff leaves the second curve unchanged");
    const auto filterBeforeResonance=candidate.visibleFilters();
    const auto commitsBeforeResonance=candidate.host.commits.load();
    for(int step=0;step<12;++step){
        set(kFilterBaseQParameters[1],float(2+step)/2.f);
        baseline.render(nullptr);candidate.render(nullptr);
        check(baseline.output==candidate.output,"repeated resonance edits preserve stereo output");
    }
    settle(baseline,candidate,[&] {
        return candidate.host.commits.load()>commitsBeforeResonance && candidate.visibleFilters()[1]!=filterBeforeResonance[1];
    });
    check(candidate.visibleFilters()[0]==filterBeforeResonance[0],"resonance edits preserve the independent first curve");

    // MAIN can still have a deferred detail frame after the compact filter
    // bank commits. Start the revisit check after both motion previews settle.
    settle(baseline,candidate,[&] {
        return baseline.plugin.getNormalised(kNativeFilterFrameIndex)==0.f &&
               candidate.plugin.getNormalised(kNativeFilterFrameIndex)==0.f;
    });
    const auto settledComputations=candidate.plugin.visualComputeCount();
    const auto settledCommits=candidate.host.commits.load();
    const auto settledPaths=candidate.host.pathCallbacks.load();
    const auto settledScans=candidate.plugin.hostUpdateScanCount();
    for(int visit=0;visit<50;++visit) {
        // Model repeated host reads of the two editor pages. The SDK test
        // host does not construct or destroy the native MPC scene.
        const bool filterVisit=visit%2!=0;
        const size_t first=filterVisit?firstFilterChunk:0;
        const size_t last=filterVisit?filterBankSelector:oscillatorChunks;
        for(size_t source=0;source<2;++source)for(size_t chunk=first;chunk<last;++chunk) {
            const int host=candidate.plugin.hostParameter(kNativeTableParameters[source][chunk]);
            check(host>=0,"revisited editor carriers are published");
            checkPath(display(candidate.effect,host));
        }
        const int index=filterVisit?kFilterBaseCutoffParameters[0]:kClassicUIShapeParameters[1];
        const int host=candidate.plugin.hostParameter(index);
        check(host>=0,"revisited editor control is published");
        candidate.effect->setParameter(candidate.effect,host,candidate.effect->getParameter(candidate.effect,host));
        const auto tick=candidate.plugin.visualWorkerTick();
        settle(baseline,candidate,[&]{return candidate.plugin.visualWorkerTick()>=tick+2;});
        check(candidate.plugin.visualComputeCount()==settledComputations &&
              candidate.host.commits.load()==settledCommits && candidate.host.pathCallbacks.load()==settledPaths &&
              candidate.plugin.hostUpdateScanCount()==settledScans,
              "unchanged editor readbacks do not queue another frame, bank switch or host scan");
    }

    mpc::MidiEvent note{};
    note.size=3;note.data[0]=0x90;note.data[1]=60;note.data[2]=100;
    double energy=0;
    for(int block=0;block<48;++block) {
        baseline.render(block?nullptr:&note);candidate.render(block?nullptr:&note);
        check(baseline.output==candidate.output,"compact and original editors render the same stereo note");
        for(float sample:baseline.output[0]){check(std::isfinite(sample),"the audio is finite");energy+=sample*sample;}
    }
    check(energy>0,"the stereo comparison renders a sounding note");

    for(int preset:{0,1}) {
        const auto saved=candidate.state(preset);
        check(saved==baseline.state(preset),"editor markers preserve durable VST project and preset state byte for byte");
        const std::string bytes(saved.begin(),saved.end());
        for(size_t source=0;source<2;++source)for(size_t slot=0;slot<filterBankSelector;++slot)
            check(bytes.find(candidate.plugin.param(kNativeTableParameters[source][slot]).id)==std::string::npos,
                  "editor path carriers do not enter durable state");
        check(bytes.find(candidate.plugin.param(bankSelector).id)==std::string::npos,
              "the editor filter bank selection does not enter durable state");
    }
    std::cout<<"PASS: live Classic, wavetable and independent filter paths, coherent inactive banks, "
        "50 unchanged editor readbacks, MAIN samples, exact durable state and stereo audio\n";
}
