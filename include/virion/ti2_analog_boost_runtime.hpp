#pragma once
#include "ti2_analog_boost_word.hpp"
#include "ti2_character_parameters.hpp"
#include "effects_common.hpp"
#include <istream>

namespace virion::ti2::analog_boost_word {
inline std::optional<Resources> loadResources(std::istream& input) {
    std::array<std::uint8_t,Resources::byteSize> data{};
    if(!input.read(reinterpret_cast<char*>(data.data()),data.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return Resources::parse(data.data(),data.size());
}
// Float-bus adapter over the recovered Character0 owner. The continuous64
// coefficient clock and signed24 float boundary are native adapter policies,
// not qualification of the original MAIN scheduler or owner allocation graph.
// Edits wait for the next coefficient visit and never clear retained history.
class Runtime final {
public:
    bool setResource(const Resources* resource)noexcept {
        if(resource&&!resource->valid())return false;
        if(resource)resource_=*resource;else resource_.reset();
        reset();return true;
    }
    void prepare(double rate)noexcept {rate_=rate;reset();}
    void reset()noexcept {owner_={};index_=0;started_=false;}
    void setBase(const EffectsSettings& fx,bool expanded,bool research)noexcept {
        selected_=fx.ti2CharacterRawValid&&fx.characterType==0;
        expanded_=expanded;research_=research;
        controls_={int(character::parameter(fx,0)*65536u),int(character::parameter(fx,1)*65536u)};
    }
    const Resources* resource()const noexcept{return resource_?&*resource_:nullptr;}
    bool eligible()const noexcept{return (rate_==44100.||rate_==48000.)&&!expanded_&&!research_;}
    bool started()const noexcept{return started_;}
    bool requiresOriginalProcessing()const noexcept{return selected_&&(started_||controls_.amount!=0);}
    unsigned index()const noexcept{return index_;}
    const Owner& owner()const noexcept{return owner_;}
    std::optional<Stereo> process(Stereo input)noexcept {
        if(!selected_)return {};
        if(!eligible()||!resource_) {
            if(requiresOriginalProcessing())return {};
            return input;
        }
        if(!index_) {
            if(!owner_.receive(225,controls_.amount)||!owner_.receive(226,controls_.tune)||
               !owner_.visit(*resource_,resource_->filter.rateWords[rate_==48000.]))return {};
            started_=true;
        }
        index_=(index_+1)%64;
        // P54E0B's dry guard skips the audio kernel. Preserve the floating
        // caller's exact null instead of introducing an unauthored transfer.
        if(!owner_.active())return input;
        const auto output=owner_.process({busWord(input.left),busWord(input.right)});
        return Stereo{output[0]/8388608.,output[1]/8388608.};
    }
    static Word busWord(double value)noexcept {
        return Word(std::llround(8388608.*bounded(value,-1.,8388607./8388608.,0.)));
    }
private:
    std::optional<Resources> resource_{};
    Owner owner_{};Controls controls_{};
    double rate_=48000.;unsigned index_=0;
    bool selected_=false,expanded_=false,research_=false,started_=false;
};
} // namespace virion::ti2::analog_boost_word
