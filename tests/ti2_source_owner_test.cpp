#include "virion/ti2_source_owner.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace so=virion::ti2::source_owner;
static auto words(const so::State& s) {
    std::array<std::int64_t,34> result{};unsigned at=0;
    for(const auto& e:s.envelopes)for(auto value:{e.envelope.level48,std::int64_t(e.envelope.stage),std::int64_t(e.marker),e.timer48})result[at++]=value;
    for(const auto& l:s.lfos)for(auto value:{l.rateBasis,l.unusedY0,l.phase,l.phaseHistory,l.waveHistory,l.randomHistory})result[at++]=value;
    return result;
}
static so::Part part() {
    so::Part p;p.originalR1=0x72000;
    for(unsigned i=0;i<4;++i) {
        auto& d=p.envelopes[i];d.partR1=p.originalR1+6*i;
        d.ordinary={{{0x10000,0x7fffff},{-0x800,0x400000},{0,0x400000},{0,-1},{-0x2000,0},{0,-1}}};
    }
    for(auto& l:p.lfos)l={0x100,0x4f51a,0,0x400000,0,0};
    p.lfo3FadeCoefficient=0x10000;return p;
}
int main() {
    auto p=part();so::State s;
    for(unsigned i=0;i<4;++i) {
        s.envelopes[i].envelope.level48=(std::int64_t(123+i)<<24)|0xabcdef;
        s.envelopes[i].envelope.stage=17+i;s.envelopes[i].marker=-1;s.envelopes[i].timer48=123456789;
    }
    const auto before=words(s);assert(so::initializeEnvelopes(s,p,-1)&&words(s)==before);
    assert(so::initializeEnvelopes(s,p,0));
    for(unsigned i=0;i<4;++i) {
        assert(s.envelopes[i].envelope.stage==p.originalR1-0x40+6*i);
        assert(s.envelopes[i].envelope.level48==before[i*4]);
        assert(s.envelopes[i].marker==0&&s.envelopes[i].timer48==123456789);
    }
    assert(so::initializeEnvelopes(s,p,0x10000));
    for(unsigned i=0;i<4;++i)assert(s.envelopes[i].envelope.level48==((i?0:std::int64_t(0x1000)<<24)|0xabcdef));
    virion::ti2::lfo_words::Resources resources;
    std::array<virion::ti2::lfo_words::Initialization,3> init{};
    for(auto& c:init){c.trigger=0x10000;c.initialPhase=0;c.partMode=1;}
    for(auto& l:p.lfos)l.flags=0x20000;
    assert(so::initializeLfos(s,p,init,resources));assert(s.lfos[2].unusedY0==-0x100000);
    virion::ti2::voice_work::Saved saved;
    saved.at(0x1f86)=0x7fffff;
    virion::ti2::voice_control::PreparedControls prepared;
    prepared.amplitudeVelocity=0x400000;prepared.panBase=0;
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for(unsigned tick=0;tick<128;++tick) {
        const auto output=so::service(s,p,tick%8,resources);assert(output);
        const auto controls=so::controls(*output,prepared,saved,0,1);assert(controls);
        assert(controls->amplitudeSource==output->words[0]&&controls->panModSource==output->words[5]&&controls->fade==saved.fade());
        if(tick==32){saved.at(0x1f84)=1;assert(so::release(s,p,saved));}
        if(tick==64){assert(so::initializeEnvelopes(s,p,0x10000));assert(so::initializeLfos(s,p,init,resources));}
    }
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    auto bad=p;bad.matrixEnabled=1;const auto settled=words(s);
    assert(!so::service(s,bad,2,resources)&&words(s)==settled);
    bad=p;bad.lfo1Matrix=-1;assert(!so::service(s,bad,2,resources)&&words(s)==settled);
    bad=p;bad.inputFollower=1;assert(!so::service(s,bad,2,resources)&&words(s)==settled);
    bad=p;bad.lfos[2].waveform=0;assert(!so::service(s,bad,2,resources)&&words(s)==settled);
    bad=p;bad.lfos[1].clock=1;assert(!so::service(s,bad,2,resources)&&words(s)==settled);
    bad=p;bad.envelopes[2].partR1=0;assert(!so::service(s,bad,2,resources)&&words(s)==settled);
    assert(!so::service(s,p,8,resources)&&words(s)==settled);
    for(auto& c:init)c.trigger=-1;
    for(auto& l:bad.lfos)l.waveform=0;
    bad=p;for(auto& l:bad.lfos)l.waveform=0;
    const auto old=s;assert(so::initializeLfos(s,bad,init,resources));
    auto expected=old;expected.lfos[2].unusedY0=-0x100000;assert(words(s)==words(expected));
    so::ControlOwner owner;assert(!owner.initialized());
    virion::ti2::EnvelopeTables envelope;envelope.hasVelocityGuard=true;
    virion::ti2::voice_control::PanModulationTable pan;
    const virion::ti2::voice_control::RawControls raw{0x400000,0,0x400000,0x400000,0,0};
    for(auto& c:init)c.trigger=0x10000;
    assert(owner.initialize({},p,raw,100,envelope,pan,init,resources,0x10000));
    const auto latched=owner.prepared().amplitudeVelocity;
    auto changed=raw;changed.amplitudeVelocity=0x7f0000;changed.panorama=0x7f0000;
    const auto oldSources=words(owner.state());assert(owner.refresh(p,changed,pan));
    assert(words(owner.state())==oldSources&&owner.prepared().amplitudeVelocity==latched);
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    assert(owner.beginGraph(saved));
    const auto visit=owner.visit(2,saved,0,1,resources);assert(visit);
    assert(visit->gain.amplitudeSource==visit->sources.amplitude());
    assert(visit->gain.panModSource==visit->sources.lfo2()&&visit->gain.fade==saved.fade());
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    const auto retained=words(owner.state());saved.at(0x1f86)=8388608;
    assert(!owner.visit(2,saved,0,0,resources)&&words(owner.state())==retained);
    std::array<so::Word,4> random{{0,1,-1,0x7fffff}};
    for(unsigned i=0;i<1000;++i)assert(so::randomizeFilterSeed(random));
    random[2]=8388608;const auto invalid=random;assert(!so::randomizeFilterSeed(random)&&random==invalid);
    std::cout<<"PASS original source-owner initialization/release/service/controls, zero allocations, unsupported branch atomicity\n";
}
