#include "virion/ti2_ordinary_envelope_bank.hpp"
#include "virion/ti2_canonical_voice_envelope.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <fstream>
#include <iostream>
#include <iterator>
#include <vector>

namespace t=virion::ti2;
namespace p=t::part_control;
static auto syntheticMetadata(){
    using M=virion::ti2_control_receivers::Metadata;
    std::array<std::uint8_t,M::byteSize> bytes{};
    const auto put=[&](unsigned i,unsigned value){for(unsigned j=0;j<4;++j)bytes[4*i+j]=std::uint8_t(value>>(8*j));};
    for(unsigned i=0;i<8;++i)put(i,M::header[i]);
    for(unsigned i=0;i<512;++i){put(8+2*i,0x101);put(9+2*i,1);}
    put(8+2*153,0x51afb);put(9+2*153,0);
    for(auto r:p::receivers)put(8+2*r.ordinal,r.callback);
    return *M::parse(bytes.data(),bytes.size());
}
static bool same(const t::amp_envelope::State& a,const t::amp_envelope::State& b){
    return a.envelope.level48==b.envelope.level48 && a.envelope.stage==b.envelope.stage &&
        a.marker==b.marker && a.timer48==b.timer48;
}
// Cross-check the streaming adapter against the independently recovered
// register/memory implementation of P29B, including both fractional words.
// This supplies an explicit synthetic physical row, not a production identity.
static void checkVisit(t::OrdinaryEnvelope& envelope,unsigned shift){
    namespace c=t::canonical_voice_envelope;
    constexpr unsigned physical=0x50;
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    const auto before=envelope.state();
    const auto& descriptors=envelope.descriptors();
    const auto high=[](std::int64_t value){return std::int32_t(dsp_lab::sign_extend((std::uint64_t(value)>>24)&0xffffffu,24));};
    const auto low=[](std::int64_t value){return std::int32_t(dsp_lab::sign_extend(std::uint64_t(value)&0xffffffu,24));};
    const std::array<std::int32_t,3> x{{high(before.envelope.level48),std::int32_t(before.envelope.stage),high(before.timer48)}};
    const std::array<std::int32_t,3> y{{low(before.envelope.level48),before.marker,low(before.timer48)}};
    const auto read=[&](c::Space space,unsigned address)->std::optional<std::int32_t>{
        if(address>=physical && address<physical+3)return (space==c::Space::x?x:y)[address-physical];
        if(space==c::Space::y && address==0x4856b)return std::int32_t(shift);
        if(space==c::Space::y && address>=0x4000)address-=0x169;
        const auto descriptor=descriptors.at(address);
        if(!descriptor)return {};
        return space==c::Space::x?descriptor->coefficient:descriptor->target;
    };
    const auto advance=[](unsigned address,int offset,unsigned modulo){
        return dsp_lab::runtime::advanceDsp56300Address24(address,offset,modulo,dsp_lab::runtime::AddressDirection::add);
    };
    c::Registers registers;registers.r[0]=physical;registers.m.fill(0xffffff);
    c::Journal journal;c::Result result;
    assert(c::process(c::Entry::envelope,registers,read,journal,result,advance)==c::Status::applied);
    const auto current=[&](c::Space space,unsigned address){
        const auto written=journal.latest(t::wave_cache::key(space,address));
        return written?*written:*read(space,address);
    };
    const auto wide=[&](unsigned address){
        return std::int64_t(current(c::Space::x,address))*unit+
            std::int64_t(std::uint32_t(current(c::Space::y,address))&0xffffffu);
    };
    auto expected=before;expected.envelope.level48=wide(physical);
    expected.envelope.stage=std::uint32_t(current(c::Space::x,physical+1));
    expected.marker=current(c::Space::y,physical+1);expected.timer48=wide(physical+2);
    const auto returned=envelope.visit(shift);
    assert(returned && *returned==registers.a/unit && same(envelope.state(),expected));
}
int main(int argc,char** argv){
    p::Resources resources;resources.envelope.hasSustainSlope=true;
    resources.envelope.attack.fill(0x400000);resources.envelope.decay.fill(0x400000);
    for(unsigned i=0;i<33;++i)resources.envelope.sustain[i]=std::int32_t(i*200000);
    for(auto& b:resources.ordinary)b={{{0x400000,0x7fffff},{-0x400000,0},
        {0,256},{1,-65536},{-0x400000,0},{-0x100000,-0x100000}}};
    resources.shared[4]={2048,0};resources.shared[5]={2048,-0x100000};
    resources.shared[6]={0,0};resources.shared[7]={1,-65536};
    auto metadata=syntheticMetadata();
    if(argc==3){
        std::ifstream input(argv[1],std::ios::binary);
        std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(input)),{});
        const auto parsed=p::Resources::parse(bytes.data(),bytes.size());assert(parsed);resources=*parsed;
        std::ifstream receivers(argv[2],std::ios::binary);
        const auto decoded=virion::ti2_control_receivers::loadMetadata(receivers);assert(decoded);metadata=*decoded;
    }else assert(argc==1);
    for(const auto rate:{0x4406f7,0x3e8000}){
        p::Globals global;global.rate484B5=rate;global.shared=resources.shared;
        t::OrdinaryEnvelopeBank bank;
        assert(bank.initialize(resources,metadata,0x74040,64*65536,0));
        for(const auto& receiver:p::receivers){
            const unsigned value=receiver.stage==2?32:receiver.stage==3?64:0;
            assert(bank.receive(receiver.ordinal,std::int32_t(value*65536),global)==p::Status::applied);
        }
        std::array<t::OrdinaryEnvelope,4> envelopes;
        std::array<std::uint64_t,4> revisions{};
        for(unsigned i=0;i<4;++i){
            assert(bank.synchronize(envelopes[i],i,global,revisions[i]));envelopes[i].start();
            assert(envelopes[i].state().highWord()==(i?0:0x1000));
            unsigned visits=0;
            while(envelopes[i].state().envelope.stage!=envelopes[i].descriptors().partR1-0x3e && visits++<10000)
                checkVisit(envelopes[i],2);
            assert(visits<10000);
        }
        auto& filter=envelopes[1];
        assert(bank.receive(56,48*65536,global)==p::Status::applied);
        assert(bank.synchronize(filter,1,global,revisions[1]));
        assert(filter.state().envelope.stage==0xb16);
        assert(filter.visit(2));
        const auto oldFilterRevision=revisions[1];
        // A different retained part updates the ONE executing DSP shared bank.
        t::OrdinaryEnvelopeBank other;
        assert(other.initialize(resources,metadata,0x75040,64*65536,0));
        assert(other.receive(338,96*65536,global)==p::Status::applied);
        assert(bank.synchronize(filter,1,global,revisions[1]) && revisions[1]==oldFilterRevision);
        assert(filter.descriptors().internal[4].target==other.descriptors(2,global)->ordinary[1].target);
        auto expected=filter.state();
        const auto expectedWord=t::amp_envelope::service(expected,filter.descriptors(),2);
        assert(filter.visit(2)==expectedWord && same(filter.state(),expected));
        const auto before=filter.state();filter.start(-1);filter.release(false);
        assert(same(filter.state(),before) && !filter.released());
        assert(!filter.visit(8) && same(filter.state(),before));
        filter.start(0);
        assert(filter.state().envelope.level48==before.envelope.level48 && filter.state().timer48==before.timer48);
        filter.release(true);
        assert(filter.released() && filter.state().envelope.stage==filter.descriptors().partR1-0x3c);
        checkVisit(filter,2);
        // Every admitted original owner call executes its pointer write. The
        // adapter must not hide it behind a native one-shot note-off flag.
        filter.release(true);
        assert(filter.state().envelope.stage==filter.descriptors().partR1-0x3c);
        const auto retainedRevision=revisions[1];
        const auto retainedState=filter.state();
        assert(!bank.visit(filter,4,global,revisions[1],2));
        assert(!bank.visit(filter,1,global,revisions[1],8));
        assert(revisions[1]==retainedRevision && same(filter.state(),retainedState));
        assert(other.receive(338,24*65536,global)==p::Status::applied);
        assert(bank.visit(filter,1,global,revisions[1],2));
        assert(filter.descriptors().internal[4].target==other.descriptors(2,global)->ordinary[1].target);
        assert(revisions[1]==retainedRevision);
        auto invalid=filter.descriptors();invalid.ordinary[0].target=8388608;
        const auto frozen=filter.state();assert(!filter.update(invalid,true)&&same(filter.state(),frozen));
        const auto revision=bank.sustainRevision(1);
        const auto shared=global.shared;
        assert(bank.receive(56,-1,global)==p::Status::invalidInput && bank.sustainRevision(1)==revision);
        for(unsigned i=0;i<shared.size();++i)assert(shared[i].target==global.shared[i].target && shared[i].coefficient==global.shared[i].coefficient);
        allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
        for(unsigned raw=0;raw<128;++raw)for(const auto receiver:p::receivers){
            assert(bank.receive(receiver.ordinal,std::int32_t(raw*65536),global)==p::Status::applied);
            for(unsigned i=0;i<4;++i){assert(bank.synchronize(envelopes[i],i,global,revisions[i]));checkVisit(envelopes[i],raw%8);}
        }
        allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
        const auto state=envelopes[3].state();const auto retiredRevision=revisions[3];
        envelopes[3].retire();
        assert(!bank.visit(envelopes[3],3,global,revisions[3],2));
        assert(same(envelopes[3].state(),state) && revisions[3]==retiredRevision);
    }
    std::cout<<"PASS ordinary four-envelope descriptors against canonical P29B state/output, two native rate words, all eight shifts, cross-part shared bank, live retarget, admitted repeated release and allocation-free 20x128 receiver sweep\n";
}
