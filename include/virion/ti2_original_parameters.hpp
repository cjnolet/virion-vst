#pragma once
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace virion::ti2 {
inline constexpr std::size_t originalParameterCount=512;
struct ParameterAddress {std::uint8_t page,index;};
inline constexpr std::optional<ParameterAddress> originalParameterAddress(std::size_t ordinal) noexcept {
    constexpr std::array<std::uint8_t,4> pages{{0x70,0x71,0x6e,0x6f}};
    if(ordinal>=originalParameterCount)return {};
    return ParameterAddress{pages[ordinal/128],std::uint8_t(ordinal%128)};
}
// Retained parameter data, never executable firmware or reconstructed tables.
// A missing original Single cannot be manufactured from approximate Hz/ms views.
struct OriginalParameters {
    bool present=false;
    std::array<std::uint8_t,originalParameterCount> values{};
    std::optional<unsigned> read(std::size_t ordinal)const noexcept {
        if(!present || ordinal>=values.size() || values[ordinal]>127)return {};
        return values[ordinal];
    }
    bool write(std::size_t ordinal,unsigned value)noexcept {
        if(!present || ordinal>=values.size() || value>127)return false;
        values[ordinal]=std::uint8_t(value);return true;
    }
};
} // namespace virion::ti2
