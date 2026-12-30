#pragma once
#include "ti2_canonical_wave_source.hpp"
#include "ti2_voice_work_owner.hpp"
#include <algorithm>
namespace virion::ti2::physical_note_control {
using Word=wave_cache::Word;using Space=wave_cache::Space;using Journal=canonical_wave::Journal;
enum class Status {applied,missingWord,invalidInput,invalidSequence,capacity};
enum class Operation {pedal,modeOff,modeOn,scanHold,resetKeys,clearHistory};
// Actual original R1/R4 and Y1/Y0. All operations preserve Y1/Y0 and R1/R4;
// scanHold additionally performs the original X/Y3 save and restore.
struct Registers {unsigned part=0,partY=0;Word pitch=0,velocity=0;};
template<class Read>class Machine {
public:
    const Read& original;Journal& journal;Registers r;Status status=Status::applied;
    Word get(Space area,unsigned at)noexcept {
        if(status!=Status::applied)return 0;if(at>0xbffff){status=Status::invalidInput;return 0;}
        auto value=journal.latest(wave_cache::key(area,at));if(!value)value=original(area,at);
        if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
    }
    void put(Space area,unsigned at,Word value)noexcept {
        if(status!=Status::applied)return;if(at>0xbffff){status=Status::invalidInput;return;}
        if(!journal.stage(wave_cache::key(area,at),value))status=Status::capacity;
    }
    Word x(unsigned at)noexcept{return get(Space::x,at);}Word y(unsigned at)noexcept{return get(Space::y,at);}
    void sx(unsigned at,Word value)noexcept{put(Space::x,at,value);}void sy(unsigned at,Word value)noexcept{put(Space::y,at,value);}
    unsigned count()noexcept {const auto value=x(0x49236);if(status!=Status::applied)return 0;if(value<1||value>Word(voice_work::physicalCount)){status=Status::invalidSequence;return 0;}return unsigned(value);}
    void resetKeys()noexcept {
        sx(r.part+0x11b,Word(r.part+0x11c));sy(r.partY+0x11b,Word(r.part+0x11c));
        sx(r.part+0x97,Word(r.part+0xa1));sy(r.partY+0x97,Word(r.part+0xa1));sx(r.part+0x9a,0);
    }
    void clearHistory()noexcept {for(unsigned i=0;i<12;++i){sx(0x49b3e + i,0);sx(0x49b50+i,0);}sx(0x485a6,0);}
    void modeOn()noexcept {
        const auto n=count();for(unsigned i=0;i<n&&status==Status::applied;++i){const auto at=unsigned(voice_work::PhysicalPool::address(i));
            if(x(at+0x2c)!=Word(r.part))continue;const auto state=y(at+0x2c);if(state!=0x50000)sy(at+0x2c,std::min<Word>(state,-0x10000));}
    }
    void modeOff()noexcept {resetKeys();clearHistory();modeOn();}
    void pedal(Word control)noexcept {
        sx(r.part+0x117,control);if(control)return;
        const auto n=count();for(unsigned i=0;i<n&&status==Status::applied;++i){const auto at=unsigned(voice_work::PhysicalPool::address(i));
            if(x(at+0x2c)==Word(r.part)&&y(at+0x2c)==0)sy(at+0x2c,-0x10000);}
    }
    void scanHold()noexcept {
        sx(3,r.pitch);sy(3,r.velocity);bool active=false;const auto n=count();
        for(unsigned i=0;i<n&&status==Status::applied;++i){const auto at=unsigned(voice_work::PhysicalPool::address(i));if(x(at+0x2c)!=Word(r.part))continue;
            const auto state=y(at+0x2c);if(state>0&&state!=0x50000)active=true;}
        if(!active&&x(r.part+0x117)<=0){sx(r.part+0x117,-0x10000);modeOff();}
        (void)x(3);(void)y(3); // original L3 restore performs both actual reads
    }
};
template<class Read>Status process(Operation operation,Registers input,const Read& read,Journal& writes,Word control=0)noexcept {
    if(input.part<0x40||input.part>0xbffff-0x11c||input.partY<0x40||input.partY>0xbffff-0x11b||
       !wave_cache::word(input.pitch)||!wave_cache::word(input.velocity)||!wave_cache::word(control))return Status::invalidInput;
    auto pending=writes;Machine<Read> machine{read,pending,input};
    switch(operation){case Operation::pedal:machine.pedal(control);break;case Operation::modeOff:machine.modeOff();break;
        case Operation::modeOn:machine.modeOn();break;case Operation::scanHold:machine.scanHold();break;
        case Operation::resetKeys:machine.resetKeys();break;case Operation::clearHistory:machine.clearHistory();break;
        default:machine.status=Status::invalidInput;break;}
    if(machine.status==Status::applied)writes=pending;return machine.status;
}
} // namespace virion::ti2::physical_note_control
