#pragma once
#include "ti2_distortion_rate_word.hpp"

namespace virion::ti2::distortion_classic_word {
// Narrow PART publication of50751/504B8 and50766. Original program selection,
// rebuild and unrelated mixer coefficient side effects belong to the caller.
// The input Drive is the actual unexpanded unipolar modern control word.
class LegacyPart final {
public:
    bool select(unsigned selector)noexcept {
        if(selector>25)return false;
        //50751 returns before changing the legacy PART for modern selectors.
        if(selector>11)return true;
        if(selector!=selector_)history_={};
        selector_=selector;controls_.x34=0x200000;return true;
    }
    bool drive(Word coordinate)noexcept {
        if(coordinate<0||!character::sampleWord(coordinate))return false;
        controls_.y34=0x400000+coordinate/2;return true;
    }
    unsigned selected()const noexcept{return selector_;}
    RawControls controls()const noexcept{return controls_;}
    const CommonLegacyState& history()const noexcept{return history_;}
    bool publish(const CommonLegacyState& history)noexcept {
        for(auto row:history.history)for(auto value:row)if(!character::sampleWord(value))return false;
        history_=history;return true;
    }
private:
    unsigned selector_=0;RawControls controls_{};CommonLegacyState history_{};
};
} // namespace virion::ti2::distortion_classic_word
