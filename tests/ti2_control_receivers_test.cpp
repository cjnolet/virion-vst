#include "virion/ti2_control_receivers.hpp"
#include "allocation_probe.hpp"
#include <cstdlib>
#include <iostream>
#include <sstream>
#include <vector>
namespace r=virion::ti2_control_receivers;
void check(bool ok,const char* message){if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}}
std::vector<std::uint8_t> fixture(){
    std::vector<std::uint8_t> bytes(r::Metadata::byteSize);
    const auto store=[&](unsigned index,std::uint32_t value){for(unsigned i=0;i<4;++i)bytes[index*4+i]=std::uint8_t(value>>(8*i));};
    for(unsigned i=0;i<r::Metadata::header.size();++i)store(i,r::Metadata::header[i]);
    for(unsigned i=0;i<r::count;++i){store(8+2*i,0x20000+4*(i%16));store(9+2*i,i%3!=0);}
    store(8+2*r::modeOrdinal,0x51afb);store(9+2*r::modeOrdinal,0);
    return bytes;
}
int main(){
    auto bytes=fixture();auto meta=r::Metadata::parse(bytes.data(),bytes.size());check(bool(meta),"synthetic metadata parses");
    check(!r::Metadata::parse(nullptr,bytes.size())&&!r::Metadata::parse(bytes.data(),bytes.size()-1),"null/truncated data rejected");
    auto bad=bytes;bad.push_back(0);check(!r::Metadata::parse(bad.data(),bad.size()),"trailing data rejected");
    bad=bytes;bad[0]^=1;check(!r::Metadata::parse(bad.data(),bad.size()),"wrong header rejected");
    bad=bytes;bad[4*(9+2*40)]=2;check(!r::Metadata::parse(bad.data(),bad.size()),"invalid eligibility bits rejected");
    bad=bytes;bad[4*(9+2*r::modeOrdinal)]=1;check(!r::Metadata::parse(bad.data(),bad.size()),"mode cannot be queued");
    bad=bytes;bad[4*(8+2*40)+3]=1;check(!r::Metadata::parse(bad.data(),bad.size()),"callback outside original mapped domain rejected");
    std::string encoded(reinterpret_cast<const char*>(bytes.data()),bytes.size());std::istringstream stream(encoded);
    check(bool(r::loadMetadata(stream)),"bounded stream load");
    std::istringstream extra(encoded+"x");check(!r::loadMetadata(extra),"bounded stream rejects trailing byte");
    std::istringstream shortInput(encoded.substr(1));check(!r::loadMetadata(shortInput),"bounded stream rejects short resource");
    for(unsigned i=0;i<r::count;++i){auto b=meta->binding(i);check(bool(b)&&r::Metadata::ordinal(b->descriptor)==i,"all canonical descriptors round trip");check(!b->specialZeroContext(0),"canonical descriptors never equal special descriptor");}
    check(!meta->binding(512)&&!r::Metadata::ordinal(r::valueBase)&&!r::Metadata::ordinal(r::valueBase+2),"ordinal/address bounds enforced");
    const r::Binding special{r::specialDescriptor,0x13000,true},wrong{0x47ba2,r::specialDescriptor,true};
    check(special.specialZeroContext(0)&&!special.specialZeroContext(1)&&!wrong.specialZeroContext(0),"special case keys descriptor not callback code");
    r::Ingress ingress;unsigned calls=0;std::array<r::ReceiverWord,2048> observed{};
    const auto apply=[&](r::ReceiverWord word){if(calls<observed.size())observed[calls]=word;++calls;};
    check(ingress.receive(40,1,apply).status==r::Status::missingMetadata && !calls,"missing metadata explicitly unavailable");
    check(ingress.configure(*meta)==r::Status::applied,"immutable setup publishes resource");
    check(!ingress.authored(40)&&!ingress.dispatched(40),"unobserved receiver values remain unknown");
    check(ingress.configure(r::Metadata{})==r::Status::invalidMetadata && ingress.ready(),"invalid publication preserves prior resource");
    check(ingress.receive(153,1<<16,apply).status==r::Status::applied && ingress.scheduler().modeWord()==0x10000,"mode153 applies its direct callback");
    check(!ingress.receive(39,50<<16,apply).queued,"callback first-word zero dispatches directly");
    check(ingress.receive(40,127<<16,apply).queued,"eligible first edit enters original queue");
    check(ingress.receive(40,32<<16,apply).queued,"eligible repeated edit retains receiver");
    check(*ingress.authored(40)==(32<<16)&&*ingress.dispatched(40)==(127<<16),"authored target stays separate from audible current");
    ingress.ordinaryTick(4,apply);check(*ingress.authored(40)==(32<<16)&&*ingress.dispatched(40)<(127<<16),"service callback never overwrites authored target");
    auto working=ingress;const auto primaryCurrent=ingress.dispatched(40);
    working.ordinaryTick(4,apply);
    check(ingress.dispatched(40)==primaryCurrent && working.dispatched(40)!=primaryCurrent &&
          working.authored(40)==ingress.authored(40),"copied working replay cannot advance primary history or authored targets");
    auto workingScheduler=ingress.scheduler();const auto primaryRecord=ingress.scheduler().records()[0];
    workingScheduler.ordinaryTick(4,[&](unsigned descriptor,std::int32_t word){
        check(ingress.dispatchWorkingCurrent(descriptor,word,apply)==r::Status::applied,"working word resolves through canonical callback binding");
    });
    check(ingress.dispatched(40)!=primaryCurrent && *ingress.authored(40)==(32<<16) &&
          ingress.scheduler().records()[0].current==primaryRecord.current &&
          ingress.scheduler().records()[0].increment==primaryRecord.increment,"working audible dispatch preserves primary records and authored state");
    check(ingress.dispatchWorkingCurrent(r::valueBase,0,apply)==r::Status::invalidOrdinal &&
          ingress.dispatchWorkingCurrent(meta->binding(153)->descriptor,0,apply)==r::Status::invalidMode,"invalid working callbacks are rejected");
    check(meta->binding(40)->callback==meta->binding(88)->callback,"fixture has code aliases");
    ingress.receive(88,12<<16,apply);ingress.receive(88,90<<16,apply);
    check(*ingress.authored(88)==(90<<16)&&*ingress.dispatched(88)==(12<<16)&&*ingress.authored(40)==(32<<16),"code aliases keep separate descriptor histories");
    const auto before=calls;check(ingress.receive(512,0,apply).status==r::Status::invalidOrdinal && ingress.receive(40,-1,apply).status==r::Status::invalidWord && ingress.receive(153,21<<16,apply).status==r::Status::invalidMode && ingress.receive(153,(1<<16)+1,apply).status==r::Status::invalidMode && calls==before,"invalid ingress is atomic");
    check(ingress.ordinaryTick(9,apply)==r::Status::invalidShift&&calls==before,"invalid shift does not service queue");
    auto changedBytes=bytes;changedBytes[4*(9+2*40)]=0;
    auto changed=r::Metadata::parse(changedBytes.data(),changedBytes.size());check(bool(changed),"changed observed eligibility map parses");
    const auto previousTarget=ingress.authored(40),previousCurrent=ingress.dispatched(40);
    const auto record=ingress.scheduler().records()[0];
    check(ingress.updateMetadata(*changed)==r::Status::applied && ingress.authored(40)==previousTarget &&
          ingress.dispatched(40)==previousCurrent && ingress.scheduler().records()[0].current==record.current &&
          ingress.scheduler().records()[0].increment==record.increment,"metadata publication preserves original receiver history");
    check(!ingress.receive(40,91<<16,apply).queued && *ingress.dispatched(40)==(91<<16),"updated ineligible callback uses original immediate route");
    ingress.configure(*meta);ingress.receive(153,4<<16,apply);ingress.receive(40,10<<16,apply);ingress.receive(40,100<<16,apply);
    const auto quantized=calls;ingress.ordinaryTick(4,apply);ingress.musicalTick(true,false,false,apply);ingress.musicalTick(true,false,false,apply);
    check(calls==quantized&&*ingress.authored(40)==(100<<16)&&*ingress.dispatched(40)==(10<<16),"musical target waits without changing authored state");
    ingress.musicalTick(true,false,false,apply);check(*ingress.dispatched(40)==(100<<16),"original musical subdivision flushes current");
    ingress.configure(*meta);ingress.receive(153,3<<16,apply);ingress.receive(40,10<<16,apply);ingress.receive(40,100<<16,apply);ingress.noteOn(apply);
    check(*ingress.dispatched(40)==(100<<16)&&*ingress.authored(40)==(100<<16),"note flush reaches target without feedback into host state");
    ingress.configure(*meta);ingress.receive(153,1<<16,apply);
    for(unsigned i=0,used=0;used<16;++i)if(meta->binding(i)->eligible){check(ingress.receive(i,0,apply).queued,"all original queue slots available");++used;}
    check(!ingress.receive(100,20<<16,apply).queued&&*ingress.dispatched(100)==(20<<16),"exhaustion follows original direct dispatch");
    ingress.configure(*meta);ingress.receive(153,1<<16,apply);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned i=0;i<1000;++i){ingress.receive(40,int(i%128)<<16,apply);ingress.ordinaryTick(4,apply);}
    allocation_probe::trackAllocations=false;check(!allocation_probe::allocations,"raw ingress/services allocate nothing");
    ingress.clearMetadata();check(!ingress.ready()&&!ingress.authored(40)&&!ingress.dispatched(40),"explicit setup clear discards resource and fresh-instance state");
    check(ingress.updateMetadata(*meta)==r::Status::missingMetadata,"runtime metadata update cannot implicitly create a fresh instance");
    std::cout<<"PASS: private receiver resource, canonical identities/aliases, authored/current separation, modes/ticks, bounds and zero allocations\n";
}
