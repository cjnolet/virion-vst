#include "virion/ti2_insert_bus.hpp"
#include <array>
#include <cassert>
#include <cstdint>
#include <iostream>
namespace bus=virion::ti2::insert_bus;
int main() {
    constexpr std::int32_t half=4194304,unity=8388607;
    std::array<std::int32_t,64> one{},two{};one.fill(1);two.fill(2);
    bus::Ring separate{},combined{};bus::VoiceHistory a{half},b{half},c{half};
    assert(bus::accumulateVoice(separate,0,one.data(),64,half,unity,6,a)==bus::Status::applied);
    assert(bus::accumulateVoice(separate,0,one.data(),64,half,unity,6,b)==bus::Status::applied);
    assert(bus::accumulateVoice(combined,0,two.data(),64,half,unity,6,c)==bus::Status::applied);
    // Both floating sums before quantization are one Q23 word. The original
    // separate per-voice MACR transfers yield zero; the combined voice yields
    // one. No scalar conversion of their equal floating sum recovers both.
    for(unsigned i=0;i<64;++i){assert(separate[i]==0);assert(combined[i]==1);}
    const auto saved=combined;const auto savedHistory=c.previousTarget;
    two[63]=8388608;
    assert(bus::accumulateVoice(combined,1535,two.data(),64,half,unity,6,c)==bus::Status::invalidInput);
    assert(combined==saved && c.previousTarget==savedHistory);
    two[63]=2;
    assert(bus::accumulateVoice(combined,1536,two.data(),64,half,unity,6,c)==bus::Status::invalidInput);
    assert(bus::accumulateVoice(combined,0,nullptr,64,half,unity,6,c)==bus::Status::invalidInput);
    assert(bus::accumulateVoice(combined,0,two.data(),0,half,unity,6,c)==bus::Status::invalidInput);
    assert(bus::accumulateVoice(combined,0,two.data(),64,half,unity,10,c)==bus::Status::invalidInput);
    assert(combined==saved && c.previousTarget==savedHistory);
    // Original 56-bit ADD wrap becomes reachable in the extended vector API.
    // The independent firmware oracle checks this arithmetic across all shifts.
    std::array<std::int32_t,512> large{};large.fill(half);
    bus::Ring overflow{};bus::VoiceHistory crossing{-8388607};
    assert(bus::accumulateVoice(overflow,0,large.data(),512,unity,unity,0,crossing)==bus::Status::applied);
    assert(overflow[0]==-4194304 && overflow[256]==4194304 && overflow[257]==-4194304);
    const auto savedOverflow=overflow;const auto savedCrossing=crossing.previousTarget;
    assert(bus::accumulateVoice(overflow,0,large.data(),513,unity,unity,9,crossing)==bus::Status::invalidInput);
    assert(overflow==savedOverflow && crossing.previousTarget==savedCrossing);
    // Original stable-gain one-word ring split carries the last loaded source
    // into its second span. A ramp takes the original separate branch.
    bus::Ring wrap{};bus::VoiceHistory stable{half};two[0]=2;two[1]=8;two[2]=16;
    assert(bus::accumulateVoice(wrap,1535,two.data(),3,half,unity,6,stable)==bus::Status::applied);
    assert(wrap[1535]==1 && wrap[0]==1 && wrap[1]==4);
    bus::Ring rail{};rail.fill(8388607);bus::VoiceHistory sentinel;
    assert(bus::accumulateVoice(rail,1472,one.data(),64,unity,unity,6,sentinel)==bus::Status::applied);
    for(auto value:rail)assert(value==8388607);
    assert(sentinel.previousTarget==8388606);
    bus::InsertVector copied{};
    assert(bus::takeInsertVector(rail,1472,copied)==bus::Status::applied);
    for(unsigned i=0;i<64;++i){assert(copied[i]==8388607);assert(rail[1472+i]==0);}
    const auto savedCopy=copied;
    assert(bus::takeInsertVector(rail,1535,copied)==bus::Status::invalidInput);
    assert(copied==savedCopy);
    rail[20]=8388608;
    assert(bus::takeInsertVector(rail,0,copied)==bus::Status::invalidInput);
    assert(copied==savedCopy && rail[0]==8388607);
    std::cout<<"PASS native ring word guards, per-voice rounding collision, wrap prefetch, saturation and sentinel\n";
}
