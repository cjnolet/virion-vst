#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>

namespace virion::ti2_control_smooth {
// TI2's control-receiver scheduler, recovered from P51A10/P0C1C/P51A8B.
// These are stored Q16 control words, not normalized controls or audio samples.
// It owns the original sixteen seven-word records for one Single-mode part.
// Calls are explicit: no guessed wall-clock rate, MIDI transport or smoothing
// milliseconds. The adapter supplies original receiver eligibility and global
// tick/shift inputs. No firmware data, original instruction words or lookup
// resources are included here. No allocation, lock, added lookahead or I/O.
struct Record {
    std::int32_t active=0, sequence=0, owner=0, receiver=0;
    std::int32_t current=0, target=0, increment=0;
};
struct Dispatch {
    unsigned receiver=0;
    std::int32_t value=0;
    bool queued=false;
};
// TI musical-clock subdivisions expressed mathematically in 192 ticks/bar.
// Raw4..20 correspond to the public TI2 Quantise labels, in their stored order.
inline constexpr unsigned quantiseTicks(unsigned raw) noexcept {
    constexpr std::array<unsigned,17> numerator{{1,1,1,1,1,1,3,3,3,3,1,1,1,1,2,3,1}};
    constexpr std::array<unsigned,17> denominator{{64,32,16,8,4,2,64,32,16,8,24,12,6,3,3,4,1}};
    return raw>=4 && raw<=20?192*numerator[raw-4]/denominator[raw-4]:0;
}
class Controller final {
public:
    // Owner is an opaque, nonzero 23-bit part identity. It is never dereferenced.
    explicit Controller(unsigned owner=0x10000) noexcept:owner_(owner) {}
    void reset() noexcept {records_={};sequence_=0;countdown_=0;}
    // P51AFC changes mode without clearing records, phase or countdown.
    bool setMode(unsigned raw) noexcept {
        if(raw>20)return false;
        mode_=raw<4?std::int32_t(raw<<16):std::int32_t(0x40000+quantiseTicks(raw));
        return true;
    }
    std::int32_t modeWord()const noexcept {return mode_;}
    std::int32_t countdown()const noexcept {return countdown_;}
    std::int32_t sequence()const noexcept {return sequence_;}
    // Select another retained Single part without replacing the shared16
    // records or sequence. Mode/countdown are actual words of that part.
    bool selectOwner(unsigned owner,unsigned rawMode,std::int32_t countdown)noexcept {
        if(!owner||owner>0x7fffff||rawMode>20||countdown< -0x800000||countdown>0x7fffff)return false;
        owner_=owner;setMode(rawMode);countdown_=countdown;return true;
    }
    // P51ACD / P51ADD: explicit original retirement/invalidation services.
    // Identity reuse is the allocator's decision, never an inferred note-off.
    bool clearOwner(unsigned owner)noexcept {
        if(!owner||owner>0x7fffff)return false;
        for(auto& record:records_)if(record.owner==std::int32_t(owner))record={};return true;
    }
    bool clearReceiver(unsigned owner,unsigned receiver)noexcept {
        if(!owner||owner>0x7fffff||!receiver||receiver>0x7fffff)return false;
        for(auto& record:records_)if(record.owner==std::int32_t(owner)&&record.receiver==std::int32_t(receiver))record={};return true;
    }
    const std::array<Record,16>& records()const noexcept {return records_;}
    // Controlled canonical-callback continuation only. Adopt one actual
    // external queue-word store in firmware order, without dispatch/reset.
    // A record can be transiently partial while P51ADD clears seven cells.
    bool adoptQueueStore(unsigned address,std::int32_t value)noexcept {
        if(address<0x49951||address>=0x49951+16*7||value< -0x800000||value>0x7fffff)return false;
        auto& r=records_[(address-0x49951)/7];
        switch((address-0x49951)%7){case 0:r.active=value;break;case 1:r.sequence=value;break;case 2:r.owner=value;break;case 3:r.receiver=value;break;case 4:r.current=value;break;case 5:r.target=value;break;case 6:r.increment=value;break;}
        return true;
    }
    bool adoptSequenceWord(std::int32_t value)noexcept {
        if(value< -0x800000||value>0x7fffff)return false;sequence_=value;return true;
    }
    // Pre-512 descriptor ingress remains keyed by its real memory identity.
    // P519D9..E0 produces a signed24 pitch word; pressure is nonnegative.
    std::optional<Dispatch> receivePerformanceDescriptor(unsigned receiver,std::int32_t target,bool eligible)noexcept {
        if((receiver!=0x47b50&&receiver!=0x47b4e)||target< -0x800000||target>0x7fffff||(receiver==0x47b4e&&target<0))return {};
        return receiveImpl(receiver,target,eligible,false);
    }

