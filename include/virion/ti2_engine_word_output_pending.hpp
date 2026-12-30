#pragma once
#include "ti2_word_output_resources.hpp"
#include <optional>
#include <utility>
namespace virion::ti2::word_output {
// A failed original graph visit retains one already-drained ring vector. Native
// worker Engine copies must NOT duplicate this binding or replay the same
// original vector. The source keeps it; explicit moves transfer it intact.
class PendingEngineVector final {
public:
    struct Value {Stereo words{};std::uint64_t owner=0,generation=0;unsigned offset=0;bool insertCopied=false;};
    PendingEngineVector()=default;
    PendingEngineVector(const PendingEngineVector&)noexcept {}
    PendingEngineVector& operator=(const PendingEngineVector& other)noexcept {
        if(this!=&other)value_.reset();return *this;
    }
    PendingEngineVector(PendingEngineVector&& other)noexcept:value_(std::move(other.value_)) {other.value_.reset();}
    PendingEngineVector& operator=(PendingEngineVector&& other)noexcept {
        if(this!=&other){value_=std::move(other.value_);other.value_.reset();}return *this;
    }
    PendingEngineVector& operator=(Value value)noexcept {value_=value;return *this;}
    explicit operator bool()const noexcept{return value_.has_value();}
    Value* operator->()noexcept{return &*value_;}
    const Value* operator->()const noexcept{return &*value_;}
    void reset()noexcept {value_.reset();}
private:
    std::optional<Value> value_;
};
} // namespace virion::ti2::word_output
