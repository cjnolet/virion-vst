#pragma once
#include "ti2_postmix.hpp"
#include "ti2_performance_controllers.hpp"
namespace virion::ti2::postmix {
// These words belong to the admitted Single performance/configuration owner.
// A 512-byte Single payload does not supply any of them except Patch Volume.
// No always-enabled gates or default part/master volume are manufactured here.
struct SingleSnapshot {
    PartVolumeControls volume;
    PerformanceReceiverContext receiver;
    std::uint32_t output;
    Word mode,primaryRouting,secondaryRouting,masterQ16;
    std::uint32_t partYAddress;
};
class SingleOwner {
public:
    // Allocation/startup only, after the original configuration callbacks. A
    // same-program replay does not reinitialize POSTMIX histories or CC state.
    bool initialize(const Resources& resources,const EnvelopeTables& tables,
                    SingleSnapshot snapshot)noexcept {
        const auto history=initializePartHistory(snapshot.partYAddress);
        const auto master=masterVolumeWord(resources,snapshot.masterQ16);
        snapshot.volume.modeBit22=(snapshot.output&0x400000)!=0;
        const auto gain=partVolumeWord(tables,snapshot.volume);
        if(!history||!master||!gain||!validResources(resources)||
           !findRoute(resources,snapshot.output)||
           !coefficients(*gain,snapshot.mode,snapshot.primaryRouting,snapshot.secondaryRouting))return false;
        snapshot_=snapshot;state_=*history;composed_=gain;master_=master;
        initialized_=true;return true;
    }
    // Applies the actual CC7/CC11 gate result, including bulk-context behavior.
    // It does not notify matrix targets; the matrix owner supplies its retained
    // destination word separately through patchVolumeCoordinate().
    PerformanceReceiveResult receive(const EnvelopeTables& tables,unsigned controller,
                                      Word rawQ16,PerformanceReceiverContext context)noexcept {
        const auto received=performanceVolumeReceive(controller,rawQ16,context);
        if(!initialized_||!received.valid)return {};
        snapshot_.receiver=context;
        if(received.write) {
            if(controller==7)snapshot_.volume.channelVolumeQ16=received.word;
            else snapshot_.volume.field29Q16=received.word;
            composed_=partVolumeWord(tables,snapshot_.volume);
        }
        return received;
    }
    // The Engine matrix getter is already raw Q16. Nullopt invalidates this
    // original path instead of recycling a stale target or fitted native gain.
    bool patchVolumeCoordinate(const EnvelopeTables& tables,std::optional<Word> coordinate)noexcept {
        if(!initialized_)return false;
        if(!coordinate){composed_.reset();return false;}
        snapshot_.volume.patchVolumeQ16=*coordinate;
        composed_=partVolumeWord(tables,snapshot_.volume);return composed_.has_value();
    }
    // Part Volume and output selection are configuration receivers, separate
    // from Patch Volume and MIDI Expression. Preserve their actual ownership.
    bool configuration(const Resources& resources,const EnvelopeTables& tables,
                       Word partVolumeQ16,std::uint32_t output,Word mode,
                       Word primaryRouting,Word secondaryRouting)noexcept {
        if(!initialized_||!findRoute(resources,output))return false;
        auto next=snapshot_;next.output=output;next.mode=mode;
        next.primaryRouting=primaryRouting;next.secondaryRouting=secondaryRouting;
        next.volume.field2aQ16=partVolumeQ16;next.volume.modeBit22=(output&0x400000)!=0;
        const auto gain=partVolumeWord(tables,next.volume);
        if(!gain||!coefficients(*gain,mode,primaryRouting,secondaryRouting))return false;
        snapshot_=next;composed_=gain;return true;
    }
    bool masterVolume(const Resources& resources,Word rawQ16)noexcept {
        if(!initialized_)return false;
        const auto next=masterVolumeWord(resources,rawQ16);
        if(!next)return false;
        snapshot_.masterQ16=rawQ16;master_=next;return true;
    }
    // Stage binding: literal post-Character/post-global-FX X-bus words enter
    // once, with the composed coefficient applied only here. Output shared
    // descriptor epochs are retired by the scheduler, outside this method.
    Status processOriginalPostFx(const Resources& resources,const Stereo& words,
                                 Output& output,LiveCoefficients live)noexcept {
        if(!initialized_||!composed_||!master_)return Status::invalidInput;
        bool found=false;
        for(auto& coefficient:live.values)if(coefficient.address==0x520b7){coefficient.value=*master_;found=true;}
        if(!found)return Status::missingCoefficient;
        return process(resources,words,output,
            {*composed_,snapshot_.mode,snapshot_.primaryRouting,snapshot_.secondaryRouting,snapshot_.output},live,state_);
    }
    std::optional<Word> composedCoefficient()const noexcept{return composed_;}
    const State& audioState()const noexcept{return state_;}
    const SingleSnapshot& snapshot()const noexcept{return snapshot_;}
private:
    bool initialized_=false;
    SingleSnapshot snapshot_{};
    State state_{};
    std::optional<Word> composed_,master_;
};
} // namespace virion::ti2::postmix
