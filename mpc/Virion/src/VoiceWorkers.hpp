#pragma once

#include "../../../include/virion/engine.hpp"
#include "mpc_plugin.h"
#include <dsp_lab/runtime_thread_placement.hpp>
#include <atomic>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <thread>

// Owned by the queued engine renderer. Only the engine worker can submit or
// wait for a job. The host callback keeps its existing nonblocking transport.
class VirionVoiceWorkers {
public:
    static constexpr size_t maxBanks=4;
    static constexpr size_t maxFrames=256;

    explicit VirionVoiceWorkers(virion::Engine& primary) {
        banks_[0]=&primary;
        for(size_t i=0;i<maxBanks;++i)effectTracks_[i]=effectFrames_[i].data();
    }
    // Provisioning runs on a control thread. A helper cannot contribute to
    // a job until its engine and thread have both been published.
    void addBank(std::unique_ptr<virion::Engine> engine) {
        const auto i=preparedCount();
        auto& helper=helpers_[i-1];
        helper.engine=std::move(engine);
        banks_[i]=helper.engine.get();
        helper.thread=std::thread([this,i]{run(i);});
        prepared_.store(i+1,std::memory_order_release);
    }
    ~VirionVoiceWorkers() {
        {
            std::lock_guard<std::mutex> lock(mutex_);
            stop_=true;
        }
        work_.notify_all();
        for(auto& helper:helpers_)if(helper.thread.joinable())helper.thread.join();
        // A failed restoration holds the claim until every affected thread
        // is gone, including the coordinator, which the caller already joined.
        releasePlacement();
    }

    size_t count() const {return count_;}
    size_t preparedCount() const {return prepared_.load(std::memory_order_acquire);}
    void setCount(size_t count) {count_=count;}
    virion::Engine& bank(size_t i) {return *banks_[i];}

    // Owned by the coordinator thread, with all helper handles kept alive
    // by the pool. No affinity calls run on the host's callback thread.
    class Placement {
    public:
        explicit Placement(VirionVoiceWorkers& pool) noexcept : pool_(pool) {}
        ~Placement() {restore();}

        void update(bool fourBanksActive) noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
            if(!fourBanksActive) {
                if(wasActive_)restore();
                wasActive_=false;
                failed_=false;
                return;
            }
            wasActive_=true;
            if(pool_.cpuPlan_.count()!=maxBanks || pinned_ || failed_ || !pool_.tryClaimPlacement())return;
            for(size_t i=1;i<maxBanks;++i) {
                if(!affinity_[i].pin(pool_.cpuPlan_.cpu(i),pool_.helpers_[i-1].thread.native_handle())) {
                    failed_=true;
                    restore();
                    return;
                }
            }
            if(!affinity_[0].pin(pool_.cpuPlan_.cpu(0))) {
                failed_=true;
                restore();
                return;
            }
            pinned_=true;
#else
            (void)pool_;
            (void)fourBanksActive;
#endif
        }

    private:
        void restore() noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
            if(!pool_.ownsPlacement_)return;
            bool restored=true;
            for(auto& affinity:affinity_)restored=affinity.restore() && restored;
            pinned_=false;
            if(restored)pool_.releasePlacement();
#endif
        }
        VirionVoiceWorkers& pool_;
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        std::array<dsp_lab::rt::ScopedThreadCpuAffinity,maxBanks> affinity_{};
        bool wasActive_=false,pinned_=false,failed_=false;
#endif
    };
#ifdef VIRION_ADAPTER_TEST
    size_t inlineSpansForTest() const {return inlineSpans_;}
    std::array<size_t,maxBanks-1> helperSpansForTest() const {return helperSpans_;}
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    bool helperAffinityForTest(size_t bank,cpu_set_t& mask) {
        return bank>0 && bank<preparedCount() &&
            ::pthread_getaffinity_np(helpers_[bank-1].thread.native_handle(),sizeof(mask),&mask)==0;
    }
#endif
#endif

    void advanceFreePhaseForArpEvent() {
        for(size_t i=0;i<count_;++i)banks_[i]->advanceBankFreePhase();
    }
    void render(float* left,float* right,size_t frames,bool externalArpClock=false,bool firstPhaseAdvanced=false,
                double arpMatrix=0.0) {
        for(size_t offset=0;offset<frames;) {
            const auto count=std::min(maxFrames,frames-offset);
            const bool phaseAdvanced=firstPhaseAdvanced && offset==0;
            const bool deferPatchVolume=banks_[0]->effectsUseDeferredPatchVolume();
            if(preferInline(count,externalArpClock)) {
                for(size_t i=0;i<count_;++i)renderBank<true>(i,count,externalArpClock,phaseAdvanced,deferPatchVolume,arpMatrix);
#ifdef VIRION_ADAPTER_TEST
                ++inlineSpans_;
#endif
            } else {
                {
                    std::lock_guard<std::mutex> lock(mutex_);
                    frames_=count;
                    jobBanks_=count_;
                    jobExternalArpClock_=externalArpClock;
                    jobPhaseAdvanced_=phaseAdvanced;
                    jobDeferPatchVolume_=deferPatchVolume;
                    jobArpMatrix_=arpMatrix;
                    remaining_=count_-1;
                    ++generation_;
                }
                work_.notify_all();
                renderBank(0,count,externalArpClock,phaseAdvanced,deferPatchVolume,arpMatrix);
                {
                    std::unique_lock<std::mutex> lock(mutex_);
                    done_.wait(lock,[this]{return remaining_==0;});
                }
            }
            for(size_t i=1;i<count_;++i)
                for(size_t frame=0;frame<count;++frame) {
                    buffers_[0][frame].left+=buffers_[i][frame].left;
                    buffers_[0][frame].right+=buffers_[i][frame].right;
                }
            banks_[0]->renderEffectsBus(buffers_[0].data(),left+offset,right+offset,count,
                banks_[0]->hasSharedEffectModulation()?effectTracks_.data():nullptr,count_,
                deferPatchVolume ? postDistortionGains_.data() : nullptr);
            offset+=count;
        }
    }

