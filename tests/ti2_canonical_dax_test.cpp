#include "virion/ti2_canonical_dax.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace p=virion::ti2::canonical_dax;
int main(){p::Transmitter transmitter;assert(transmitter.write(0xffffd2,1,0)==p::Status::unprepared);transmitter.prepareActualConstruction(true);assert(transmitter.clocks(256,65536)==p::Status::applied);assert(transmitter.write(0xffffd0,8,0)==p::Status::applied&&transmitter.snapshot().period==1);transmitter.write(0xffffd1,123,0);transmitter.write(0xffffd2,11,0);transmitter.write(0xffffd3,22,0);transmitter.write(0xffffd6,3,0);transmitter.write(0xffffd7,3,0);
 assert(transmitter.exec(1,{}).status==p::Status::blockedOutput&&transmitter.snapshot().lastFrameClock==0&&transmitter.snapshot().framePending);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;auto result=transmitter.exec(1,{true,true});assert(result.status==p::Status::applied&&result.frame&&result.output.a==11&&result.output.b==22&&result.output.nonAudio==123&&transmitter.snapshot().status==1);transmitter.write(0xffffd2,33,1);result=transmitter.exec(5,{true,true});allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations&&result.output.a==33&&result.output.b==22&&transmitter.snapshot().lastFrameClock==5);
 assert(transmitter.read(0xffffd1)==0&&transmitter.read(0xffffd2)==0&&transmitter.read(0xffffd3)==0);
 assert(transmitter.write(0xffffd7,0,5)==p::Status::applied&&!transmitter.snapshot().pinsEnabled&&transmitter.snapshot().control==0&&transmitter.snapshot().nonAudio==123&&transmitter.snapshot().period==1);
 assert(transmitter.exec(6,{}).delay==16384);assert(transmitter.hardwareReset(0)==p::Status::applied&&transmitter.snapshot().nonAudio==123&&transmitter.snapshot().period==1&&transmitter.snapshot().lastFrameClock==0);assert(transmitter.exec(0,{}).status==p::Status::applied);
 auto unknown=transmitter.snapshot();unknown.phaseKnown=false;assert(transmitter.prepareActual(unknown,0)==p::Status::unknown);
 std::cout<<"PASS nativeDAX/actualalternation+alias/partialpendingoverwrite/retainednonaudio+period/reset/checkednoburstdeadline/unknownphase+blockedoutputatomicity/noallocation\n";
}
