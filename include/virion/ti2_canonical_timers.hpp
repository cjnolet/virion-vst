#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>

namespace virion::ti2::canonical_timers {

enum class Status {applied, unprepared, invalidInput, unknownRegister, unsupportedMode, overflow, capacity};

struct Timer {
    unsigned control=0, load=0, compare=0, count=0;
};

struct Snapshot {
    std::array<Timer,3> timers{};
    std::uint64_t observed=0, lastUpdate=0, nextService=0;
    unsigned interval=0;
};

struct Result {
    Status status=Status::unprepared;
    unsigned delayInstructions=0, eventCount=0;
    std::array<unsigned,6> vectors{};
    bool updated=false;
    explicit operator bool()const noexcept{return status==Status::applied;}
};

// TI2's X-port timers in internally clocked, restarting PWM mode. The
// board supplies actual instruction-counter observations, not model cycles
// or host samples. A service returns the requests in their original order.
// It does not admit them or run their firmware-specific vector bodies.
class Owner final {
    static constexpr unsigned wordCount=1u<<24, wordMask=wordCount-1;
    static constexpr unsigned enable=1, overflowInterrupt=2, compareInterrupt=4;
    static constexpr unsigned modeMask=0xf0, pwm=0x70, restart=0x200;
    static constexpr unsigned inputPin=0x1000, prescaled=0x8000;
    static constexpr unsigned overflowFlag=1u<<20, compareFlag=1u<<21;
    static constexpr unsigned flags=overflowFlag|compareFlag;
    static constexpr unsigned highAddress=0xffff8f, lowAddress=0xffff84;
    Snapshot state_{};

    struct Events {bool overflow=false, compare=false;};

    static bool supported(const Timer& timer)noexcept {
        const auto mode=timer.control&modeMask;
        if(!(timer.control&enable))return mode==0||mode==pwm;
        return mode==pwm&&(timer.control&restart)&&!(timer.control&prescaled)&&timer.load;
    }

    static Events advance(Timer& timer,unsigned ticks)noexcept {
        Events events;
        // Changing the load/count can leave the current position below the
        // recurring interval. The first walk still reaches the actual wrap.
        if(timer.count&&timer.count<timer.load){
            const auto throughWrap=wordCount-timer.count;
            const auto prefix=ticks<throughWrap?ticks:throughWrap;
            events.compare=timer.compare>timer.count&&timer.compare-timer.count<=prefix;
            timer.count=(timer.count+prefix)&wordMask;
            ticks-=prefix;
            if(timer.count)return events;
            events.overflow=true;
        }
        // One full PWM period includes the zero count at wrap, followed by
        // a separate tick which loads TLR. The compare target zero is silent.
        const auto wrapPosition=wordCount-timer.load;
        const auto period=wrapPosition+1;
        const auto position=timer.count?timer.count-timer.load:wrapPosition;
        const auto passes=[&](unsigned target)noexcept{
            const auto distance=target>position?target-position:period-(position-target);
            return ticks>=distance;
        };
        events.overflow=events.overflow||passes(wrapPosition);
        events.compare=events.compare||(timer.compare>=timer.load&&passes(timer.compare-timer.load));
        timer.count=(timer.load+unsigned((std::uint64_t(position)+ticks)%period))&wordMask;
        return events;
    }

public:
    // Called at the matching original board construction. A continuing
    // board must retain this owner or supply its complete observed snapshot.
    Status prepareCold(unsigned updateInterval)noexcept {
        Snapshot fresh;
        fresh.interval=updateInterval;
        fresh.nextService=updateInterval;
        return prepareActual(fresh);
    }

    Status prepareActual(const Snapshot& actual)noexcept {
        if(!actual.interval||actual.interval>std::numeric_limits<unsigned>::max()/2||
           actual.lastUpdate>actual.observed||actual.nextService<actual.lastUpdate)return Status::invalidInput;
        for(const auto& timer:actual.timers){
            if((timer.control|timer.load|timer.compare|timer.count)>wordMask)return Status::invalidInput;
            if(!supported(timer))return Status::unsupportedMode;
        }
        state_=actual;
        return Status::applied;
    }

    const Snapshot& snapshot()const noexcept{return state_;}

    std::optional<unsigned> read(unsigned address)const noexcept {
        if(!state_.interval||address<lowAddress||address>highAddress)return {};
        const auto offset=highAddress-address;
        const auto& timer=state_.timers[offset/4];
        switch(offset%4){
        case 0:return timer.control;
        case 1:return timer.load;
        case 2:return timer.compare;
        default:return timer.count;
        }
    }

    Status write(unsigned address,unsigned value,std::uint64_t instructions)noexcept {
        if(!state_.interval)return Status::unprepared;
        if(address<lowAddress||address>highAddress)return Status::unknownRegister;
        if(value>wordMask||instructions<state_.observed)return Status::invalidInput;
        const auto offset=highAddress-address;
        auto timer=state_.timers[offset/4];
        switch(offset%4){
        case 0:{
            const auto before=timer.control;
            if((before&enable)&&!(value&enable))value|=flags;
            if(!(before&enable)&&(value&enable)&&!(before&modeMask))timer.count=timer.load;
            timer.control=(value&~(flags|inputPin))|((before^value)&flags)|(before&inputPin);
            break;
        }
        case 1:timer.load=value;break;
        case 2:timer.compare=value;break;
        default:timer.count=value;break;
        }
        if(!supported(timer))return Status::unsupportedMode;
        state_.timers[offset/4]=timer;
        state_.observed=instructions;
        // MMIO writes do not run the earlier peripheral clock or move its
        // reported scheduling deadline.
        return Status::applied;
    }

    Result service(std::uint64_t instructions,std::size_t eventCapacity=6)noexcept {
        if(!state_.interval)return {};
        if(instructions<state_.observed)return {Status::invalidInput};
        auto next=state_;
        next.observed=instructions;
        const auto elapsed=instructions-next.lastUpdate;
        Result out{Status::applied};
        if(elapsed<next.interval)out.delayInstructions=next.interval-unsigned(elapsed);
        else {
            if((elapsed>>1)>std::numeric_limits<unsigned>::max())return {Status::overflow};
            const auto ticks=unsigned(elapsed>>1);
            next.lastUpdate=instructions-(elapsed&1);
            const auto repeat=std::uint64_t(next.interval)*2;
            if(elapsed<repeat)out.delayInstructions=unsigned(repeat-elapsed);
            out.updated=true;
            if(ticks)for(unsigned i=0;i<next.timers.size();++i){
                auto& timer=next.timers[i];
                if(!(timer.control&enable))continue;
                const auto events=advance(timer,ticks);
                const auto vector=0x54+4*i;
                if(events.overflow){
                    if(timer.control&overflowInterrupt)out.vectors[out.eventCount++]=vector+2;
                    else timer.control|=overflowFlag;
                }
                if(events.compare){
                    if(timer.control&compareInterrupt)out.vectors[out.eventCount++]=vector;
                    timer.control|=compareFlag;
                }
            }
        }
        if(out.eventCount>eventCapacity)return {Status::capacity};
        if(out.delayInstructions>std::numeric_limits<std::uint64_t>::max()-instructions)return {Status::overflow};
        next.nextService=instructions+out.delayInstructions;
        state_=next;
        return out;
    }
};

}
