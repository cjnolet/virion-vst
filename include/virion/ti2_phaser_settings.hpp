#pragma once
#include <cstdint>
// Lossless original controls behind the existing public Phaser parameter IDs.
// Native editors use these coordinates directly; physical fields migrate old data.
// Keep separate from the historical all-or-none extended FX field group so
// pre-existing dense and sparse native presets remain readable.
#define VIRION_TI_PHASER_FIELDS(X) \
 X(bool, ti2PhaserRawValid, false, 0, 1) \
 X(std::uint8_t, ti2PhaserFrequencyRaw, 0, 0, 127) \
 X(std::uint8_t, ti2PhaserDepthRaw, 0, 0, 127) \
 X(std::uint8_t, ti2PhaserSpreadRaw, 0, 0, 127) \
 X(std::uint8_t, ti2PhaserRateRaw, 0, 0, 127) \
 X(std::uint8_t, ti2PhaserMixRaw, 0, 0, 127) \
 X(std::uint8_t, ti2PhaserFeedbackRaw, 64, 0, 127) \
 X(std::uint8_t, ti2PhaserStageRaw, 0, 0, 5) \
 X(bool, ti2PhaserFrequencyEdited, false, 0, 1)

namespace virion {
inline constexpr unsigned ti2PhaserFieldCount=9;
}
