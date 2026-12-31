#pragma once
#include "ti2_canonical_wave_source.hpp"
namespace virion::ti2::program_context {
using Word=wave_cache::Word;using Space=wave_cache::Space;using Journal=canonical_wave::Journal;
enum class Status {applied,missingWord,invalidAddress,capacity};
struct Selection {unsigned r1=0,rawDescriptor=0;std::optional<unsigned> selectedDescriptor{};};
inline unsigned bits(Word value)noexcept{return unsigned(value)&0xffffffu;}
template<class Read,class WriteJournal=Journal>struct Access {
    const Read& original;WriteJournal& journal;Status status=Status::applied;
    std::optional<Word> get(unsigned at)noexcept {
        if(status!=Status::applied)return {};if(at>0xbffff){status=Status::invalidAddress;return {};}
        auto value=journal.latest(wave_cache::key(Space::x,at));if(!value)value=original(Space::x,at);
        if(!value||!wave_cache::word(*value)){status=Status::missingWord;return {};}return value;
    }
    bool put(unsigned at,Word value)noexcept {
        if(status!=Status::applied)return false;if(at>0xbffff){status=Status::invalidAddress;return false;}
        if(!journal.stage(wave_cache::key(Space::x,at),value)){status=Status::capacity;return false;}return true;
    }
};
// P113 selects an identity without copying a descriptor bank. Input1F38 keeps
// R1 and names the actual loaded descriptor; input equal to that loaded
// identity maps R1 to1F38. Detached identities retain their original address.
template<class Read,class WriteJournal> Status select113(unsigned r1,const Read& read,WriteJournal& journal,Selection& result)noexcept {
    if(r1>0xbffff)return Status::invalidAddress;auto pending=journal;Access<Read,WriteJournal> a{read,pending};Selection next{r1,r1,{}};
    const auto loaded=a.get(0x54133);if(!loaded)return a.status;
    if(r1==0x1f38){next.selectedDescriptor=bits(*loaded);a.put(0x54132,*loaded);}
    else {next.selectedDescriptor=r1;a.put(0x54132,Word(r1));if(r1==bits(*loaded))next.r1=0x1f38;}
    if(a.status==Status::applied){journal=pending;result=next;}return a.status;
}
// P24C loads actual X(part+126), returns immediately for null, otherwise
// selects throughP113 and publishes the selected context's identity word.
template<class Read,class WriteJournal> Status select24C(unsigned part,const Read& read,WriteJournal& journal,Selection& result)noexcept {
    if(part>0xbffff-0x126)return Status::invalidAddress;auto pending=journal;Access<Read,WriteJournal> a{read,pending};
    const auto raw=a.get(part+0x126);if(!raw)return a.status;Selection next{bits(*raw),bits(*raw),{}};
    if(*raw){const auto status=select113(bits(*raw),read,pending,next);if(status!=Status::applied)return status;
        const auto identity=a.get(next.r1+2);if(!identity)return a.status;a.put(0x54136,*identity);}
    if(a.status==Status::applied){journal=pending;result=next;}return a.status;
}
// P124 always reads X(R1+27), then clears returnedR2 when current==loaded.
// It does not turn a missing descriptor word into an implied zero.
template<class Read,class WriteJournal> Status offset124(unsigned r1,const Read& read,WriteJournal& journal,unsigned& output)noexcept {
    if(r1>0xbffff-0x27)return Status::invalidAddress;Access<Read,WriteJournal> a{read,journal};
    const auto selected=a.get(0x54132),loaded=a.get(0x54133),offset=a.get(r1+0x27);
    if(!selected||!loaded||!offset)return a.status;output=*selected==*loaded?0:bits(*offset);return Status::applied;
}
inline unsigned partY(unsigned r1)noexcept{return r1+(r1>=0x4000?0x169u:0u);}
} // namespace virion::ti2::program_context