private:
    bool tryClaimPlacement() noexcept {
        if(placementClaim_.load(std::memory_order_relaxed))return false;
        bool available=false;
        if(!placementClaim_.compare_exchange_strong(available,true,std::memory_order_acquire,
                                                     std::memory_order_relaxed))return false;
        ownsPlacement_=true;
        return true;
    }
    void releasePlacement() noexcept {
        if(!ownsPlacement_)return;
        ownsPlacement_=false;
        placementClaim_.store(false,std::memory_order_release);
    }

    template<bool Inline = false>
    void renderBank(size_t index,size_t frames,bool externalArpClock,bool firstPhaseAdvanced,
                    bool deferPatchVolume,double arpMatrix) {
        auto& bank=*banks_[index];
        auto* effects=bank.hasSharedEffectModulation()?effectFrames_[index].data():nullptr;
        auto* gains=deferPatchVolume && index==0 ? postDistortionGains_.data() : nullptr;
        if constexpr(Inline) {
            if(bank.renderSettledIdleVoiceBank(buffers_[index].data(),frames,effects,
                                               externalArpClock,firstPhaseAdvanced,deferPatchVolume,gains))return;
        }
        bank.renderVoiceBank(buffers_[index].data(),frames,effects,externalArpClock,firstPhaseAdvanced,
                             deferPatchVolume,gains,arpMatrix);
    }
    bool preferInline(size_t frames,bool externalArpClock) const {
        constexpr size_t maxInlineFrames=32;
        if(frames>maxInlineFrames)return false;
        // Consolidate two banks only when one can take the idle path. Keep
        // moving controls, release tails and steal fades on their own bank.
        if(count_==2)return banks_[0]->canRenderSettledIdleVoiceBank(externalArpClock) ||
                            banks_[1]->canRenderSettledIdleVoiceBank(externalArpClock);
        if(count_!=maxBanks)return false;
        // Inline only when the coordinator can render all banks within its
        // own lane limit. Releasing notes still use their synthesis lanes.
        size_t active=0;
        for(size_t i=0;i<count_;++i) {
            active+=banks_[i]->activeSynthesisVoices();
            if(active>virion::Engine::synthesisVoiceBudget)return false;
        }
        return true;
    }

    void run(size_t bankIndex) {
        mpc::ScopedDenormalsOff denormalsOff;
        size_t seen=0;
        std::unique_lock<std::mutex> lock(mutex_);
        for(;;) {
            work_.wait(lock,[&]{return stop_ || (generation_!=seen && bankIndex<jobBanks_);});
            if(stop_)return;
            seen=generation_;
            const auto frames=frames_;
            const bool externalArpClock=jobExternalArpClock_,phaseAdvanced=jobPhaseAdvanced_;
            const bool deferPatchVolume=jobDeferPatchVolume_;
            const double arpMatrix=jobArpMatrix_;
            lock.unlock();
            renderBank(bankIndex,frames,externalArpClock,phaseAdvanced,deferPatchVolume,arpMatrix);
            lock.lock();
#ifdef VIRION_ADAPTER_TEST
            ++helperSpans_[bankIndex-1];
#endif
            if(--remaining_==0)done_.notify_one();
        }
    }

    struct Helper {
        std::unique_ptr<virion::Engine> engine;
        std::thread thread;
    };
    // Discovery may read sysfs. Pool construction is on the host dispatcher
    // before it starts the render coordinator, including for a later 1→4 edit.
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    const dsp_lab::rt::DedicatedCpuPlan<maxBanks> cpuPlan_=dsp_lab::rt::discoverDedicatedCpus<maxBanks>(maxBanks);
#endif
    inline static std::atomic<bool> placementClaim_{false};
    bool ownsPlacement_=false;
    std::atomic<size_t> prepared_{1};
    size_t count_=1;
    std::array<Helper,maxBanks-1> helpers_;
    std::array<virion::Engine*,maxBanks> banks_{};
    std::array<std::array<virion::Stereo,maxFrames>,maxBanks> buffers_{};
    std::array<std::array<virion::Engine::BankEffectFrame,maxFrames>,maxBanks> effectFrames_{};
    std::array<const virion::Engine::BankEffectFrame*,maxBanks> effectTracks_{};
    std::array<double,maxFrames> postDistortionGains_{};
    std::mutex mutex_;
    std::condition_variable work_,done_;
    size_t frames_=0,remaining_=0,generation_=0,jobBanks_=1;
    bool jobExternalArpClock_=false,jobPhaseAdvanced_=false,jobDeferPatchVolume_=false;
    double jobArpMatrix_=0.0;
    bool stop_=false;
#ifdef VIRION_ADAPTER_TEST
    size_t inlineSpans_=0;
    std::array<size_t,maxBanks-1> helperSpans_{};
#endif
};
