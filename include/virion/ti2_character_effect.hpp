#pragma once
#include "ti2_character_runtime.hpp"
#include "ti2_character_widener.hpp"
#include "ti2_character_cabinet.hpp"
#include "effects_common.hpp"
#include <cmath>
#include <memory>

namespace virion::ti2::character {
// Private setup resource: two independently recovered rate banks followed by
// the authenticated Widener/Cabinet resources. Never embed firmware tables.
struct EffectResources {
    std::array<FixedCoefficientBank,2> fixed{};
    character_widener::Resources widener{};
    cabinet::Resources speaker{};
    static constexpr std::size_t byteSize=16+2*FixedCoefficientBank::byteSize+
        character_widener::Resources::byteSize+cabinet::Resources::byteSize;
    bool valid()const noexcept {
        return fixed[0].valid() && fixed[1].valid() && fixed[0].sampleRate==44100 &&
            fixed[1].sampleRate==48000 && widener.valid() && speaker.valid() &&
            widener.denominator.rateWords==speaker.denominator.rateWords &&
            fixed[0].rateWord==widener.denominator.rateWords[0] &&
            fixed[1].rateWord==widener.denominator.rateWords[1] &&
            widener.denominator.resonance==speaker.denominator.resonance &&
            widener.denominator.frequency==speaker.denominator.frequency;
    }
    static std::shared_ptr<const EffectResources> parse(const std::uint8_t* data,std::size_t size) {
        if(!data || size!=byteSize)return {};
        constexpr std::array<unsigned,4> header{{0x45434856,1,2,64}};
        for(unsigned i=0;i<header.size();++i)
            if(dsp_lab::read_unsigned_word(data,16,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
        auto result=std::make_shared<EffectResources>();std::size_t at=16;
        for(auto& bank:result->fixed) {
            const auto parsed=FixedCoefficientBank::parse(data+at,FixedCoefficientBank::byteSize);
            if(!parsed)return {};
            bank=*parsed;at+=FixedCoefficientBank::byteSize;
        }
        const auto w=character_widener::Resources::parse(data+at,character_widener::Resources::byteSize);
        at+=character_widener::Resources::byteSize;
        const auto c=cabinet::Resources::parse(data+at,cabinet::Resources::byteSize);
        if(!w || !c)return {};
        result->widener=*w;result->speaker=*c;
        return result->valid()?result:std::shared_ptr<const EffectResources>{};
    }
    static std::shared_ptr<const EffectResources> load(std::istream& input) {
        std::array<std::uint8_t,byteSize> bytes{};
        if(!input.read(reinterpret_cast<char*>(bytes.data()),bytes.size()) ||
           input.peek()!=std::char_traits<char>::eof() || input.bad())return {};
        return parse(bytes.data(),bytes.size());
    }

};

// Streaming adapter for the native floating effects bus. Signed24 ingress uses
// the same normalized level and rounding as AnalogBoost. No fitted gain, dry
// blend or additional latency. This is not the firmware's owner-pool scheduler.
class Effect final {
public:
    using Word=std::int32_t;
    using Resource=std::shared_ptr<const EffectResources>;
    enum class Status { notSelected, unsupportedRate, missingResource, ready, failed, unsupportedProfile, unqualifiedBoundary };
    const Resource& resource()const noexcept {return resource_;}
    bool setResource(Resource resource) noexcept {
        if(resource && !resource->valid())return false;
        resource_=std::move(resource);
        if(resource_)for(const auto& bank:resource_->fixed)fixed_.setResource(bank);
        else fixed_.clearResources();
        reconstruct();return true;
    }
    bool setFixedResource(const FixedCoefficientBank& bank) noexcept {
        if(!fixed_.setResource(bank))return false;
        if(rate_==bank.sampleRate)reconstruct();
        return true;
    }
    void prepare(double rate) noexcept {rate_=rate;fixed_.prepare(rate==44100?44100:rate==48000?48000:0);reconstruct();}
    void configure(bool enabled,unsigned selector,double amount,double tuneHz) noexcept {
        amount_=coordinate(amount);
        tune_=coordinate(std::log(std::clamp(tuneHz,20.,1000.)/20.)/std::log(50.));
        const bool selected=enabled && selector>=1 && selector<=8;
        if(selected_!=selected || selector_!=selector) {
            selected_=selected;selector_=selector;reconstruct();
        }
    }
    void reset() noexcept {reconstruct();}
    Status status()const noexcept {
        if(!selected_)return Status::notSelected;
        // OS5.1.7 Vintage3 is an empty template, with no rate/control resource.
        if(selector_==3)return Status::ready;
        if(rate_!=44100 && rate_!=48000)return Status::unsupportedRate;
        if(fixedTopology(selector_) ? !fixed_.resource(unsigned(rate_)) : !resource_)return Status::missingResource;
        return failed_?Status::failed:Status::ready;
    }
    Stereo process(Stereo input) noexcept {
        if(status()==Status::failed)return {};
        if(status()!=Status::ready || selector_==3)return input;
        const WordStereo words{{audioWord(input.left),audioWord(input.right)}};
        std::optional<WordStereo> output;
        if(fixedTopology(selector_))output=fixed_.process(words);
        else if(selector_==7) {
            if(!widener_.active()) {
                const auto c=character_widener::controls(resource_->widener,{amount_,tune_},rateWord());
                if(!c || !widener_.begin(*c))return fail();
            }
            output=widener_.step(words);
        } else if(selector_==8) {
            if(!speaker_.active()) {
                const auto c=cabinet::controls(resource_->speaker,amount_,tune_,rateWord());
                if(!c || !speaker_.begin(*c,64,6))return fail();
            }
            output=speaker_.step(words);
        }
        if(!output)return fail();
        return {(*output)[0]/8388608.,(*output)[1]/8388608.};
    }
private:
    static Word coordinate(double value) noexcept {
        return Word(std::llround(8323072.*bounded(value,0.,1.,0.)));
    }
    static Word audioWord(double value) noexcept {
        return Word(std::llround(8388608.*bounded(value,-1.,8388607./8388608.,0.)));
    }
    Word rateWord()const noexcept {return resource_->fixed[rate_==48000].rateWord;}
    Stereo fail() noexcept {failed_=true;return {};}
    void reconstruct() noexcept {
        fixed_.reset();widener_={};speaker_={};failed_=false;
        if(!selected_ || (rate_!=44100 && rate_!=48000))return;
        if(fixedTopology(selector_)) {
            if(fixed_.resource(unsigned(rate_)))failed_=!fixed_.construct(selector_);
        } else if(selector_==7)failed_=!widener_.construct();
        else if(selector_==8)failed_=!speaker_.construct();
    }
    Resource resource_;
    FixedRuntime fixed_;
    character_widener::Graph widener_;
    cabinet::Graph speaker_;
    double rate_=0;
    unsigned selector_=0;
    Word amount_=0,tune_=0;
    bool selected_=false,failed_=false;
};
}
