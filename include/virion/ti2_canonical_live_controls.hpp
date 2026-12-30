#pragma once
#include "ti2_canonical_control_registers.hpp"
#include "ti2_live_controls.hpp"

namespace virion::ti2::live_controls {
// Production composition: all dispatches use the maintained original callback
// bank. Callers supply only canonical bank reads and the shared write journal.
using CanonicalOwner=Owner<canonical_control::Receiver>;
} // namespace virion::ti2::live_controls
