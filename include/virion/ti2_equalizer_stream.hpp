#pragma once
#include "ti2_classic_eq_phaser_word.hpp"

namespace virion::ti2::equalizer {
namespace original=classic_eq_phaser;
using Word=original::Word;
using I=original::I;
namespace rt=dsp_lab::runtime;
using State=original::State;
using Resources=original::Resources;
using Scratch=original::Scratch;

// Original 50773 coefficient preparation separated from its 64-word loops.
// This plan changes no coefficients or transfer arithmetic. A caller keeps a
// plan for one original vector, then prepares the next at its actual boundary.
// The streaming order MID -> LOW -> HIGH is the same cascade as those loops.
struct Plan {
    std::optional<rt::FixedSecondOrder24Q22Coefficients> middle;
    std::array<std::optional<rt::FixedFirstOrder24Q22Coefficients>,2> shelves{};
    Scratch scratch{};
    // Last original filter loop owns the four-word scratch history snapshot.
    // A LOW-only loop reads the following HIGH histories before that loop;
    // the controls at3D/3E remain unchanged throughout a vector.
    unsigned lastHistory=0;
};

inline std::optional<Plan> prepare(const State& s,const Resources& resources,
                                 Word rateOffset,bool enabled,const Scratch& scratch={})noexcept {
    if(!s.valid()||!resources.valid()||!original::word(rateOffset))return {};
    Plan p;p.scratch=scratch;p.scratch.gainXF=0x4000;
    if(!enabled)return p;
    if(s.Y(0x3d)!=0x400000) {
        const auto gains=original::gains(resources,s.Y(0x3d),p.scratch);
        if(!gains)return {};
        p.scratch.frequency46AC9=s.X(0x3e);p.scratch.shape46ACB=s.Y(0x3e);
        if(gains->first) {
            p.scratch.gain46ACD=gains->first;
            p.scratch.width46ACE=std::min(gains->second,Word(0x400000));
            p.scratch.callback46ACF=0x509be;
            p.middle=original::middle(resources,s.X(0x3e),s.Y(0x3e),rateOffset,
                                     {p.scratch.gain46ACD,p.scratch.width46ACE});
            if(!p.middle)return {};
            const auto& co=*p.middle;
            p.scratch.coefficientsX=p.scratch.coefficientsY={co.b0,co.b1,co.b2,co.f1,co.f2};
            p.lastHistory=0x3f;
        }
    }
    for(unsigned high=0;high<2;++high) {
        const auto raw=high?s.Y(0x37):s.X(0x37);
        if(raw==0x400000)continue;
        const auto gains=original::gains(resources,raw,p.scratch);
        if(!gains)return {};
        Word frequency=high?s.Y(0x38):s.X(0x38);
        const auto delta=I(gains->second)-0x400000;
        if(delta>0)frequency=original::transfer((high?std::max<I>(0,I(frequency)-delta):I(frequency)+delta)*original::unit);
        p.scratch.frequency46AC9=frequency;p.scratch.shape46ACB=0x400000;
        if(!gains->first)continue;
        p.scratch.gain46ACD=gains->first;
        p.scratch.width46ACE=std::min(gains->second,Word(0x400000));
        p.scratch.callback46ACF=high?0x50968:0x50958;
        p.shelves[high]=original::shelf(resources,frequency,rateOffset,
                                      {p.scratch.gain46ACD,p.scratch.width46ACE},high!=0);
        if(!p.shelves[high])return {};
        const auto& co=*p.shelves[high];
        p.scratch.coefficientsX[0]=p.scratch.coefficientsY[0]=co.b0;
        p.scratch.coefficientsX[1]=p.scratch.coefficientsY[1]=co.b1;
        p.scratch.coefficientsX[2]=p.scratch.coefficientsY[2]=co.feedback;
        p.lastHistory=high?0x3b:0x39;
    }
    return p;
}

// One sample of the prepared original cascade. Input words are signed24;
// original fixed-point kernels own all rounding and saturation boundaries.
inline std::array<Word,2> step(State& s,const Plan& p,std::array<Word,2> input)noexcept {
    for(unsigned channel=0;channel<2;++channel) {
        auto& cells=channel?s.y:s.x;
        auto value=input[channel];
        if(p.middle) {
            rt::FixedSecondOrder24Q22State history{cells[0x40-0x37],cells[0x3f-0x37],cells[0x42-0x37],cells[0x41-0x37]};
            value=rt::fixedSecondOrder24Q22ShiftedFeedforward<0,rt::FixedFilterRounding::floor>(value,*p.middle,history);
            cells[0x3f-0x37]=history.input2;cells[0x40-0x37]=history.input1;
            cells[0x41-0x37]=history.output2;cells[0x42-0x37]=history.output1;
        }
        for(unsigned high=0;high<2;++high)if(p.shelves[high]) {
            const unsigned at=(high?0x3b:0x39)-0x37;
            rt::FixedFirstOrder24Q22State history{cells[at],cells[at+1]};
            value=rt::fixedFirstOrder24Q22Floor(value,*p.shelves[high],history);
            cells[at]=history.previousInput;cells[at+1]=history.previousOutput;
        }
        if(p.scratch.gainXF>0x4000)
            value=original::transfer(original::cd::shift(2*I(value)*p.scratch.gainXF,9));
        input[channel]=value;
    }
    return input;
}

inline Scratch finish(const State& s,const Plan& p)noexcept {
    auto scratch=p.scratch;
    if(p.lastHistory)for(unsigned channel=0;channel<2;++channel)for(unsigned i=0;i<4;++i)
        (channel?scratch.historyY:scratch.historyX)[i]=(channel?s.y:s.x)[p.lastHistory+i-0x37];
    return scratch;
}
} // namespace virion::ti2::equalizer
