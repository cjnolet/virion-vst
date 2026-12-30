#pragma once
#include "ti2_character_coefficients.hpp"
#include "ti2_character_graph.hpp"
#include <array>
#include <optional>

namespace virion::ti2::character {
// Word-domain owner only. The original relocated Bass Enhancer gain callback
// observes Y20=6,Y22=64,Y24=63,Y26=31 at both supported sample rates. The
// runtime preserves this vector boundary across arbitrary caller partitions.
// Automatic selector/program allocation and a native float-bus bridge remain
// separate admission requirements; constructing this owner does not prove them.
class FixedRuntime final {
public:
    static constexpr std::size_t vectorFrames=64;
    static constexpr unsigned gainShift=6;
    enum class Status { unsupportedRate, missingResource, unconstructed, ready };

    // Setup-thread resource copy. Invalid input leaves the current owner
    // unchanged. Replacing a bank used by this graph explicitly invalidates
    // the graph; callers must invoke the recovered construction boundary.
    bool setResource(const FixedCoefficientBank& bank) noexcept {
        if(!bank.valid())return false;
        banks_[slot(bank.sampleRate)]=bank;
        if(rate_==bank.sampleRate)reset();
        return true;
    }
    void clearResources() noexcept {banks_={};reset();}
    void prepare(unsigned rate) noexcept {rate_=rate;reset();}
    void reset() noexcept {graph_={};}
    // Explicit construction, never implicitly tied to a host parameter edit.
    // Mid-vector mutation is rejected. reset() is the explicit discard path.
    bool construct(unsigned selector) noexcept {
        const auto* bank=resource(rate_);
        if(!bank)return false;
        const auto* profile=bank->profile(selector);
        return profile && graph_.construct(selector,profile->sections,profile->gain);
    }
    std::optional<WordStereo> process(WordStereo input) noexcept {
        if(status()!=Status::ready || !sampleWord(input[0]) || !sampleWord(input[1]))return std::nullopt;
        if(!graph_.active() && !graph_.beginVector(vectorFrames,gainShift))return std::nullopt;
        return graph_.step(input);
    }
    const FixedCoefficientBank* resource(unsigned rate)const noexcept {
        if(rate!=44100 && rate!=48000)return nullptr;
        const auto& bank=banks_[slot(rate)];return bank?&*bank:nullptr;
    }
    Status status()const noexcept {
        if(rate_!=44100 && rate_!=48000)return Status::unsupportedRate;
        if(!resource(rate_))return Status::missingResource;
        return graph_.prepared()?Status::ready:Status::unconstructed;
    }
    const FixedGraph& graph()const noexcept {return graph_;}
    unsigned sampleRate()const noexcept {return rate_;}
private:
    static constexpr std::size_t slot(unsigned rate) noexcept {return rate==44100?0:1;}
    std::array<std::optional<FixedCoefficientBank>,2> banks_{};
    FixedGraph graph_{};
    unsigned rate_=0;
};
} // namespace virion::ti2::character
