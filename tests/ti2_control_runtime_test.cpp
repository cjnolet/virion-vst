#include "virion/engine.hpp"
#include "virion/preset_io.hpp"
#include "virion/virus_import.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
#include <sstream>
namespace r=virion::ti2_control_receivers;
namespace t=virion::ti2_control_runtime;
namespace s=virion::ti2_control_smooth;
void check(bool ok,const char* why){if(!ok){std::cerr<<"FAIL: "<<why<<'\n';std::exit(1);}}
r::Metadata fixture(){
    std::array<std::uint8_t,r::Metadata::byteSize> bytes{};
    const auto put=[&](unsigned i,unsigned v){for(unsigned j=0;j<4;++j)bytes[4*i+j]=std::uint8_t(v>>(8*j));};
    for(unsigned i=0;i<r::Metadata::header.size();++i)put(i,r::Metadata::header[i]);
    for(unsigned i=0;i<r::count;++i){put(8+2*i,0x20000+i);put(9+2*i,1);}
    put(8+2*153,0x51afb);put(9+2*153,0);
    return *r::Metadata::parse(bytes.data(),bytes.size());
}
struct Sink {
    unsigned calls=0;std::int32_t last=0;
    static void accept(void* context,r::ReceiverWord word)noexcept {
        auto& sink=*static_cast<Sink*>(context);++sink.calls;sink.last=word.rawWord;
    }
};
void edits(t::Runtime& runtime){
    check(runtime.receive(40,10<<16).queued,"first edit queues");
    check(runtime.receive(40,100<<16).queued,"repeat edit queues");
}
int main(){
    const auto meta=fixture();t::Runtime runtime;Sink sink;
    check(!runtime.coverage().complete(),"missing metadata cannot report complete coverage");
    check(runtime.setMode(1)==t::Status::missingMetadata && runtime.mode()==1,"authored mode retained before resource");
    check(runtime.configureFresh(r::Metadata{})==t::Status::invalidMetadata,"invalid fresh resource rejected");
    check(runtime.configureFresh(meta)==t::Status::applied,"fresh resource applies pending mode");
    check(runtime.receive(40,0).status==t::Status::unboundReceiver && !runtime.authored(40),"unbound receiver never changes authored state");
    check(runtime.coverage().eligible==511 && runtime.coverage().boundEligible==0,"coverage never implies missing consumer support");
    check(runtime.setConsumer(40,Sink::accept,&sink)==t::Status::applied,"setup binds explicit raw consumer");
    check(runtime.receive(512,0).status==t::Status::invalidOrdinal && runtime.receive(40,-1).status==t::Status::invalidWord,"invalid ingress rejected");
    edits(runtime);check(*runtime.authored(40)==(100<<16) && sink.last==(10<<16),"authored and audible differ");
    check(runtime.setConsumer(40,nullptr,nullptr)==t::Status::busy,"active history prevents consumer replacement");
    check(runtime.elapse(1)==t::Status::invalidLayout,"unserviced time cannot advance");
    check(runtime.beginPrimary()==t::Status::applied,"primary services");
    auto calls=sink.calls;runtime.beginPrimary();check(sink.calls==calls && runtime.primaryServices()==1,"repeated boundary service is idempotent");
    const auto current=runtime.ingress().scheduler().records()[0].current;
    auto bank=runtime.replay(*s::partBlockLayout(64,6,4));check(bool(bank),"working bank initialized");
    check(runtime.replayNext(*bank,0)==s::ReplayStep::serviced,"working subspan serviced");
    check(runtime.ingress().scheduler().records()[0].current==current && *runtime.authored(40)==(100<<16),"working replay preserves primary and authored target");
    check(runtime.updateMetadata(meta)==t::Status::applied && runtime.ingress().scheduler().records()[0].current==current,"metadata publication retains history");
    runtime.setMode(0);calls=sink.calls;
    runtime.elapse(63);runtime.beginPrimary();check(sink.calls==calls,"partial span never services primary");
    runtime.elapse(1);runtime.beginPrimary();check(sink.calls>calls,"Off preserves and services queued history");
    check(runtime.elapse(65)==t::Status::invalidLayout,"cannot cross unserviced boundary");
    runtime.configureFresh(meta);runtime.setMode(4);edits(runtime);calls=sink.calls;
    runtime.musical({1,-1,1});check(sink.calls==calls,"signed clock cancellation retained");
    check(runtime.musical({0x800000,0,0})==t::Status::invalidWord,"invalid raw clock rejected");
    runtime.setMode(3);runtime.noteOn();check(sink.last==(100<<16),"note service flushes target");
    runtime.configureFresh(meta);runtime.setMode(1);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<1000;++i){runtime.receive(40,int(i%128)<<16);runtime.beginPrimary();runtime.elapse(64);}
    allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"runtime callbacks and clock allocate nothing");

    auto engine=std::make_unique<virion::Engine>();engine->prepare(48000);
    check(engine->setTI2ControlSmoothMode(3)==t::Status::missingMetadata,"Engine stores pending authored mode");
    engine->configureFreshTI2Controls(meta);Sink engineSink;engine->setTI2ControlConsumer(40,Sink::accept,&engineSink);
    engine->receiveTI2Control(40,10<<16);engine->receiveTI2Control(40,100<<16);calls=engineSink.calls;
    engine->noteOn(-1,100);engine->noteOn(60,0);check(engineSink.calls==calls,"invalid and velocity-zero events cannot flush Note mode");
    engine->noteOn(60,100);check(engineSink.last==(100<<16),"accepted note flushes before voice admission");
    const auto voices=engine->activeVoices();auto patch=engine->patch();patch.ti2ControlSmoothMode=1;
    check(engine->setPatch(patch) && engine->activeVoices()==voices,"mode-only patch edit preserves voices");
    check(engine->patch().ti2ControlSmoothMode==1 && engine->ti2ControlRuntime().mode()==1,"mode target synchronized");
    std::array<float,257> left{},right{};engine->render(nullptr,nullptr,0);
    engine->render(left.data(),right.data(),1);engine->render(left.data(),right.data(),63);
    check(engine->ti2ControlRuntime().primaryServices()==1,"split host callback keeps one global service");
    engine->render(left.data(),right.data(),1);check(engine->ti2ControlRuntime().primaryServices()==2,"next frame services next span");
    engine->setTI2ControlExternalService(true);auto frames=engine->ti2ControlRuntime().frames();
    engine->render(left.data(),right.data(),257);check(engine->ti2ControlRuntime().frames()==frames && engine->ti2ControlServiceStatus()==t::Status::externalServiceRequired,"external coordinator prevents per-engine duplicate clock");
    engine->prepare(44100);check(engine->ti2ControlServiceStatus()==t::Status::unsupportedRate && engine->receiveTI2Control(40,0).status==t::Status::unsupportedRate,"unqualified native rate is explicit");

    virion::Patch authored;authored.ti2ControlSmoothMode=20;
    std::ostringstream dense,sparse;check(virion::savePreset(dense,authored)&&virion::saveSparsePreset(sparse,authored),"authored mode serializes");
    for(const auto& bytes:{dense.str(),sparse.str()}){std::istringstream in(bytes);virion::Patch out;check(virion::loadPreset(in,out)&&out.ti2ControlSmoothMode==20,"dense and sparse mode roundtrip");}
    auto old=dense.str();const auto pos=old.find("ti2ControlSmoothMode ");check(pos!=std::string::npos,"dense contains new field");old.erase(pos,old.find('\n',pos)-pos+1);
    std::istringstream legacy(old);virion::Patch loaded;check(virion::loadPreset(legacy,loaded)&&loaded.ti2ControlSmoothMode==0,"older dense preset defaults Off");
    std::istringstream invalid("VirionPatch 3\nti2ControlSmoothMode 21\n");check(!virion::loadPreset(invalid,loaded),"undefined mode rejected by preset validation");
    virion::VirusSingle original;original.parameterCount=512;original.parameters[153]=17;
    const auto imported=virion::importVirusSingle(original);check(imported.patch.ti2ControlSmoothMode==17 && imported.source.parameters==original.parameters,"canonical mode imported without altering source");
    original.parameterCount=256;check(virion::importVirusSingle(original).patch.ti2ControlSmoothMode==0,"legacy source cannot imply TI2 mode");

    auto baseline=std::make_unique<virion::Engine>(),configured=std::make_unique<virion::Engine>();
    baseline->prepare(48000);configured->prepare(48000);configured->configureFreshTI2Controls(meta);
    baseline->noteOn(64,100);configured->noteOn(64,100);
    std::array<float,257> expectedL{},expectedR{};
    baseline->render(expectedL.data(),expectedR.data(),257);configured->render(left.data(),right.data(),257);
    check(expectedL==left && expectedR==right,"configured Off preserves exact direct audio across split spans");
    std::cout<<"PASS: bounded native TI2 Control Smooth orchestration, persistence, admission, replay, explicit gaps and allocation contract\n";
}
