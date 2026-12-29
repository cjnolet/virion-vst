#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <istream>
#include <memory>
#include <vector>
#include "effects_common.hpp"

namespace virion::ti2 {
class AnalogBoostTables {
public:
    using Words=std::array<std::int32_t,3>;
    static constexpr std::size_t count=128*128;
    static constexpr std::size_t header=64;
    static constexpr std::size_t size=header+12*count;

    bool load(std::istream& input) {
        std::vector<std::uint8_t> data(size);
        if(!input.read(reinterpret_cast<char*>(data.data()),data.size()) ||
           input.peek()!=std::char_traits<char>::eof() || std::memcmp(data.data(),"VIRABQ22",8)!=0)return false;
        const auto read=[&](std::size_t offset){
            return dsp_lab::read_unsigned_word(data.data()+offset,4,0,{4,32,dsp_lab::ByteOrder::little});
        };
        constexpr std::array<std::uint32_t,14> layout{{1,64,48000,0,128,128,3,22,3*count,12*count,0,0,1,0}};
        for(std::size_t i=0;i<layout.size();++i)if(read(8+4*i)!=layout[i])return false;
        std::vector<Words> decoded(count);
        std::size_t offset=header;
        for(auto& setting:decoded)for(auto& word:setting) {
            const auto value=dsp_lab::sign_extend(read(offset),32);
            if(value < -8388608 || value>8388607)return false;
            word=std::int32_t(value);
            offset+=4;
        }
        words_.swap(decoded);
        return true;
    }
    bool ready() const noexcept {return words_.size()==count;}
    const Words& at(unsigned amount,unsigned tune) const noexcept {return words_[amount*128+tune];}

private:
    std::vector<Words> words_;
};

class AnalogBoost {
public:
    using Resource=std::shared_ptr<const AnalogBoostTables>;
    bool setResource(Resource resource) noexcept {
        if(resource && !resource->ready())return false;
        if(resource!=resource_) {resource_=std::move(resource);enabled_=false;reset();}
        return true;
    }
    void configure(bool eligible,double rate,double amount,double tune) noexcept {
        const auto a=unsigned(std::llround(127.*std::clamp(amount,0.,1.)));
        const bool enabled=eligible && resource_ && rate==48000. && a!=0;
        if(enabled!=enabled_)reset();
        enabled_=enabled;
        if(enabled_) {
            const auto t=unsigned(std::llround(127.*std::log(std::clamp(tune,20.,1000.)/20.)/std::log(50.)));
            words_=resource_->at(a,t);
        }
    }
    void reset() noexcept {inputHistory_={};outputHistory_={};}
    Stereo process(Stereo input) noexcept {
        if(!enabled_)return input;
        const auto word=[](double value){
            return std::int32_t(std::llround(8388608.*bounded(value,-1.,8388607./8388608.,0.)));
        };
        const std::array<std::int32_t,2> signal{{word(input.left),word(input.right)}};
        std::array<std::int64_t,2> sum{};
        for(unsigned channel=0;channel<2;++channel)
            sum[channel]=std::int64_t(words_[0])*signal[channel]+
                         std::int64_t(words_[1])*inputHistory_[channel]+
                         std::int64_t(words_[2])*outputHistory_[channel];
        using dsp_lab::runtime::IntegerTransferBackend;
        outputHistory_=dsp_lab::runtime::roundShiftEvenClampI64x2<22,24,IntegerTransferBackend::portable>(sum);
        inputHistory_=signal;
        return {outputHistory_[0]/8388608.,outputHistory_[1]/8388608.};
    }

private:
    Resource resource_;
    AnalogBoostTables::Words words_{};
    std::array<std::int32_t,2> inputHistory_{},outputHistory_{};
    bool enabled_=false;
};
}
