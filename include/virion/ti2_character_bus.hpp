#pragma once
#include "ti2_character_resource.hpp"
#include "ti2_character_runtime.hpp"

namespace virion::ti2::character {
// Native bus adapter for the recovered Character kernels. This owns a native
// continuous64-frame coefficient/vector boundary. It does not fabricate TI
// owner addresses, construction queues, service epochs, fades or retirement.
// Native selector changes take effect at the next vector boundary and construct
// fresh kernel histories; Engine panic/reset also constructs a fresh graph.
// This replacement policy is not original selector/program lifecycle parity.
class Bus final {
public:
    bool setTables(const Tables* tables)noexcept {
        if(tables&&!tables->valid())return false;
        if(tables)tables_=*tables;else tables_.reset();
        profiles_.reset();
        fixed_.clearResources();
        if(tables_)for(const auto& bank:tables_->fixed)if(!fixed_.setResource(bank))return false;
        if(!analog_.setResource(tables_?&tables_->analogBoost:nullptr))return false;
        reset();return true;
    }
    bool setProfileResource(Effect::Resource profiles)noexcept {
        if(profiles&&!profiles->valid())return false;
        profiles_=std::move(profiles);tables_.reset();fixed_.clearResources();
        if(profiles_)for(const auto& bank:profiles_->fixed)if(!fixed_.setResource(bank))return false;
        reset();return true;
    }
    bool setAnalogResource(const analog_boost_word::Resources* resource)noexcept {
        if(!analog_.setResource(resource))return false;
        if(current_==0)reset();
        return true;
    }
    void prepare(double rate)noexcept {
        rate_=rate;analog_.prepare(rate);
        fixed_.prepare(rate==44100.?44100u:rate==48000.?48000u:0u);reset();
    }
    void reset()noexcept {
        analog_.reset();fixed_.reset();widener_={};speaker_={};
        index_=0;current_=9;started_=cached_=wetWork_=false;
    }
    void setBase(const EffectsSettings& fx,bool research)noexcept {
        desired_=fx;research_=research;
    }
    const Tables* tables()const noexcept{return tables_?&*tables_:nullptr;}
    const analog_boost_word::Resources* analogResource()const noexcept{return analog_.resource();}
    bool started()const noexcept{return started_;}
    bool analogStarted()const noexcept{return analog_.started();}
    bool wetWork()const noexcept{return wetWork_;}
    unsigned selector()const noexcept{return current_;}
    unsigned index()const noexcept{return index_;}
    bool eligible()const noexcept{return (rate_==44100.||rate_==48000.)&&!research_;}
    bool requiresOriginalProcessing()const noexcept {
        return desired_.ti2CharacterRawValid&&(started_||desired_.characterType!=0||
               desired_.ti2CharacterAmountRaw!=0);
    }
    bool supports(const EffectsSettings& fx)const noexcept {
        if(!fx.ti2CharacterRawValid)return true;
        if(!coordinatesSupported(fx))return false;
        const bool needed=fx.characterType!=0||fx.ti2CharacterAmountRaw!=0||started_;
        if(!needed)return true;
        return eligible()&&(fx.characterType==0?analog_.resource()!=nullptr:
            fx.characterType==3?tables_.has_value():tables_.has_value()||bool(profiles_));
    }
    std::optional<Stereo> process(Stereo input)noexcept {
        wetWork_=false;
        if(!desired_.ti2CharacterRawValid||!supports(desired_))return {};
        if(!index_) {
            if(current_!=desired_.characterType&&!construct(desired_.characterType))return {};
            const auto amount=std::int32_t(parameter(desired_,0)*65536u);
            const auto tune=std::int32_t(parameter(desired_,1)*65536u);
            if(current_==0)analog_.setBase(desired_,research_);
            else if(current_==7) {
                if(!cached_||lastAmount_!=amount||lastTune_!=tune) {
                    const auto controls=character_widener::controls(widenerResources(),{amount,tune},rateWord());
                    if(!controls)return {};
                    wideControls_=*controls;cached_=true;
                }
                if(!widener_.begin(wideControls_,64,6))return {};
            } else if(current_==8) {
                if(!cached_||lastAmount_!=amount||lastTune_!=tune) {
                    const auto controls=cabinet::controls(speakerResources(),amount,tune,rateWord());
                    if(!controls)return {};
                    speakerControls_=*controls;cached_=true;
                }
                if(!speaker_.begin(speakerControls_,64,6))return {};
            }
            lastAmount_=amount;lastTune_=tune;
        }
        std::optional<Stereo> output;
        if(current_==0) {
            output=analog_.process(input);wetWork_=analog_.owner().active();
        } else if(current_==3) {
            // The authenticated original graph is empty, so even the float
            // boundary is a null. Missing/unknown resources never reach here.
            output=input;
        } else {
            const WordStereo words{{analog_boost_word::Runtime::busWord(input.left),
                                    analog_boost_word::Runtime::busWord(input.right)}};
            const auto result=current_==7?widener_.step(words):current_==8?speaker_.step(words):fixed_.process(words);
            if(!result)return {};
            output=Stereo{(*result)[0]/8388608.,(*result)[1]/8388608.};wetWork_=true;
        }
        if(!output)return {};
        index_=(index_+1)%64;started_=started_||current_!=0||analog_.started();return output;
    }
    const FixedRuntime& fixedRuntime()const noexcept{return fixed_;}
    const character_widener::Graph& widenerGraph()const noexcept{return widener_;}
    const cabinet::Graph& speakerGraph()const noexcept{return speaker_;}
private:
    std::int32_t rateWord()const noexcept{return (tables_?tables_->fixed:profiles_->fixed)[rate_==48000.].rateWord;}
    const character_widener::Resources& widenerResources()const noexcept{return tables_?tables_->widener:profiles_->widener;}
    const cabinet::Resources& speakerResources()const noexcept{return tables_?tables_->speaker:profiles_->speaker;}
    bool construct(unsigned selector)noexcept {
        if(selector>8)return false;
        if(selector==3&&!tables_)return false;
        if(selector!=0&&!tables_&&!profiles_)return false;
        analog_.reset();fixed_.reset();widener_={};speaker_={};cached_=false;
        if(selector==7) {if(!widener_.construct())return false;}
        else if(selector==8) {if(!speaker_.construct())return false;}
        else if(selector!=0&&selector!=3) {if(!fixed_.construct(selector))return false;}
        current_=selector;return true;
    }
    std::optional<Tables> tables_{};
    Effect::Resource profiles_{};
    analog_boost_word::Runtime analog_{};
    FixedRuntime fixed_{};
    character_widener::Graph widener_{};
    cabinet::Graph speaker_{};
    character_widener::Controls wideControls_{};
    cabinet::Controls speakerControls_{};
    EffectsSettings desired_{};
    std::int32_t lastAmount_=0,lastTune_=0;
    double rate_=0.;unsigned index_=0,current_=9;
    bool research_=false,started_=false,cached_=false,wetWork_=false;
};
} // namespace virion::ti2::character
