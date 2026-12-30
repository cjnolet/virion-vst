#pragma once
#include "ti2_single_spectral.hpp"

namespace virion::ti2::classic_detail {
// Original ordinary single-source P4F824..P4F843 saw/pulse phase body.
// Registers belong to the caller's original physical/cache memory view.
// This is not the coupled two-step classic loop: its register strides and
// source-mix patch site are distinct, and no secondary phase is visited.
template<class Memory> struct SingleSawLoop : SingleSpectralLoop<Memory> {
    using Base=SingleSpectralLoop<Memory>;
    using Base::Base;
    void sawPhaseSingle(I sourceMix) {
        this->a=wrap(this->a+this->y1*Q);
        this->b=this->X(this->r[1]--)*Q;this->y0=this->Y(this->r[5]++);
        this->a=wrap(this->a+this->y1*Q);
        const bool crossing=ext(this->a);
        this->x0=this->X(this->r[0]++);this->y0=this->Y(this->r[5]++);
        this->x0=this->Y(this->r[5]);this->x1=this->X(this->r[5]--);
        const I phase=word(this->a);this->a=this->x0*Q;
        this->X(this->r[4]++,phase);this->y1=phase;
        if(crossing) {
            ++this->crosses;--this->r[0];
            if(this->init)this->sawPitchRefresh();
            ++this->r[4];
            this->x0=this->X(this->r[0]++);this->y0=this->Y(this->r[5]++);
            this->x1=this->X(this->r[4]--);this->y1=word(this->b);
            this->x0=this->X(this->r[1]++);this->b=this->Y(this->r[4])*Q;
            this->b=-this->b;this->y0=this->X(this->r[5]--);--this->r[5];
            const I prior=word(this->b);this->b=wrap(this->b+this->y0*Q);
            this->Y(this->r[4]--,prior);
            this->b=wrap(this->b-this->mul(this->y1,this->x1));
            this->X(this->r[5],this->x1);
            this->b=wrap(this->b+this->mul(this->x1,this->x0));
        } else {
            this->a=rnd(wrap(this->a+this->mul(this->y1,this->y0)));
            this->y0=this->X(this->r[5]--);
            if(!this->a)this->b=this->y0*Q;
            if(this->a<0)this->b=-this->b;
            this->b=wrap(this->b+this->x1*Q);
            this->x0=this->X(this->r[1]++);this->y0=this->Y(this->r[4]--);
            this->b=wrap(this->b+this->mul(this->x0,this->y1));
            this->X(this->r[5],this->y1);
            // Actual P88C patches P4F83C with P667/P668/P679.
            if(sourceMix<0)this->b=wrap(this->b+this->y0*Q);
            else if(!sourceMix)this->b=wrap(this->b-this->mul(this->y1,this->y0));
            else {
                this->a=std::abs(this->y0*Q);
                this->b=wrap(this->b+this->y0*Q);this->y0=word(this->a);
                this->b=wrap(this->b+this->mul(this->y1,this->y0));
            }
        }
        this->x1=this->Y(this->r[0]--);
    }
};
} // namespace virion::ti2::classic_detail
