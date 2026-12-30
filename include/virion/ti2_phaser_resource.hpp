#pragma once
#include "ti2_phaser_tables.hpp"
#include <istream>

namespace virion::ti2_phaser {
// Exact, bounded, control-thread-only read of the private v2/48k resource.
// Reject truncation and trailing bytes. No object escapes a failed parse.
inline std::optional<words::Tables> loadTables(std::istream& input) {
    std::array<std::uint8_t,words::Tables::byteSize> data{};
    if(!input.read(reinterpret_cast<char*>(data.data()),data.size()) ||
       input.peek()!=std::char_traits<char>::eof() || input.bad())return std::nullopt;
    return words::Tables::parse(data.data(),data.size());
}
} // namespace virion::ti2_phaser
