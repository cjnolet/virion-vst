#include "virion/ti2_work_retirement.hpp"
#include "ti2_work_retirement_fixture.hpp"
#include "allocation_probe.hpp"
#include <array>
#include <cassert>
#include <iostream>
#include <vector>
namespace r=virion::ti2::resource_completion;
using Owner=retirement_test::Owner;
static void bind(Owner::State& s,std::array<r::Word,512>& words) {
    auto& m=s.resourceManager;m.configured=true;m.heap={words.data(),0x76000,words.size()};
    m.free.base=m.free.end=0x53983;m.free.limit=0x53b03;
    m.originalR3=0x1234;
    for(const auto& b:s.resources)if(b.identity){words[b.identity-0x76000]=b.length;words[b.identity-0x76000+1]=r::pointer(b.next);}
}
int main() {
    auto s=retirement_test::fixture();std::array<r::Word,512> words;words.fill(123);
    s.resources[0]={0x76000,0x76040,8};s.resources[1]={0x76040,0x76080,2};
    s.resources[2]={0x76080,0,12};s.works[0].saved.at(0x1f8a)=0x76000;bind(s,words);
    Owner owner(s);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    const auto retired=owner.retire(*owner.handle(0x70000));assert(retired.retired);
    assert(owner.state().resourceHead53B09==0x76000&&owner.state().resourceBusy53B0B==0x76000&&owner.state().resourceTail53B0A==0x76080);
    for(unsigned i=2;i<8;++i)assert(words[i]==0);
    assert(words[8]==123&&words[0]==8&&words[1]==0x76040);
    const auto first=owner.resourceDmaToken();assert(first&&first->block==0x76000);
    assert(owner.state().resourceManager.dma.counter==5&&owner.state().resourceManager.dma.destination==0x76008);
    assert(owner.serviceResources()==r::Status::applied&&owner.state().resourceManager.free.total==0);
    assert(owner.completeResourceDma(*first)==r::Status::applied);
    const auto second=owner.resourceDmaToken();assert(second&&second->block==0x76080&&second->issue!=first->issue);
    assert(owner.completeResourceDma(*first)==r::Status::staleEvent);
    assert(owner.state().resourceBusy53B0B==0x76080&&owner.state().resourceCursor53B0C==0);
    assert(owner.serviceResources()==r::Status::applied);
    assert(owner.state().resourceHead53B09==0x76080&&owner.state().resourceManager.free.total==10);
    assert(words[0]==0&&words[1]==0&&words[0x40]==0&&words[0x41]==0);
    assert(owner.completeResourceDma(*second)==r::Status::applied&&!owner.resourceDmaToken());
    assert(owner.serviceResources()==r::Status::applied&&owner.state().resourceHead53B09==0&&owner.state().resourceTail53B0A==0);
    assert(owner.state().resourceManager.free.total==22);
    for(const auto& block:owner.state().resources)assert(!block.identity);
    assert(owner.state().resourceManager.savedChain53B0D==0x1f8a&&owner.state().resourceManager.savedR3_53B07==0x1234);
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    const auto allocation=owner.allocateResource(4,0);
    assert(allocation.status==r::Status::applied&&allocation.first==0x76002&&allocation.chain==0x76000);
    assert(words[0]==6&&words[1]==0&&owner.state().resourceManager.free.total==16);
    const auto linked=owner.allocateResource(0,r::pointer(allocation.chain));
    assert(linked.status==r::Status::applied&&linked.first==0x76008&&linked.chain==0x76006);
    assert(words[6]==2&&words[7]==0x76000&&owner.state().resourceManager.free.total==14);
    auto recurrent=retirement_test::fixture();recurrent.resources={};
    std::array<r::Word,512> recurrentWords{};bind(recurrent,recurrentWords);
    recurrent.resourceManager.free.entries[0]={0x76000,512};
    recurrent.resourceManager.free.end+=2;recurrent.resourceManager.free.total=512;
    for(unsigned cycle=0;cycle<100;++cycle) {
        const auto block=r::allocate(recurrent,r::Word(1+cycle%32),0);assert(block.status==r::Status::applied);
        r::Word chain=r::pointer(block.chain);assert(r::defer(recurrent,chain,0x1f8a)==r::Status::applied);
        const auto token=recurrent.resourceManager.dma.token();assert(token&&r::complete(recurrent,*token)==r::Status::applied);
        assert(r::service(recurrent)==r::Status::applied&&recurrent.resourceManager.free.total==512);
        for(const auto& entry:recurrent.resources)assert(!entry.identity);
    }
    // Whole-retirement failure must not clear an earlier valid payload or
    // mutate work/physical/list state when a later chain identity is absent.
    auto bad=retirement_test::fixture();std::array<r::Word,512> untouched;untouched.fill(321);
    bad.resources[0]={0x76000,0x76100,8};bad.works[0].saved.at(0x1f8a)=0x76000;bind(bad,untouched);
    const auto before=untouched;Owner rejected(bad);
    assert(rejected.retire(*rejected.handle(0x70000)).status==virion::ti2::work_retirement::Status::missingIdentity);
    assert(untouched==before&&rejected.state().works[0].occupied&&rejected.state().count5412E==4);
    // Original one-following-bin coalescence and untouched trailing entries.
    auto free=s.resourceManager;free.free.end=free.free.base+4;free.free.total=30;
    free.free.entries[0]={0x76000,10};free.free.entries[1]={0x76014,20};
    free.free.entries[2]={77,-8};
    assert(r::freeInterval(free,0x7600a,10)==r::Status::applied);
    assert(free.free.end==free.free.base+2&&free.free.entries[0].size==40&&free.free.entries[1].first==77&&free.free.entries[1].size==-8);
    assert(free.free.entries[2].first==77&&free.free.total==40);
    auto low=s.resourceManager;low.free.end=low.free.base+4;low.free.total=50;
    low.free.entries[0]={0x76000,20};low.free.entries[1]={0x76080,30};auto high=low;
    const auto a=r::allocateInterval(low,20),b=r::allocateInterval(high,20,true);
    assert(a.status==r::Status::applied&&a.first==0x76000&&low.free.entries[0].size==0);
    assert(b.status==r::Status::applied&&b.first==0x7608a&&high.free.entries[1].size==10);
    const auto unchanged=high.free.total;assert(r::allocateInterval(high,100,true,true).status==r::Status::exhausted&&high.free.total==unchanged);
    auto full=s.resourceManager;full.free.end=full.free.limit;full.free.total=192*4;
    for(unsigned i=0;i<192;++i)full.free.entries[i]={0x80000+8*i,4};
    assert(r::freeInterval(full,0x80000+8*190+4,4)==r::Status::applied);
    assert(full.free.end==0x53b01&&full.free.entries[190].size==12);
    assert(full.free.entries[191].first==0x53983&&full.free.entries[191].size==0x53b01);
    // Fixed original heap geometry; private bytes are supplied only at setup.
    r::BootResource boot;boot.tableBase=0x53983;boot.tableLimit=0x53b03;
    boot.first=0x6f8bd;boot.size=0x50743;boot.initial[191]={0x123456,-123};
    std::array<std::uint8_t,r::BootResource::byteSize> bytes{};
    const std::array<unsigned,8> header{{0x52434d56,1,192,6,0x53c3b,0x53b8c,0xdb5,0xd802c1}};
    for(unsigned j=0;j<header.size();++j)for(unsigned k=0;k<4;++k)bytes[j*4+k]=std::uint8_t(header[j]>>(8*k));
    unsigned index=0;const auto put=[&](unsigned value){for(unsigned k=0;k<3;++k)bytes[32+index*3+k]=std::uint8_t(value>>(8*k));++index;};
    put(boot.tableBase);put(boot.tableLimit);put(boot.first);put(unsigned(boot.size));put(0);put(0);
    for(const auto& entry:boot.initial){put(entry.first);put(unsigned(entry.size));}
    auto parsed=r::BootResource::parse(bytes.data(),bytes.size());assert(parsed&&parsed->initial[191].size==-123);
    assert(!r::BootResource::parse(nullptr,bytes.size())&&!r::BootResource::parse(bytes.data(),bytes.size()-1));
    bytes[0]^=1;assert(!r::BootResource::parse(bytes.data(),bytes.size()));bytes[0]^=1;
    bytes[32+6]=0;assert(!r::BootResource::parse(bytes.data(),bytes.size()));
    std::vector<r::Word> storage(unsigned(boot.size)+2,999);
    Owner::State cold;cold.resourceCursor53B0C=0x76543;cold.resourceManager.savedR3_53B07=55;
    const r::HeapWords heap{storage.data(),boot.first,unsigned(boot.size)};
    assert(r::initialize(cold,boot,heap,-77)==r::Status::applied);
    assert(cold.resourceManager.free.entries[0].first==boot.first&&cold.resourceManager.free.total==boot.size);
    assert(cold.resourceManager.free.entries[191].size==-123&&cold.resourceCursor53B0C==0x76543&&cold.resourceManager.savedR3_53B07==55);
    assert(storage[0]==-77&&storage[unsigned(boot.size)-1]==-77&&storage[unsigned(boot.size)]==999);
    assert(r::initialize(cold,boot,heap,12)==r::Status::invalidState&&storage[0]==-77);
    cold.resourceManager.configured=false;cold.resources[0].identity=boot.first;
    assert(r::initialize(cold,boot,heap,12)==r::Status::invalidState&&storage[0]==-77);
    std::cout<<"PASS resource free bins, actual payload clear, DMA event chaining, short nodes, CPU completion and outer-retirement atomicity\n";
}
