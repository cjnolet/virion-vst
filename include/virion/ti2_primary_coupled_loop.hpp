#pragma once
#include "ti2_classic_loop.hpp"


namespace virion::ti2::classic_detail {
// Literal ordinary P470..P4AB coupled source schedule. Unlike the historical
// two-step adapter this visits every output word once and retains the actual
// self-patched residual and internal-FM bodies selected by the frontend.
template<class Memory> struct PrimaryCoupledLoop : ClassicSpectralLoop<Memory> {
    using Base=ClassicSpectralLoop<Memory>;
    using Base::Base;
    using Base::a;using Base::b;using Base::x0;using Base::x1;
    using Base::y0;using Base::y1;using Base::r;using Base::X;using Base::Y;
    using Base::mul;using Base::init;using Base::pendingSecond;
    using Base::crosses;using Base::secondCrosses;
    I sourceMix=0;int modulationMode=0;int modulationAddress=0;bool saw=false,sync=false,ring=false;
    bool alternateHistory=false,splitSources=false;
    void splitTail() {
        const I oldA=word(a),oldB=word(b);b=wrap(b-y1*Q);X(r[0],oldB);Y(r[0]--,oldA);
        a=wrap(a-y0*Q);X(r[0],y1);Y(r[0]--,y0);
        x1=word(b);b=y1*Q;const I priorY0=y0;y0=word(a);a=priorY0*Q;x0=X(r[0]);
        b=wrap(b+mul(x1,x0));y1=Y(r[4]--);a=wrap(a+mul(y0,x0));y0=Y(r[0]);
        const I output=word(b);b=x0*Q;X(r[6],output);
        b=wrap(b+mul(y1,y0));y0=Y(r[4]++);Base::e=ext(b);if(Base::e)b=wrap(b+y0*Q);
    }
    void splitSkip() {
        ++r[0];y1=X(r[0]);y0=Y(r[0]++);b=X(r[0])*Q;a=Y(r[0])*Q;splitTail();
    }
    void finishPhaseHistory() {
        if(alternateHistory)Base::historyFilter();
        else {b=wrap(b+mul(x1,x0));x1=Y(r[0]--);}
    }
    void firstPhase() {
        const auto previous=crosses;
        if(saw)Base::sawFirstPhase();else {
            if(!HasSourceObserver<Memory>::value&&init&&ext(wrap(a+2*y1*Q))) {
                const I coordinate=wrap(X(r[1])*Q+mul(word(a),Y(r[1]-1)))>>4;
                Y(0x46a58,word(coordinate)&0xffffff);Y(0x46a59,low(coordinate));
            }
            Base::spectralPhase();
        }
        if(crosses!=previous){if(!saw&&modulationMode==2)X(r[4]-1,word(a));return;}
        if(saw) {
            if(sourceMix==0)b=wrap(b-y0*Q-mul(y1,y0));
            else if(sourceMix>0){a=std::abs(y0*Q);b=wrap(b+mul(y1,word(a)));y0=word(a);}
        } else {
            // P664/665/673 apply to the residue loaded before the parallel
            // coefficient fetch; recover that exact residue from cache.
            const I residue=Y(r[4]+1),phase=X(r[5]-6);
            if(sourceMix==0)b=wrap(b-residue*Q-mul(residue,phase));
            else if(sourceMix>0){a=std::abs(residue*Q);y1=word(a);b=wrap(b+mul(y1,phase));}
        }
        if(!saw&&modulationMode==2)X(r[4]-1,word(a));
    }
    void transform() {
        if(modulationMode==4){
            b=X(r[6]+modulationAddress)*Q;
            if constexpr(HasSourceObserver<Memory>::value)this->memory.observeSource(5u,0,0);
        }
        else if(modulationMode==1)b=wrap(2*(std::abs(b)-I(0x400000)*Q));
        else if(modulationMode==3)b=wrap((b>>1)+I(0x400000)*Q);
        else if(modulationMode==0)b=std::abs(b);
    }
    void spectralSecondCrossing() {
        X(r[0]++,word(a));Y(r[4],y1);transform();
        x0=X(r[1]);r[1]+=2;y1=Y(r[5]);
        const I saved=word(b);b=y1*Q;a=X(r[1]--)*Q;y0=saved;
        b=wrap(b+mul(y0,x0));x1=X(r[1]);x0=Y(r[1]);++r[1];
        a=wrap(a+mul(x0,y1));y1=X(r[5]);a>>=4;
        b=wrap(b+y1*Q);y0=Y(r[1]);r[1]-=2;b=wrap(b+y1*Q);
        r[2]=word(a)&0xffffff;
        if(!sync&&pendingSecond&&ext(b)) {
            r[1]+=2;Base::deferredSecondPitchUpdate();x0=0;pendingSecond=false;
            a=X(r[1]--)*Q;y1=Y(r[5]);x1=X(r[1]);x0=Y(r[1]);++r[1];
            a=wrap(a+mul(x0,y1));a>>=4;y0=Y(r[1]);r[1]-=2;r[2]=word(a)&0xffffff;
        }
        a=Base::logicalleft(a,1);Y(r[5],s24(b>>24));a>>=1;
        x0=X(r[2]++);y1=low(a);a=x0*Q;a=wrap(a-mul(x0,y1));
        x0=X(r[2]);a=wrap(a+mul(x0,y1));--r[1];x0=Y(r[5]);r[5]-=6;
        const I sampled=word(a);a=mul(x1,x0);x0=sampled;
        a=wrap(a+mul(y0,x0));b=Y(r[0])*Q;
    }
    void syncCrossing() {
        ++r[0];r[1]+=2;Y(r[4],word(b));
        if(pendingSecond){Base::deferredSecondPitchUpdate();pendingSecond=false;}
        if(Base::spectralSecond) {
            --r[0];x0=0x7f0000;X(r[0]++,x0);x0=Y(0x46a57);
            a=X(r[1]--)*Q;y1=X(r[1]);y0=Y(r[1]++);
            a=wrap(a+mul(y0,x0));y0=Y(r[1]);r[1]-=2;a>>=4;
            Y(r[5],x0);r[5]-=6;r[2]=word(a)&0xffffff;--r[1];
            a=mul(x0,y1);x0=X(r[2]);a=wrap(a+mul(y0,x0));b=Y(r[0])*Q;
        } else {
            x0=X(r[0]--);y0=Y(r[5]++);x0=0x7f0000;
            X(r[0]++,x0);y0=Y(r[5]++);y0=Y(0x46a57);
            x0=Y(r[1]--);x1=X(r[1]);r[1]-=2;a=X(r[5]--)*Q;--r[5];
            a=wrap(a+mul(x1,y0));Y(r[5],y0);r[5]-=6;
            a=wrap(a-mul(y0,x0));b=Y(r[0])*Q;
        }
    }
    void secondPhase(bool primaryCrossing) {
        if(sync&&primaryCrossing)syncCrossing();else {
        a=x1*Q;x1=X(r[4]--);const I previous=word(b);
        a=wrap(a+x0*Q);b=X(r[4]++)*Q;y1=previous;
        const bool crossing=ext(a);if(crossing)a=wrap(a+x1*Q);
        if(!crossing) {
            X(r[0]++,word(a));Y(r[4],y1);a=Y(r[0])*Q;b=X(r[0])*Q;
            --r[1];r[5]-=6;
        } else if(Base::spectralSecond) {
            ++secondCrosses;spectralSecondCrossing();
        } else {
            ++secondCrosses;X(r[0]++,word(a));Y(r[4],y1);transform();
            x0=X(r[1]);r[1]+=2;y0=Y(r[5]);const I previousB=word(b);
            b=y0*Q;x1=X(r[5]++);y0=previousB;
            b=wrap(b+mul(y0,x0));y0=Y(r[5]++);b=wrap(b+x1*Q);
            a=Y(r[1]--)*Q;b=wrap(b+x1*Q);x0=Y(r[5]);x1=X(r[5]--);
            if(!sync&&pendingSecond&&ext(b))Base::refreshSecondAtCrossing();
            y1=s24(b>>24);b=x0*Q;b=rnd(wrap(b+mul(y1,y0)));
            y0=X(r[5]--);if(!b)a=y0*Q;else if(b<0)a=-a;
            a=wrap(a+x1*Q);x0=X(r[1]);r[1]-=2;a=wrap(a+mul(x0,y1));
            b=Y(r[0])*Q;Y(r[5],y1);r[5]-=6;
        }
        }
        const I oldA=word(a),oldB=word(b);a=wrap(a-b);
        X(r[0],oldB);Y(r[0]--,oldA);
        if(splitSources) {
            x0=X(r[0]);r[0]-=6;++r[0];x1=word(a);a=b;y0=Y(r[0]++);
            a=wrap(a+mul(x1,x0));y1=X(r[0]);y0=Y(r[0]);b=Y(r[4]--)*Q;
            splitTail();return;
        }
        if(ring) {
            x0=X(r[0]++);y1=word(a);b=wrap(b+mul(x0,y1));y0=Y(r[4]);r[4]-=2;
            x1=X(r[4]--);const I prior=word(b);b=mul(x1,y0);x0=prior;
            y1=Y(r[0]);r[0]-=6;a=mul(y0,x0);x1=Y(r[4]);a=Base::shiftl(a,4);
            b=wrap(b+mul(x1,x0));y0=X(r[4]);r[4]+=2;b=Base::shiftl(b,2);
            x0=word(a);b=wrap(b+mul(y0,x0));x0=0;
            finishPhaseHistory();
        } else {
            x0=X(r[0]++);y0=Y(r[4]--);
            b=wrap(b+y0*Q);x1=word(a);y0=Y(r[0]);r[0]-=6;
            finishPhaseHistory();
        }
    }
    void render(unsigned frames) {
        for(unsigned i=0;i<frames;++i) {
            const I old=word(b);b=x0*Q;X(r[0],old);y1=Y(r[5]);
            if(Base::e){const auto previous=crosses;firstPhase();secondPhase(crosses!=previous);}else {++Base::skips;if(splitSources)splitSkip();}
            if(!splitSources)Base::residualTail();const I output=word(a);a=X(r[3])*Q;Y(r[6]++,output);
        }
        r[4]+=2;Y(r[0]+12,Y(r[4]));X(r[0]+14,Y(0xb20));Y(r[0]+14,Y(0xb23));
    }
    // P46A/46E with alternate P4A3/P4A9/P4AA: two source/history
    // visits per output word. The outer loop owns the sole output store.
    void renderAlternate(unsigned frames) {
        alternateHistory=true;
        for(unsigned outer=0;outer<frames;++outer) {
            y0=2;
            for(unsigned inner=0;inner<2;++inner) {
                const I old=word(b);b=x0*Q;X(r[0],old);y1=Y(r[5]);
                if(Base::e){const auto previous=crosses;firstPhase();secondPhase(crosses!=previous);}
                else ++Base::skips;
                Base::residualTail();const I output=word(a);a=X(r[3])*Q;y0=output;
            }
            Y(r[6]++,y0);
        }
        r[4]+=2;Y(r[0]+12,Y(r[4]));X(r[0]+14,Y(0xb20));Y(r[0]+14,Y(0xb23));
    }
};
} // namespace virion::ti2::classic_detail
