#include "virion/engine.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <memory>
namespace cc=virion::ti2::canonical_control;
namespace lc=virion::ti2::live_controls;
namespace cr=virion::ti2_control_receivers;
using Space=lc::Space;
void check(bool v,const char* why){if(!v){std::cerr<<"FAIL "<<why<<'\n';std::exit(1);}}
cr::Metadata metadata(){
 std::array<std::uint8_t,cr::Metadata::byteSize> bytes{};
 const auto put=[&](unsigned n,unsigned v){for(unsigned b=0;b<4;++b)bytes[4*n+b]=std::uint8_t(v>>(8*b));};
 for(unsigned n=0;n<cr::Metadata::header.size();++n)put(n,cr::Metadata::header[n]);
 for(unsigned n=0;n<cr::count;++n){put(8+2*n,0x20000+n);put(9+2*n,1);}
 for(auto r:virion::ti2::primary_receivers::receivers)put(8+2*r.ordinal,r.callback);
 for(auto r:virion::ti2::lfo_control::receivers)put(8+2*r.ordinal,r.callback);
 for(auto r:virion::ti2::part_control::receivers)put(8+2*r.ordinal,r.callback);
 put(8+2*153,0x51afb);put(9+2*153,0);put(8+2*39,0x4fe92);put(8+2*8,0x519b5);
 return *cr::Metadata::parse(bytes.data(),bytes.size());
}
cc::Resources resources(){
 cc::Resources r;r.sources.envelope.envelope.hasSustainSlope=true;
 r.sources.lfo.waves={0x4f51a,0x334,0x4f4eb,0x4f525,0x4f549,0x4f55c};return r;
}
int main(){
 auto engine=std::make_unique<virion::Engine>();const auto meta=metadata();const auto res=resources();
 virion::VirusSingle carrier;carrier.parameters[0]=12;carrier.parameters[153]=1;carrier.parameters[39]=10;
 constexpr unsigned part=0x72040,expanded=0x45c80;
 const auto read=[](Space space,unsigned at)->std::optional<std::int32_t>{return space==Space::y&&at==2?expanded:0;};
 auto writes=std::make_unique<lc::Journal>();
 check(engine->configureFreshTI2CanonicalControls(res,meta,part,expanded,carrier),"Engine canonical resource owner configured");
 const auto edit=[&](unsigned value){return engine->receiveTI2CanonicalNativeParameter("tiModulation.noiseColor",value,read,*writes);};
 check(bool(edit(10))&&bool(edit(100)),"stable UI ID invokes maintained canonical callback");
 check(*writes->latest(part+0x17c)==(10<<16)&&*writes->latest(cr::valueBase+2*39)==(100<<16),"callback current and authored canonical bank words differ");
 check(engine->ti2CanonicalControls()->carrier().parameters[39]==10&&engine->ti2CanonicalControls()->workingCarrier().parameters[39]==100,"actual UI keeps wire512 provenance");
 check(bool(engine->beginTI2CanonicalControlPrimary(read,*writes))&&*writes->latest(part+0x17c)>(10<<16),"Smooth primary changes literal source control consumed from bank");
 const auto current=*writes->latest(part+0x17c);
 check(*writes->latest(0x49951+2)==std::int32_t(part)&&*writes->latest(0x49951+4)==current,"published global record and receiver share actual part/current");
 auto bank=engine->makeTI2CanonicalControlReplay(*virion::ti2_control_smooth::partBlockLayout(64,6,4));
 auto step=virion::ti2_control_smooth::ReplayStep::unavailable;
 check(bank&&bool(engine->replayTI2CanonicalControls(*bank,0,read,*writes,step))&&*writes->latest(part+0x17c)>current,"working replay changes same actual canonical control");
 check(*engine->ti2CanonicalControls()->runtime().authored(39)==(100<<16),"working replay cannot replace authored target");
 const auto original=engine->ti2CanonicalControls()->carrier().parameters;
 const auto working=engine->ti2CanonicalControls()->workingCarrier().parameters;
 check(bool(engine->receiveTI2CanonicalMidiController(8,127,read,*writes))&&
       engine->ti2CanonicalControls()->carrier().parameters==original&&engine->ti2CanonicalControls()->workingCarrier().parameters==working,
       "MIDI performance receiver never rewrites program carrier");
 check(!engine->receiveTI2CanonicalNativeParameter("cutoffHz",1000,read,*writes),"unrecovered physical native inverse remains unsupported");
 auto copied=std::make_unique<virion::Engine>(*engine);
 check(!copied->ti2CanonicalControls()&&engine->ti2CanonicalControls(),"Engine copy cannot fork canonical Single queue");
 *copied=*engine;check(!copied->ti2CanonicalControls()&&engine->ti2CanonicalControls(),"Engine assignment requires explicit fresh canonical binding");
 check(bool(engine->receiveTI2CanonicalParameterByte(153,0,read,*writes)),"Off retains owner and queued history");
 writes->clear();allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned n=0;n<1000;++n){engine->receiveTI2CanonicalNativeParameter("tiModulation.noiseColor",n%128,read,*writes);writes->clear();}
 allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"actual canonical Engine receiver allocates nothing");
 engine->panic();check(!engine->ti2CanonicalControls(),"host reset invalidates canonical producer lifetime");
 engine->noteOn(60,100);check(!engine->configureFreshTI2CanonicalControls(res,meta,part,expanded,carrier),"fresh owner setup cannot reset held voices");
 engine->prepare(44100);check(!engine->configureFreshTI2CanonicalControls(res,meta,part,expanded,carrier),"unqualified native service rate rejected");
 std::cout<<"PASS concrete Engine UI/MIDI/current/authored bank controls, global/replay publication, reset/admission, explicit gaps and noalloc\n";
}