    // receiver is an opaque 23-bit callback descriptor identity, not a knob ID.
    // eligible is the original callback's first-program-word !=0 condition.
    // specialZeroContext models P51AF0's exact receiver4FC0B / partY[-2]==0
    // intervention: that receiver has an eight-raw minimum ramp coefficient.
    // Input words span raw0..127 (Q16), including intermediate fractions.
    // Invalid input leaves all scheduler state unchanged.
    std::optional<Dispatch> receive(unsigned receiver,std::int32_t target,
                                    bool eligible,bool specialZeroContext=false) noexcept {
        if(target<0||target>0x7f0000)return {};
        return receiveImpl(receiver,target,eligible,specialZeroContext);
    }
private:
    std::optional<Dispatch> receiveImpl(unsigned receiver,std::int32_t target,bool eligible,bool specialZeroContext)noexcept {
        if(!owner_||owner_>0x7fffff||!receiver||receiver>0x7fffff)return {};
        if(!eligible || mode_==0)return Dispatch{receiver,target,false};
        Record* slot=nullptr;bool matched=false;
        std::int32_t oldest=0x7f0000;
        for(auto& record:records_) {
            if(record.owner==std::int32_t(owner_) &&
               record.receiver==std::int32_t(receiver)){slot=&record;matched=true;break;}
            if(!record.active && record.sequence<oldest){oldest=record.sequence;slot=&record;}
        }
        // Existing active records of other receivers are not eviction targets:
        // the original P51A73 free-slot selection runs only for inactive slots.
        if(!slot)return Dispatch{receiver,target,false};
        if(!matched) {
            slot->owner=std::int32_t(owner_);slot->receiver=std::int32_t(receiver);
            slot->current=slot->target=target;
        }
        const bool wasActive=slot->active!=0;
        sequence_=std::int32_t(dsp_lab::sign_extend((std::uint32_t(sequence_)+1)&0xffffffu,24));
        slot->active=std::int32_t(0x49951+7*std::size_t(slot-records_.data()));
        slot->sequence=sequence_;
        if(mode_>=0x40000) {
            slot->target=target;slot->increment=0;
        } else {
            const auto distance=std::int64_t(target)-slot->current;
            if(!wasActive && mode_==0x20000 && (distance>0x20000 || distance< -0x20000))
                slot->current=std::clamp<std::int32_t>(target+0x300,-0x800000,0x7fffff);
            slot->target=target;
            const auto delta=slot->target-slot->current;
            auto coefficient=std::clamp(delta<0?-delta:delta,0x10000,0x100000);
            if(specialZeroContext)coefficient=std::max(coefficient,0x80000);
            slot->increment=dsp_lab::runtime::floorShiftClampI64x2<29,24>({
                std::int64_t(coefficient)*std::clamp(delta,-0x800000,0x7fffff),0})[0];
        }
        return Dispatch{receiver,slot->current,true};
    }
    // P0C1C: one global ordinary control service. Shift is the explicit
    // Y4856B integer (the original 48k setup has4), not a sample-rate guess.
    // For the supported shift domain, all products fit signed64. Invalid shift
    // performs no work. The callback must not throw or reenter this object.
public:
    template<class Apply>
    bool ordinaryTick(unsigned shift,Apply&& apply) noexcept {
        if(shift>8)return false;
        if(mode_>=0x40000)return true;
        for(auto& record:records_)if(record.active) {
            const auto candidate=std::int64_t(record.current)+
                std::int64_t(record.increment)*(std::int64_t{1}<<shift);
            record.current=std::int32_t(record.increment<0?
                std::max(candidate,std::int64_t(record.target)):
                std::min(candidate,std::int64_t(record.target)));
            record.active=record.current==record.target?0:0x10000;
            apply(unsigned(record.receiver),record.current);
        }
        return true;
    }
    // P0C1E..2B loads EACH record's R1, resolves its R4, and reads that
    // owner's mode. Y481A3 zero admits all owners; working replay restricts
    // service to its actual part. ReadMode returns a live canonical mode word.
    template<class ReadMode,class Apply>
    bool ordinaryTickOwned(unsigned shift,unsigned gateOwner,const ReadMode& readMode,Apply&& apply)noexcept {
        if(shift>8||gateOwner>0x7fffff)return false;
        std::array<std::int32_t,16> modes{};
        for(unsigned i=0;i<records_.size();++i){const auto& r=records_[i];
            if(!r.active||(gateOwner&&unsigned(r.owner)!=gateOwner))continue;
            const auto mode=readMode(unsigned(r.owner));if(!mode||*mode< -0x800000||*mode>0x7fffff)return false;modes[i]=*mode;
        }
        for(unsigned i=0;i<records_.size();++i){auto& r=records_[i];
            if(!r.active||(gateOwner&&unsigned(r.owner)!=gateOwner)||modes[i]>=0x40000)continue;
            const auto candidate=std::int64_t(r.current)+std::int64_t(r.increment)*(std::int64_t{1}<<shift);
            r.current=std::int32_t(r.increment<0?std::max(candidate,std::int64_t(r.target)):std::min(candidate,std::int64_t(r.target)));
            r.active=r.current==r.target?0:0x10000;apply(unsigned(r.owner),unsigned(r.receiver),r.current);
        }
        return true;
    }
    // P51A8B: countdown advances once when X[B54]+X[46EAF] is nonzero.
    // resetPrimary is X46EAF!=0, resetSecondary is XB57!=0. Primary reset is
    // itself a service event; secondary reset alone does not create one.
    template<class Apply>
    void musicalTick(bool pulse,bool resetPrimary,bool resetSecondary,Apply&& apply) noexcept {
        if(mode_<0x40000)return;
        if(countdown_<=0)countdown_=mode_-0x40000;
        if(!pulse && !resetPrimary)return;
        --countdown_;
        if(resetPrimary || resetSecondary)countdown_=0;
        if(countdown_==0)flush(apply);
    }
    template<class Apply>
    void noteOn(Apply&& apply) noexcept {if(mode_==0x30000)flush(apply);}
private:
    template<class Apply>
    void flush(Apply&& apply) noexcept {
        for(auto& record:records_)if(record.active&&record.owner==std::int32_t(owner_)) {
            record.current=record.target;record.active=0;
            apply(unsigned(record.receiver),record.current);
        }
    }
    unsigned owner_;
    std::int32_t mode_=0,sequence_=0,countdown_=0;
    std::array<Record,16> records_{};
};
} // namespace virion::ti2_control_smooth
