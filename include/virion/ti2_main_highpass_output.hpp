#pragma once
#include "ti2_main_highpass.hpp"
#include "ti2_word_output_resources.hpp"
namespace virion::ti2::main_highpass {
// Setup helper for an authenticated original source-cell snapshot. Runtime
// table/source mutation requires a newly published original coefficient epoch;
// this helper does not claim to update a running word_output::Runtime.
inline bool bind(const Resources& resources,Sources source,word_output::Setup& setup)noexcept {
    if(setup.sampleRate!=44100&&setup.sampleRate!=48000)return false;
    if(source.rate43!=resources.rateWords[setup.sampleRate==48000])return false;
    const auto result=produce(resources,source);if(!result)return false;
    setup.highpass=result->coefficients;return true;
}
} // namespace virion::ti2::main_highpass
