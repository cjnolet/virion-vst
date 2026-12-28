#pragma once
#include "Parameters.hpp"
#include "../../../include/virion/virus_performance.hpp"
#include <algorithm>

namespace virion_ti_matrix {

enum class Field : std::uint8_t { none, source, destination, amount, available, sourceLabel, destinationLabel };

struct Address {
    std::uint8_t slot = 0;
    std::uint8_t leg = 0;
    Field field = Field::none;
};

inline constexpr auto addresses = [] {
    std::array<Address,kParamCount> result{};
    for(std::uint8_t slot=0;slot<kTIMatrixSlots.size();++slot) {
        const auto& controls=kTIMatrixSlots[slot];
        result[controls.source.input]={slot,0,Field::source};
        result[controls.source.available]={slot,0,Field::available};
        result[controls.source.label]={slot,0,Field::sourceLabel};
        for(std::uint8_t leg=0;leg<controls.destinations.size();++leg) {
            const auto& destination=controls.destinations[leg];
            result[destination.input]={slot,leg,Field::destination};
            result[destination.available]={slot,leg,Field::available};
            result[destination.label]={slot,leg,Field::destinationLabel};
            result[controls.amounts[leg]]={slot,leg,Field::amount};
        }
    }
    return result;
}();

inline constexpr auto rawParameters = [] {
    std::array<int,kTIRawMatrixSlots.size()*(1+2*kTIRawMatrixSlots.front().destinations.size())> result{};
    std::size_t i=0;
    for(const auto& slot:kTIRawMatrixSlots) {
        result[i++]=slot.source;
        for(const int destination:slot.destinations)result[i++]=destination;
        for(const int amount:slot.amounts)result[i++]=amount;
    }
    return result;
}();

inline constexpr auto rawInputs = [] {
    std::array<bool,kParamCount> result{};
    for(const int index:rawParameters)result[index]=true;
    return result;
}();

template<std::size_t Size>
inline int originalOption(const std::array<unsigned,Size>& choices,unsigned code) {
    const auto it=std::find(choices.begin(),choices.end(),code);
    return it==choices.end()?-1:int(it-choices.begin());
}

} // namespace virion_ti_matrix
