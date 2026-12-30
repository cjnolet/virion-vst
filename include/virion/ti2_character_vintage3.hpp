#pragma once
#include "ti2_main_graph_plan.hpp"
namespace virion::ti2::character::vintage3 {
// Original TI2 OS5.1.7 selector3 is a registered empty graph. No filter,
// coefficient producer, Amount/Tune argument, or retained audio state exists.
// This is an exact authenticated template predicate, never a fallback for an
// unknown or changed runtime template. Callers supply the observed table epoch.
inline bool emptyTemplate(const main_graph::Choice& choice) noexcept {
    if(choice.wrapper!=0x5e6b0||choice.body!=0x5e6b6||choice.portCount!=4||!choice.empty)return false;
    constexpr std::array<std::uint32_t,6> ports{{0x980000,0x980000,0xa80000,0xa80000,0,0}};
    return choice.ports==ports;
}
}
