#pragma once
#include <cstdint>
// Amount/Tune are original receiver coordinates, not a universal Character mix.
#define VIRION_TI_CHARACTER_FIELDS(X) \
 X(bool, ti2CharacterRawValid, false, 0, 1) \
 X(std::uint8_t, ti2CharacterAmountRaw, 0, 0, 127) \
 X(std::uint8_t, ti2CharacterTuneRaw, 52, 0, 127)
namespace virion { inline constexpr unsigned ti2CharacterFieldCount=3; }
