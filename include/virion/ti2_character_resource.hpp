#pragma once
#include "ti2_analog_boost_runtime.hpp"
#include "ti2_character_effect.hpp"
#include "ti2_character_coefficients.hpp"
#include "ti2_character_widener.hpp"
#include "ti2_character_cabinet.hpp"
#include "ti2_character_vintage3.hpp"
#include <istream>

namespace virion::ti2::character {
// Immutable private OS5.1.7 Character resources. Shape validation is separate
// from provenance: the extractor authenticates the original firmware and the
// two original-instruction-generated fixed coefficient banks.
struct Tables {
    analog_boost_word::Resources analogBoost{};
    std::array<FixedCoefficientBank,2> fixed{};
    character_widener::Resources widener{};
    cabinet::Resources speaker{};
    main_graph::Choice vintage3{};
    static constexpr std::size_t byteSize=64+analog_boost_word::Resources::byteSize+
        2*FixedCoefficientBank::byteSize+character_widener::Resources::byteSize+
        cabinet::Resources::byteSize+40;
    bool valid()const noexcept {
        if(!analogBoost.valid()||!fixed[0].valid()||!fixed[1].valid()||
           fixed[0].sampleRate!=44100||fixed[1].sampleRate!=48000||
           !widener.valid()||!speaker.valid()||!virion::ti2::character::vintage3::emptyTemplate(vintage3))return false;
        for(unsigned i=0;i<2;++i)
            if(fixed[i].rateWord!=analogBoost.filter.rateWords[i]||
               fixed[i].rateWord!=widener.denominator.rateWords[i]||
               fixed[i].rateWord!=speaker.denominator.rateWords[i])return false;
        return widener.denominator.resonance==speaker.denominator.resonance&&
               widener.denominator.frequency==speaker.denominator.frequency;
    }
    const FixedCoefficientBank* bank(unsigned rate)const noexcept {
        return rate==44100?&fixed[0]:rate==48000?&fixed[1]:nullptr;
    }
    static std::optional<Tables> parse(const std::uint8_t* data,std::size_t size)noexcept {
        if(!data||size!=byteSize)return {};
        constexpr std::array<unsigned,16> header{{0x52484356,1,unsigned(byteSize),
            unsigned(analog_boost_word::Resources::byteSize),unsigned(FixedCoefficientBank::byteSize),
            unsigned(character_widener::Resources::byteSize),unsigned(cabinet::Resources::byteSize),
            40,2,9,282,225,226,64,6,0}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,64,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        std::size_t offset=64;
        const auto next=[&](std::size_t count){const auto* p=data+offset;offset+=count;return p;};
        const auto analog=analog_boost_word::Resources::parse(next(analog_boost_word::Resources::byteSize),analog_boost_word::Resources::byteSize);
        const auto first=FixedCoefficientBank::parse(next(FixedCoefficientBank::byteSize),FixedCoefficientBank::byteSize);
        const auto second=FixedCoefficientBank::parse(next(FixedCoefficientBank::byteSize),FixedCoefficientBank::byteSize);
        const auto wide=character_widener::Resources::parse(next(character_widener::Resources::byteSize),character_widener::Resources::byteSize);
        const auto cab=cabinet::Resources::parse(next(cabinet::Resources::byteSize),cabinet::Resources::byteSize);
        if(!analog||!first||!second||!wide||!cab)return {};
        Tables tables;tables.analogBoost=*analog;tables.fixed={*first,*second};tables.widener=*wide;tables.speaker=*cab;
        const auto get=[&](unsigned i){return unsigned(dsp_lab::read_unsigned_word(data+offset,40,i,{4,32,dsp_lab::ByteOrder::little}));};
        tables.vintage3.wrapper=get(0);tables.vintage3.body=get(1);tables.vintage3.portCount=get(2);
        if(get(3)>1)return {};
        tables.vintage3.empty=get(3)!=0;
        for(unsigned i=0;i<6;++i)tables.vintage3.ports[i]=get(4+i);
        return tables.valid()?std::optional<Tables>{tables}:std::nullopt;
    }
};
inline std::optional<Tables> loadTables(std::istream& input) {
    std::array<std::uint8_t,Tables::byteSize> bytes{};
    if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size())||
       input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
    return Tables::parse(bytes.data(),bytes.size());
}
// Two explicit private formats: the complete native bundle, or the earlier
// fixed/Widener/Cabinet bundle. No missing algorithm data is synthesized.
struct LoadedResources {
    std::optional<Tables> complete;
    Effect::Resource profiles;
    template<class Engine> bool bind(Engine& engine)const {
        return complete?engine.setTI2CharacterTables(&*complete):
                        profiles&&engine.setTI2CharacterResource(profiles);
    }
};
inline std::optional<LoadedResources> loadResources(std::istream& input) {
    std::array<std::uint8_t,Tables::byteSize> bytes{};
    input.read(reinterpret_cast<char*>(bytes.data()),bytes.size());
    const auto count=input.gcount();
    if(input.bad())return {};
    if(count==std::streamsize(bytes.size())) {
        if(input.peek()!=std::char_traits<char>::eof()||input.bad())return {};
        const auto tables=Tables::parse(bytes.data(),bytes.size());
        if(!tables)return {};
        return LoadedResources{tables,{}};
    }
    if(count!=std::streamsize(EffectResources::byteSize)||!input.eof())return {};
    const auto profiles=EffectResources::parse(bytes.data(),EffectResources::byteSize);
    if(!profiles)return {};
    return LoadedResources{{},profiles};
}
} // namespace virion::ti2::character
