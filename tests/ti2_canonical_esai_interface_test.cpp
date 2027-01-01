#include "virion/ti2_canonical_esai_interface.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace p=virion::ti2::canonical_esai_interface;
int main(){
 p::Interface interface;p::DMA dma;dma.prepared=true;const p::OutputCapacity output{true,true};
 assert(interface.transmitTick(dma,output).status==p::Status::unprepared);
 assert(interface.prepareActualReset(p::Bank::x,false,true,true)==p::Status::applied);
 assert(interface.writeTCR(1,false,dma,output).status==p::Status::applied);assert(interface.writeTX(0,7)==p::Status::applied);
 const auto before=interface.snapshot();assert(interface.transmitTick(dma,{}).status==p::Status::blockedOutput&&interface.snapshot().writtenTX==before.writtenTX&&interface.snapshot().txFrames==0);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 auto result=interface.transmitTick(dma,output);assert(result.status==p::Status::applied&&result.effects.transmitFramePublished&&result.effects.frame.count==1&&result.effects.frame.slots[0][0]==7);
 assert(interface.writeTSR()==p::Status::applied);result=interface.transmitTick(dma,output);assert(result.status==p::Status::applied&&result.effects.frame.slots[0][0]==0&&!interface.snapshot().tsrWritten);
 result=interface.transmitTick(dma,output);assert(result.status==p::Status::applied&&result.effects.frame.slots[0][0]==7&&(unsigned(interface.snapshot().status)&0x4000));
 assert(interface.writeRCR(1).status==p::Status::applied);assert(interface.receiveTick(dma,nullptr).status==p::Status::blockedInput&&interface.snapshot().unreadRX==0);
 p::RxFrame frame;frame.count=1;frame.known=1;frame.slots[0]={{11,12,13,14}};
 result=interface.receiveTick(dma,&frame);assert(result.status==p::Status::applied&&result.effects.receiveFrameConsumed&&interface.snapshot().unreadRX==1);
 assert(interface.readRX(1)==0&&interface.snapshot().unreadRX==1&&interface.readRX(0)==11&&interface.snapshot().unreadRX==0&&!(unsigned(interface.snapshot().status)&0x780));
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 assert(interface.writeRCCR(0x200)==p::Status::applied&&interface.writeRCR(int(dsp_lab::sign_extend(0x900101,24))).status==p::Status::applied);
 assert(interface.receiveTick(dma,&frame).status==p::Status::applied);result=interface.receiveTick(dma,&frame);assert(result.status==p::Status::applied&&result.effects.requestCount==2&&result.effects.requests[0]==0x34&&result.effects.requests[1]==0x36);
 auto listener=dma;listener.control[0]=int(dsp_lab::sign_extend(0x800000u|(1u<<19)|(11u<<11),24));const auto retained=interface.snapshot();assert(interface.receiveTick(listener,&frame).status==p::Status::unknownDMA&&interface.snapshot().rxSlot==retained.rxSlot&&interface.snapshot().unreadRX==retained.unreadRX);
 frame.known=0;assert(interface.receiveTick(dma,&frame).status==p::Status::unknownData);
 p::Interface unknown;assert(unknown.prepareActualReset(p::Bank::y,false,true,true)==p::Status::applied);unknown.writeTCCR(0x200);unknown.writeTCR(1,false,dma,output);unknown.slotMasks(0,0,0xffff,0xffff);assert(unknown.transmitTick(dma,output).status==p::Status::applied);assert(unknown.transmitTick(dma,output).status==p::Status::unknownData&&unknown.snapshot().txSlot==1);
 p::Interface disabled;disabled.prepareActualReset(p::Bank::x,false,true,true);assert(disabled.transmitTick({},{}).status==p::Status::applied&&disabled.receiveTick({},nullptr).status==p::Status::applied);
 std::cout<<"PASS nativeESAI_XY/TXRXdata+status/TSR+staleTX/disabledRXreadclear/orderedrequests/unknownDMA+frame+capacitystrict/transactionalblocking/noallocation\n";
}
