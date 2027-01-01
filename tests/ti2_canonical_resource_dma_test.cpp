#include "virion/ti2_canonical_resource_dma.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace d=virion::ti2::canonical_resource_dma;
int main(){
 const auto read=[](d::Space,unsigned at)->std::optional<d::Word>{if(at==0x4d)return 0x123456;return 0;};
 const auto commands=[](auto& writes){assert(writes.stage(0xffffef,0x4d)&&writes.stage(0xffffee,0x80000)&&writes.stage(0xffffed,3)&&writes.stage(0xffffec,d::Word(dsp_lab::sign_extend(0xd802c1,24))));};
 d::Channel0 channel;d::Clock clock;d::Journal writes;commands(writes);
 assert(d::arm(channel,clock,read,writes)==d::TransferStatus::unprepared);
 assert(channel.prepareActualDisabled(0,0,0,0,false));
 assert(d::arm(channel,clock,read,writes)==d::TransferStatus::clock);
 assert(clock.reset(100));
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 const auto armed=d::arm(channel,clock,read,writes);
 allocation_probe::trackAllocations=false;
 assert(armed==d::TransferStatus::applied&&!allocation_probe::allocations&&channel.active&&channel.completionAt==108);
 for(unsigned i=0;i<4;++i)assert(writes.latest(0x80000+i)==0x123456);
 assert(writes.latest(0xffffee)==0x80004&&clock.next()->at==108);
 assert(d::arm(channel,clock,read,writes)==d::TransferStatus::activeTransfer);
 const auto complete=[&](const auto& event,auto&)noexcept{return d::complete(event,channel,writes)==d::TransferStatus::applied;};
 assert(clock.advanceTo(107,1,complete)&&channel.active&&!channel.interruptPending);
 assert(clock.advanceTo(108,1,complete)&&!channel.active&&channel.interruptPending&&writes.latest(0xffffec)==0x5802c1);
 assert(d::complete(d::Clock::Event{108,0x18},channel,writes)==d::TransferStatus::invalidInput);
 d::Channel0 failed;assert(failed.prepareActualDisabled(0,0,0,0,false));d::Clock before;assert(before.reset(100));
 dsp_lab::runtime::FixedWriteJournal<d::Word,unsigned,5> limited;commands(limited);
 assert(d::arm(failed,before,read,limited)==d::TransferStatus::capacity&&limited.size()==4&&!failed.active&&!before.size()&&before.now()==100);
 d::Journal missingWords;commands(missingWords);const auto missing=[](d::Space,unsigned)->std::optional<d::Word>{return {};};
 assert(d::arm(failed,before,missing,missingWords)==d::TransferStatus::missingWord&&!failed.active&&!before.size()&&missingWords.size()==4);
 assert(before.reset(std::uint64_t(-2)));
 assert(d::arm(failed,before,read,missingWords)==d::TransferStatus::clock&&!failed.active&&!before.size()&&missingWords.size()==4);
 std::cout<<"PASS native resource DMA0 immediate fill, explicit instruction deadlines, latched IRQ, cold/overflow/missing/capacity rollback and zero allocations\n";
}
