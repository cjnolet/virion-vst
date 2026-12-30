#include "virion/ti2_voice_two_pass.hpp"
#include "virion/ti2_split_filter_words.hpp"
#include <cassert>
#include <iostream>
namespace gain=virion::ti2::voice_gain;
namespace bus=virion::ti2::insert_bus;
int main() {
    gain::Controls controls;controls.voiceControl=123;controls.amplitudeBase=4194304;
    controls.fade=8388607;controls.panControlDepth=4194304;
    const auto savedControl=controls.voiceControl;
    gain::PanCoefficients pan{{{4194304,0,0}},{{4194304,0,0}}};
    gain::TwoPassHistory history{};bus::Ring l{},r{};
    std::array<std::int32_t,4> x{{100,200,300,400}},y{{-100,-200,-300,-400}};
    std::uint32_t dirty=1;
    const auto result=gain::processTwoPass(controls,pan,history,x.data(),y.data(),4,0,0,
                                         dirty,l,r,1535,2);
    assert(result.status==gain::VectorStatus::applied && dirty==0);
    assert(controls.voiceControl==savedControl && x==y);
    assert(result.pass[0].effectiveDirty==0 && result.pass[1].effectiveDirty==0);
    assert(history.pass[0].gain==controls.fade && history.pass[1].gain==controls.fade);
    const auto oldL=l,oldR=r;const auto oldX=x;
    const auto oldHistory=history;dirty=3;
    auto bad=controls;bad.fade=8388608;
    assert(gain::processTwoPass(bad,pan,history,x.data(),y.data(),4,0,0,dirty,l,r,0,2).status==gain::VectorStatus::invalidInput);
    assert(l==oldL && r==oldR && x==oldX && dirty==3 && history.pass[0].gain==oldHistory.pass[0].gain);
    assert(gain::processTwoPass(controls,pan,history,x.data(),y.data(),1,0,0,dirty,l,r,0,2).status==gain::VectorStatus::invalidInput);
    assert(gain::processTwoPass(controls,pan,history,x.data(),x.data(),4,0,0,dirty,l,r,0,2).status==gain::VectorStatus::invalidInput);
    assert(gain::processTwoPass(controls,pan,history,x.data(),y.data(),4,0,0,dirty,l,l,0,2).status==gain::VectorStatus::invalidInput);
    // Ordinary source/gain output is exactly the existing processVector API.
    gain::History a{},b{};auto xa=x,xb=x;auto da=dirty,db=dirty;
    auto ordinary=gain::processVector(controls,pan,a,xa.data(),4,0x7f0000,4194304,0xa92,da);
    auto connected=gain::processAndAccumulate(controls,pan,b,xb.data(),4,0x7f0000,4194304,0xa92,db,l,r,0,2);
    assert(ordinary.status==connected.status && xa==xb && da==db && a.gain==b.gain && a.left==b.left && a.right==b.right);
    assert(ordinary.trace.targets.left==connected.trace.targets.left && ordinary.trace.targets.right==connected.trace.targets.right);
    const auto before=l;
    assert(gain::processAndAccumulate(controls,pan,b,xb.data(),4,0,0,0x50201,db,l,r,0,2).status==gain::VectorStatus::twoPassRequired);
    assert(l==before);
    gain::SplitSourceState state;
    gain::SplitSourceCoefficients identity{4194304,0,0,0,0};
    auto filtered=y;
    assert(gain::processSplitSource(filtered.data(),4,identity,state) && filtered==y);
    assert(state.y[0]==y[3] && state.y[1]==y[2] && state.y[2]==y[3] && state.y[3]==y[2]);
    assert(gain::processSplitSource(filtered.data(),3,identity,state));
    assert(state.y[0]==y[1] && state.y[1]==y[2] && state.y[2]==y[1] && state.y[3]==y[2]);
    const auto stateBefore=state.y,filteredBefore=filtered;
    identity.f1=8388608;
    assert(!gain::processSplitSource(filtered.data(),4,identity,state) && state.y==stateBefore && filtered==filteredBefore);
    auto exchanged=y;
    assert(gain::exchangeSplitVectors(filtered.data(),exchanged.data(),4) && exchanged==filteredBefore);
    std::cout<<"PASS two-pass control restore, source replacement, dirty sharing, invalid atomicity, ordinary source/gain null\n";
}
