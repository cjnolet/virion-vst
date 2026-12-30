#pragma once
#include "ti2_phaser_tables.hpp"
#include "virus_import.hpp"
namespace virion::ti2_phaser {
// Explicit research input from retained original controls. No Patch, schema,
// host or UI field. Canonical migration is shared with the existing importer.
// This avoids the non-injective sanitized Frequency carrier above raw124.
inline ti2_phaser_words::RawControls rawControls(const VirusSingle& original) {
    const auto source=canonicalTIParameterView(original);
    return {source.parameters[216],source.parameters[215],source.parameters[218],
            source.parameters[214],source.parameters[213],source.parameters[217],
            std::min(unsigned(source.parameters[212]),5u)};
}
} // namespace virion::ti2_phaser
