#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <array>
#include <cstdint>
#include <optional>

namespace virion::ti2::quality_owner {
using Word=std::int32_t;
constexpr std::int64_t one=0x1000000;
inline bool word(Word v)noexcept{return v>=-8388608&&v<=8388607;}
inline Word transfer(std::int64_t v)noexcept{return dsp_lab::runtime::floorShiftClampI64x2<24,24>({v,0})[0];}
inline Word rounded(std::int64_t v)noexcept{return dsp_lab::runtime::roundShiftEvenClampI64x2<24,24>({v,0})[0];}
struct Row {Word ordinate=0;std::uint32_t callback=0;Word upper=0;};
struct Profile {unsigned count=0;std::array<Row,16> rows{};};
// Private authenticated loader/live-epoch resource. Neither table values nor
// original instruction words are embedded in the native implementation.
struct Resources {
    std::array<Profile,3> profiles{};
    std::array<std::array<Word,2>,2> oscillatorPairs{}; // Y469CA..469CD
    std::array<std::array<std::uint32_t,3>,2> instructions{}; // ordinary, alternate
    bool valid()const noexcept {
        for(unsigned p=0;p<3;++p) {
            const auto& profile=profiles[p];if(profile.count<1||profile.count>16)return false;
            Word previous=-1;
            for(unsigned i=0;i<profile.count;++i) {
                const auto& r=profile.rows[i];
                if(!word(r.ordinate)||r.ordinate<0||!word(r.upper)||r.upper<=previous)return false;
                if(r.callback!=0x101&&r.callback!=(p==0?0x54ab6u:p==1?0x56268u:0x56274u))return false;
                previous=r.upper;
            }
            if(previous!=0x7fffff)return false;
        }
        for(const auto& pair:oscillatorPairs)for(auto w:pair)if(!word(w))return false;
        for(const auto& mode:instructions)for(auto w:mode)if(w>0xffffff)return false;
        if(instructions[0]==instructions[1])return false;
        return true;
    }
};
inline std::optional<Resources> parseResources(const std::uint8_t* bytes,std::size_t size)noexcept {
    constexpr unsigned words=4+3*(1+16*3)+4+6;
    if(!bytes||size!=4*words)return std::nullopt;
    constexpr dsp_lab::WordFormat format{4,32,dsp_lab::ByteOrder::little};
    unsigned offset=0;
    const auto get=[&](){return std::uint32_t(dsp_lab::read_unsigned_word(bytes,size,offset++,format));};
    if(get()!=0x51554f57||get()!=1||get()!=3||get()!=16)return std::nullopt;
    Resources r;
    for(auto& profile:r.profiles) {
        profile.count=get();if(profile.count>16)return std::nullopt;
        for(unsigned i=0;i<16;++i) {
            const auto a=get(),b=get(),c=get();
            if(a>0xffffff||b>0xffffff||c>0xffffff)return std::nullopt;
            if(i>=profile.count&&(a||b||c))return std::nullopt;
            profile.rows[i]={Word(dsp_lab::sign_extend(a,24)),b,Word(dsp_lab::sign_extend(c,24))};
        }
    }
    for(auto& pair:r.oscillatorPairs)for(auto& w:pair){const auto bits=get();if(bits>0xffffff)return std::nullopt;w=Word(dsp_lab::sign_extend(bits,24));}
    for(auto& mode:r.instructions)for(auto& w:mode)w=get();
    if(!r.valid())return std::nullopt;
    return r;
}
// Literal physical slots R0=$50+i*$32. These source cells complement the
// existing physical metadata pool; they are not native Engine voice indices.
// Freeing metadata does not clear these fields. The real initializer owns that.
struct Physical {
    Word x26=0,x18=0,x15=0,y15=0,x16=0,y16=0,x23=0;
    bool valid()const noexcept {for(auto w:{x26,x18,x15,y15,x16,y16,x23})if(!word(w))return false;return true;}
};
struct PhysicalBank {
    unsigned count=0; // actual X49236, not a guessed polyphony limit
    std::array<Physical,55> slots{};
    bool valid()const noexcept {
        if(count>55)return false;
        for(const auto& s:slots)if(!s.valid())return false;
        return true;
    }
};
struct State {
    Word override54A2F=0,current54A2C=0,prior54A2D=0;
    std::array<std::uint32_t,3> cursors{};
    std::uint32_t scratch54A2E=0;
    Word achieved54AB3=0,requested54AB4=0,priorOwners54AB5=0;
    Word owners5412E=0,rebuilding545FD=0,cooldown54144=0,changed54143=0;
    Word spanY2A=0,exponentY2B=0,target5413B=0,maximum56267=0,unitY16=0;
    Word y34=0,x4816D=0,x4816F=0;
    std::array<Word,5> y46A5A{};
    std::array<std::uint32_t,3> code{}; // actual P4A3/P4A9/P4AA epoch
    bool valid()const noexcept {
        for(auto w:{override54A2F,current54A2C,prior54A2D,achieved54AB3,requested54AB4,
            priorOwners54AB5,owners5412E,rebuilding545FD,cooldown54144,changed54143,
            spanY2A,exponentY2B,target5413B,maximum56267,unitY16,y34,x4816D,x4816F})if(!word(w))return false;
        for(auto w:y46A5A)if(!word(w))return false;
        for(auto w:code)if(w>0xffffff)return false;
        for(auto p:cursors)if(p>0xffffff)return false;
        return scratch54A2E<=0xffffff&&unitY16==1&&exponentY2B>=6&&exponentY2B<=9&&spanY2A==(1<<exponentY2B)&&achieved54AB3>=0&&achieved54AB3<=3&&requested54AB4>=0&&requested54AB4<=3;
    }
};
enum class OscillatorCode { ordinary,alternate };
// This returns the actual typed callback selection represented by the three
// original patch cells. Unknown/live-patched code is never called ordinary.
inline std::optional<OscillatorCode> oscillatorCode(const Resources& r,const State& s)noexcept {
    if(s.code==r.instructions[0])return OscillatorCode::ordinary;
    if(s.code==r.instructions[1])return OscillatorCode::alternate;
    return std::nullopt;
}
inline bool refreshPhysical(const State& s,PhysicalBank& bank)noexcept {
    if(s.rebuilding545FD)return true;
    if(bank.count==0)return false;
    for(unsigned i=0;i<bank.count;++i) {
        auto& p=bank.slots[i];
        p.x26=Word(dsp_lab::sign_extend((std::uint32_t(p.x26)&0xffffffu)|0x400000u,24)); // bit $16 = decimal22
        p.x15=p.y15=p.x16=p.y16=p.x23=p.x18;
    }
    return true;
}
// Original P4F8E2. Parameter is the actual short-immediate boolean word.
inline bool oscillatorFirst(State& s,PhysicalBank& bank,const Resources& r,Word flag)noexcept {
    if(flag) {
        if(s.y46A5A[3]>=64)return true;
        s.y46A5A[3]=64;s.y46A5A[2]=2;s.y46A5A[4]=0xc000;s.code=r.instructions[1];
    } else {
        if(s.y46A5A[3]==1)return true;
        s.y46A5A[3]=1;s.y46A5A[2]=64;s.y46A5A[4]=0;s.code=r.instructions[0];
    }
    return refreshPhysical(s,bank);
}
// Original P4F8BB. MAC x0,#$f addresses two-word rows at flag0/short#1.
inline bool oscillatorSecond(State& s,PhysicalBank& bank,const Resources& r,Word flag)noexcept {
    if(flag!=0&&flag!=0x10000)return false;
    const auto& pair=r.oscillatorPairs[flag?1:0];
    if(s.y46A5A[0]==pair[0])return true; // pair[1] is deliberately not compared
    s.y46A5A[0]=pair[0];s.y46A5A[1]=pair[1];return refreshPhysical(s,bank);
}
// P56274 is not a saved quality flag: execute both original callbacks in order.
inline bool quality(State& s,PhysicalBank& bank,const Resources& r,Word ordinate)noexcept {
    s.y34=ordinate<0x10000?0x10000:0;
    s.x4816D=ordinate>=0x20000?0x10000:0;
    if(!oscillatorFirst(s,bank,r,s.x4816D))return false;
    s.x4816F=s.y34;
    return oscillatorSecond(s,bank,r,s.y34);
}
inline void maximum(State& s,Word ordinate)noexcept {
    const auto value=std::int64_t(rounded(8*one-16*std::int64_t(ordinate)))+s.unitY16;
    s.maximum56267=Word(std::max<std::int64_t>(value,2));
}
// Actual P54AB6, including owner/rebuild shortcuts and deferred span growth.
inline void graphSpan(State& s,Word ordinate)noexcept {
    const auto oldOwners=s.priorOwners54AB5;s.priorOwners54AB5=s.owners5412E;
    const auto increment=Word(std::max<std::int64_t>(std::int64_t(rounded(4*one-8*std::int64_t(ordinate)))-1,0));
    const auto exponent=increment+6;
    if(!oldOwners||s.rebuilding545FD) {
        s.achieved54AB3=increment;s.exponentY2B=exponent;s.spanY2A=Word(1u<<unsigned(exponent));return;
    }
    s.requested54AB4=increment;
    if(exponent<s.exponentY2B) {
        s.exponentY2B=exponent;s.spanY2A=Word(1u<<unsigned(exponent));
        s.achieved54AB3=increment;s.changed54143=0;s.cooldown54144=0;
    } else if(exponent>s.exponentY2B&&!s.cooldown54144)s.cooldown54144=-0x10000;
}
inline void target(State& s)noexcept {
    const auto coordinate=transfer(std::max<std::int64_t>(std::int64_t(s.current54A2C)-0x100000,0)*4*one);
    const auto generated=rounded(192*one+std::int64_t(coordinate)*2688);
    s.target5413B=s.cooldown54144?1536:std::max(generated,Word(2*s.spanY2A));
}
inline bool dispatch(State& s,PhysicalBank& bank,const Resources& r,unsigned profile)noexcept {
    constexpr std::array<unsigned,3> bases{{0x54a7b,0x54a8f,0x54aa6}};
    const auto base=bases[profile];s.scratch54A2E=base;
    if(s.current54A2C<=-1)return true; // sentinel test has no callback or cursor change
    const auto& p=r.profiles[profile];
    for(unsigned i=0;i<p.count;++i)if(s.current54A2C<=p.rows[i].upper) {
        const auto& row=p.rows[i];s.scratch54A2E=base+3*(i+1);
        switch(row.callback) {
        case 0x101:break;
        case 0x54ab6:graphSpan(s,row.ordinate);break;
        case 0x56268:maximum(s,row.ordinate);break;
        case 0x56274:if(!quality(s,bank,r,row.ordinate))return false;break;
        default:return false;
        }
        return true;
    }
    return false;
}
// Callable producer for graph_budget::SingleOwner's REAL load/quality methods.
// References are canonical original-cell owners, not copied native worker state.
class Owner final {
public:
    Owner(State& state,PhysicalBank& physical,const Resources& resources)noexcept
        :state_(state),physical_(physical),resources_(resources) {}
    bool load(Word coordinate)noexcept {
        if(!word(coordinate)||!state_.valid()||!physical_.valid()||!resources_.valid())return false;
        auto s=state_;auto bank=physical_;
        s.current54A2C=s.override54A2F?s.override54A2F:coordinate;
        if(s.current54A2C==s.prior54A2D){state_=s;return true;}
        for(unsigned i=0;i<3;++i) {
            if(!dispatch(s,bank,resources_,i))return false;
            s.cursors[i]=s.scratch54A2E;
            if(i==0)target(s);
        }
        s.prior54A2D=s.current54A2C;state_=s;physical_=bank;return true;
    }
    bool qualityZero()noexcept {
        if(!state_.valid())return false;maximum(state_,0);return true;
    }
    Word cooldown()const noexcept{return state_.cooldown54144;}
    bool finishGlobalService(Word graphBusy)noexcept {
        if(!state_.valid()||!word(graphBusy))return false;
        auto s=state_;
        if(!s.cooldown54144)return true;
        if(s.cooldown54144>0) {
            --s.cooldown54144;
            if(s.cooldown54144){state_=s;return true;}
            if(s.achieved54AB3>=s.requested54AB4){s.changed54143=0;state_=s;return true;}
        }
        if(!graphBusy) {
            if(s.exponentY2B>=9)return false;
            s.changed54143=s.unitY16;s.achieved54AB3+=s.unitY16;s.exponentY2B+=s.unitY16;
            s.cooldown54144=s.spanY2A/64;s.spanY2A*=2;
        }
        state_=s;return true;
    }
private:
    State& state_;PhysicalBank& physical_;const Resources& resources_;
};
} // namespace virion::ti2::quality_owner
