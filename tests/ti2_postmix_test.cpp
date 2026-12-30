#include "virion/ti2_postmix_resources.hpp"
#include "virion/ti2_postmix_single.hpp"
#include <cassert>
#include <iostream>
#include <sstream>
namespace pm=virion::ti2::postmix;
int main() {
    pm::Vector input{},output{};input.fill(1048576);output.fill(7);
    pm::History history;pm::DescriptorState descriptor;
    assert(pm::visit(input,output,4194304,4194304,history,descriptor)==pm::Status::applied);
    assert(history.target==2097152&&descriptor.active==6);
    for(auto v:output)assert(v==2097152);
    assert(pm::visit(input,output,4194304,4194304,history,descriptor)==pm::Status::applied);
    for(auto v:output)assert(v==4194304);
    input[0]=8388608;const auto frozen=output;const auto old=history.target;
    assert(pm::visit(input,output,1,1,history,descriptor)==pm::Status::invalidInput);
    assert(output==frozen&&history.target==old);
    input.fill(-8388608);descriptor.active=0;history.target=-8388608;
    assert(pm::visit(input,output,-8388608,-8388608,history,descriptor)==pm::Status::applied);
    for(auto v:output)assert(v==-8388608);
    assert(history.target==8388607);
    auto c=pm::coefficients(4194304,0,-8388608,-8388608);assert(c&&c->primary==4194304&&!c->secondaryVisit);
    c=pm::coefficients(4194304,1,4194304,0);assert(c&&c->primary==2097152&&!c->secondaryVisit);
    c=pm::coefficients(4194304,1,4194304,-4194304);assert(c&&c->secondary==-2097152&&c->secondaryVisit);
    pm::Resources resources;resources.descriptorCount=2;
    resources.descriptor[0]={0x51ec4,0x55440,0x520b7,12};
    resources.descriptor[1]={0x51ec9,0x55440,0x520b7,28};
    for(auto& r:resources.route)r={0x451ec4,0,1};
    assert(pm::validResources(resources));
    pm::Output bus;pm::State state;pm::Stereo stereo{};stereo[0].fill(1048576);stereo[1].fill(-1048576);
    pm::LiveCoefficients live{{{{0x520b7,4194304},{0,0},{0,0}}}};
    pm::RouteWords control{4194304,0,0,0,0x451ec4};
    assert(pm::process(resources,stereo,bus,control,live,state)==pm::Status::applied);
    for(unsigned i=0;i<64;++i)assert(bus.lane[12][i]==2097152&&bus.lane[28][i]==-2097152);
    auto unchanged=bus;
    // A repeated additive visit cannot silently use a Y history as X history.
    assert(pm::process(resources,stereo,bus,control,live,state)==pm::Status::invalidInput);
    assert(bus.lane==unchanged.lane);
    state.additiveHistoryAvailable=true;
    for(auto& h:state.additiveHistory)h.target=2097152;
    assert(pm::process(resources,stereo,bus,control,live,state)==pm::Status::applied);
    for(unsigned i=0;i<64;++i)assert(bus.lane[12][i]==4194304&&bus.lane[28][i]==-4194304);
    assert(pm::retire(resources,bus)==pm::Status::applied);
    assert(bus.descriptor[0].active==0&&bus.descriptor[0].clearCountdown==4);
    assert(bus.lane[12][0]==4194304);
    assert(pm::retire(resources,bus)==pm::Status::applied);
    assert(bus.descriptor[0].clearCountdown==3&&bus.lane[12][0]==0);
    for(unsigned n=0;n<5;++n)assert(pm::retire(resources,bus)==pm::Status::applied);
    assert(bus.descriptor[0].clearCountdown==0);
    pm::Stereo main{};assert(pm::mainStereoWords(bus,main));assert(main[0]==bus.lane[12]&&main[1]==bus.lane[28]);
    assert(!pm::masterVolumeWord(resources,0));
    resources.master[32]=8388607;
    assert(pm::masterVolumeWord(resources,0)==0);
    assert(!pm::masterVolumeWord(resources,0x7f0001));
    auto before=resources;std::istringstream malformed("VIRION_TI2_POSTMIX 1 0");
    assert(!pm::loadResources(malformed,resources));assert(resources.descriptorCount==before.descriptorCount);
    std::ostringstream text;text<<"VIRION_TI2_POSTMIX 2 2\n";
    for(unsigned i=0;i<2;++i){const auto& d=resources.descriptor[i];text<<d.address<<' '<<d.callback<<' '<<d.coefficientAddress<<' '<<d.lane<<'\n';}
    for(auto& r:resources.route)text<<r.encoded<<' '<<r.left<<' '<<r.right<<'\n';
    resources.master[32]=8388607;
    for(auto x:resources.master)text<<x<<'\n';
    std::istringstream good(text.str());assert(pm::loadResources(good,resources));
    std::istringstream trailing(text.str()+"0");assert(!pm::loadResources(trailing,resources));
    virion::ti2::EnvelopeTables tables;tables.hasSustainSlope=true;
    for(unsigned i=0;i<33;++i){tables.sustain[i]=int(std::int64_t(i)*i*8388607/1024);resources.master[i]=int(std::int64_t(i)*8388607/32);}
    pm::SingleSnapshot snapshot{{0x7f0000,0x500000,0x400000,0x7f0000,true},
        {false,true,true},0x451ec4,0,8388607,0,0x7f0000,0x741e5};
    pm::SingleOwner owner;assert(owner.initialize(resources,tables,snapshot));
    const auto full=owner.composedCoefficient();assert(full&&*full>0);
    auto result=owner.receive(tables,7,0x400000,{false,true,true});assert(result.write&&owner.composedCoefficient()<full);
    const auto reduced=owner.composedCoefficient();
    result=owner.receive(tables,7,0x7f0000,{true,true,true});assert(!result.write&&owner.composedCoefficient()==reduced);
    result=owner.receive(tables,11,0,{true,true,true});assert(result.write&&owner.snapshot().volume.field29Q16==0x7f0000);
    pm::Output finalBus;assert(owner.processOriginalPostFx(resources,stereo,finalBus,live)==pm::Status::applied);
    assert(owner.audioState().historyBanksAlias);
    assert(!owner.patchVolumeCoordinate(tables,std::nullopt));
    assert(owner.processOriginalPostFx(resources,stereo,finalBus,live)==pm::Status::invalidInput);
    assert(owner.patchVolumeCoordinate(tables,0x500000));
    assert(!owner.masterVolume(resources,0x7f0001));
    assert(owner.masterVolume(resources,0x7f0000));
    std::cout<<"PASS native POSTMIX word types, coefficient order, clipping, two history banks, descriptor epoch, transactional validation and private resource parsing\n";
}
