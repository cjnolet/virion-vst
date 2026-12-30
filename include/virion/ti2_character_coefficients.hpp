#pragma once
#include "ti2_character_profiles.hpp"
#include <dsp_lab/words.hpp>
#include <array>
#include <cstdint>
#include <istream>
#include <optional>

namespace virion::ti2::character {
// Exact original coefficient words, not a native filter design or fitted EQ.
// Each active row stores Y38..3C: b0,b1,b2,addedFeedback1,addedFeedback2.
// First-order rows use only Y38..3A and require their last two slots to be0.
struct FixedProfileCoefficients {
    std::array<std::array<std::int32_t,5>,3> sections{};
    std::int32_t gain=0; // Original target word; only selector6 consumes it.
};
struct FixedCoefficientBank {
    inline static constexpr std::array<unsigned,5> selectors{{1,2,4,5,6}};
    static constexpr std::size_t byteSize=32+5*16*3;
    unsigned sampleRate=0;
    std::int32_t rateWord=0;
    std::array<FixedProfileCoefficients,5> profiles{};
    const FixedProfileCoefficients* profile(unsigned selector)const noexcept {
        for(std::size_t i=0;i<selectors.size();++i)if(selectors[i]==selector)return &profiles[i];
        return nullptr;
    }
    bool valid()const noexcept {
        if((sampleRate!=44100 && sampleRate!=48000) || rateWord<=0 || rateWord>0x7fffff)return false;
        for(std::size_t p=0;p<profiles.size();++p) {
            const auto topology=*fixedTopology(selectors[p]);
            const auto& profile=profiles[p];
            if(profile.gain< -0x800000 || profile.gain>0x7fffff || (!topology.postGain && profile.gain!=0))return false;
            for(unsigned s=0;s<3;++s) {
                const auto& words=profile.sections[s];
                bool nonzero=false;
                for(const auto word:words) {
                    if(word< -0x800000 || word>0x7fffff)return false;
                    nonzero=nonzero || word!=0;
                }
                if(s>=topology.sections) {if(nonzero)return false;}
                else if(!nonzero || (topology.chain[s]==Section::firstOrder && (words[3] || words[4])))return false;
            }
        }
        return true;
    }
    // Eight LEu32 words then80 LEs24 words. Exactly272bytes, no padding.
    // Header identifies magic/version/rate/originalY43/profileCount/rows/taps/flags.
    // The original firmware/coefficient tables are external private inputs.
    static std::optional<FixedCoefficientBank> parse(const std::uint8_t* data,std::size_t bytes) noexcept {
        if(!data || bytes!=byteSize)return std::nullopt;
        constexpr dsp_lab::WordFormat u32{4,32,dsp_lab::ByteOrder::little};
        constexpr dsp_lab::WordFormat s24{3,24,dsp_lab::ByteOrder::little};
        const auto header=[&](unsigned i){return dsp_lab::read_unsigned_word(data,32,i,u32);};
        if(header(0)!=0x43464856 || header(1)!=1 || header(4)!=5 || header(5)!=3 || header(6)!=5 || header(7)!=0 || header(3)>0x7fffff)return std::nullopt;
        FixedCoefficientBank result;result.sampleRate=unsigned(header(2));result.rateWord=std::int32_t(header(3));
        std::size_t at=0;
        const auto word=[&](){return std::int32_t(dsp_lab::read_signed_word(data+32,bytes-32,at++,s24));};
        for(auto& profile:result.profiles){for(auto& row:profile.sections)for(auto& value:row)value=word();profile.gain=word();}
        return result.valid()?std::optional<FixedCoefficientBank>{result}:std::nullopt;
    }
};
// Setup-thread-only bounded I/O. No partial resource escapes invalid input.
inline std::optional<FixedCoefficientBank> loadFixedCoefficients(std::istream& input) {
    std::array<std::uint8_t,FixedCoefficientBank::byteSize> data{};
    if(!input.read(reinterpret_cast<char*>(data.data()),data.size()) || input.peek()!=std::char_traits<char>::eof() || input.bad())return std::nullopt;
    return FixedCoefficientBank::parse(data.data(),data.size());
}
} // namespace virion::ti2::character
