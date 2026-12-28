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

    explicit VirionVoiceWorkers(virion::Engine& primary,double hostRate=48000.,double sourceRate=48000.) {
        // Dispatch geometry is in host frames; banks render at the source
        // rate. In particular, 32 frames at 44.1 kHz need 35 at 48 kHz.
        if(std::isfinite(hostRate) && std::isfinite(sourceRate) && hostRate>0 && sourceRate>0)
            maxInlineFrames_=size_t(std::clamp(std::ceil(32.*sourceRate/hostRate),1.,double(maxFrames)));
        banks_[0]=&primary;
        for(size_t i=0;i<maxBanks;++i)effectTracks_[i]=effectFrames_[i].data();
    }
    // Provisioning runs on a control thread. A helper cannot contribute to
    // a job until its engine and thread have both been published.
    void addBank(std::unique_ptr<virion::Engine> engine) {
        const auto i=preparedCount();
        auto& helper=helpers_[i-1];
        size_t firstGeneration;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            helper.retire=false;
            firstGeneration=generation_;
        }
        helper.engine=std::move(engine);
        helper.thread=std::thread([this,i,firstGeneration]{run(i,firstGeneration);});
        banks_[i]=helper.engine.get();
        prepared_.store(i+1,std::memory_order_release);
    }
    // The provisioning thread holds configurationMutex_ and only removes
    // an inactive tail whose affinity leases have already been released.
    void retireBanks(size_t requested) {
        const auto retained=std::max({requested,count_,protectedBanks_.load(std::memory_order_acquire)});
        while(preparedCount()>retained) {
            const auto i=preparedCount()-1;
            auto& helper=helpers_[i-1];
            {
                std::lock_guard<std::mutex> lock(mutex_);
                helper.retire=true;
            }
            work_.notify_all();
            helper.thread.join();
            helper.engine.reset();
            banks_[i]=nullptr;
            prepared_.store(i,std::memory_order_release);
        }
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
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        for(auto& cpu:claimedCpus_)releaseCpu(cpu);
#endif
    }

    auto configureBanks() {return std::unique_lock<std::mutex>(configurationMutex_);}
    auto tryConfigureBanks() {return std::unique_lock<std::mutex>(configurationMutex_,std::try_to_lock);}
    size_t count() const {return count_;}
    size_t preparedCount() const {return prepared_.load(std::memory_order_acquire);}
    void setCount(size_t count) {count_=count;}
    virion::Engine& bank(size_t i) {return *banks_[i];}

    // Owned by the coordinator thread, with all helper handles kept alive
    // by the pool. No affinity calls run on the host's callback thread.
    class Placement {
    public:
        explicit Placement(VirionVoiceWorkers& pool) noexcept : pool_(pool) {}
        ~Placement() {restoreFrom(0);}

        void update(size_t banks) noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
            if(banks!=requested_) {
                requested_=banks;
                waiting_=failed_=false;
                if(pinned_>banks)pinned_=banks;
                if(!restoreFrom(pinned_))failed_=true;
            }
            if(pinned_==banks || failed_)return;
            const auto revision=releasedCpuRevision_.load(std::memory_order_acquire);
            if(waiting_ && revision==waitingRevision_)return;

            std::array<dsp_lab::rt::ThreadCpuMask,maxBanks> allowed{};
            for(size_t i=pinned_;i<banks;++i)
                allowed[i]=dsp_lab::rt::captureThreadCpuMask(thread(i));
            const auto result=reserve(pinned_,banks,allowed);
            if(result!=Reservation::claimed) {
                // Leave the whole pool on its inherited masks until there
                // are enough separate CPUs, rather than placing only part.
                failed_=!restoreFrom(0);
                pinned_=0;
                waiting_=result==Reservation::unavailable;
                waitingRevision_=revision;
                return;
            }
            pool_.protectedBanks_.store(banks,std::memory_order_release);
            for(size_t i=banks;i-->pinned_;) {
                if(!affinity_[i].pin(pool_.claimedCpus_[i],thread(i))) {
                    failed_=true;
                    restoreFrom(0);
                    pinned_=0;
                    return;
                }
            }
            pinned_=banks;
#else
            (void)pool_;
            (void)banks;
#endif
        }

    private:
        bool restoreFrom(size_t first) noexcept {
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
            bool restored=true;
            for(size_t i=first;i<maxBanks;++i) {
                if(affinity_[i].restore())releaseCpu(pool_.claimedCpus_[i]);
                else restored=false;
            }
            size_t protectedBanks=maxBanks;
            while(protectedBanks && pool_.claimedCpus_[protectedBanks-1]<0)--protectedBanks;
            pool_.protectedBanks_.store(protectedBanks,std::memory_order_release);
            return restored;
#else
            (void)first;
            return true;
#endif
        }
        VirionVoiceWorkers& pool_;
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
        using CpuMask=dsp_lab::rt::ThreadCpuMask;
        enum class Reservation {claimed,busy,unavailable};
        pthread_t thread(size_t bank) {
            return bank ? pool_.helpers_[bank-1].thread.native_handle() : ::pthread_self();
        }
        // Prefer a free CPU first so existing placements stay stable. If
        // masks differ, move a tentative assignment when it unlocks a fit.
        bool assignCpu(size_t bank,const std::array<CpuMask,maxBanks>& allowed,
                       std::array<int,maxBanks>& selected,std::array<bool,maxBanks>& visited) {
            if(visited[bank])return false;
            visited[bank]=true;
            const auto isFree=[&](int cpu) {
                return allowed[bank].contains(cpu) && !cpuClaims_[size_t(cpu)].load(std::memory_order_acquire) &&
                    std::find(selected.begin(),selected.end(),cpu)==selected.end();
            };
            for(size_t i=0;i<pool_.preferredCpus_.count();++i) {
                const auto cpu=pool_.preferredCpus_.cpu(i);
                if(isFree(cpu)) {selected[bank]=cpu;return true;}
            }
            for(int cpu=0;cpu<CPU_SETSIZE;++cpu) {
                if(isFree(cpu)) {selected[bank]=cpu;return true;}
            }
            for(size_t other=0;other<maxBanks;++other) {
                const auto cpu=selected[other];
                if(allowed[bank].contains(cpu) && assignCpu(other,allowed,selected,visited)) {
                    selected[bank]=cpu;
                    return true;
                }
            }
            return false;
        }
        Reservation reserve(size_t first,size_t last,const std::array<CpuMask,maxBanks>& allowed) {
            std::unique_lock<std::mutex> lock(cpuClaimsMutex_,std::try_to_lock);
            if(!lock)return Reservation::busy;
            std::array<int,maxBanks> selected{};
            selected.fill(-1);
            // Each marked CPU belongs to one Virion render worker. The
            // mutex covers reservation only, never the affinity calls.
            for(size_t bank=first;bank<last;++bank) {
                std::array<bool,maxBanks> visited{};
                if(!assignCpu(bank,allowed,selected,visited))return Reservation::unavailable;
            }
            for(size_t bank=first;bank<last;++bank) {
                pool_.claimedCpus_[bank]=selected[bank];
                cpuClaims_[size_t(selected[bank])].store(true,std::memory_order_relaxed);
            }
            return Reservation::claimed;
        }
        std::array<dsp_lab::rt::ScopedThreadCpuAffinity,maxBanks> affinity_{};
        size_t requested_=0,pinned_=0;
        uint32_t waitingRevision_=0;
        bool waiting_=false,failed_=false;
#endif
    };
#ifdef VIRION_ADAPTER_TEST
    size_t inlineSpansForTest() const {return inlineSpans_;}
    std::array<size_t,maxBanks-1> helperSpansForTest() const {return helperSpans_;}
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    bool helperAffinityForTest(size_t bank,cpu_set_t& mask) {
        auto configuration=configureBanks();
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
                banks_[0]->hasSharedModulation()?effectTracks_.data():nullptr,count_,
                deferPatchVolume ? postDistortionGains_.data() : nullptr);
            offset+=count;
        }
    }

private:
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    static void releaseCpu(int& cpu) noexcept {
        if(cpu<0)return;
        cpuClaims_[size_t(cpu)].store(false,std::memory_order_release);
        cpu=-1;
        releasedCpuRevision_.fetch_add(1,std::memory_order_release);
    }
    static dsp_lab::rt::DedicatedCpuPlan<maxBanks> preferredCpuPlan(const dsp_lab::rt::ThreadCpuMask& allowed) noexcept {
        for(size_t count=std::min(maxBanks,allowed.count());count>0;--count) {
            const auto plan=dsp_lab::rt::discoverDedicatedCpus<maxBanks>(count,allowed);
            if(plan.count())return plan;
        }
        return dsp_lab::rt::DedicatedCpuPlan<maxBanks>{};
    }
#endif

    template<bool Inline = false>
    void renderBank(size_t index,size_t frames,bool externalArpClock,bool firstPhaseAdvanced,
                    bool deferPatchVolume,double arpMatrix) {
        auto& bank=*banks_[index];
        auto* effects=bank.hasSharedModulation()?effectFrames_[index].data():nullptr;
        auto* gains=deferPatchVolume && index==0 ? postDistortionGains_.data() : nullptr;
        if constexpr(Inline) {
            if(bank.renderSettledIdleVoiceBank(buffers_[index].data(),frames,effects,
                                               externalArpClock,firstPhaseAdvanced,deferPatchVolume,gains))return;
        }
        bank.renderVoiceBank(buffers_[index].data(),frames,effects,externalArpClock,firstPhaseAdvanced,
                             deferPatchVolume,gains,arpMatrix);
    }
    bool preferInline(size_t frames,bool externalArpClock) const {
        if(frames>maxInlineFrames_)return false;
        // Consolidate two banks only when one can take the idle path. Keep
        // moving controls, release tails and steal fades on their own bank.
        if(count_==2)return banks_[0]->canRenderSettledIdleVoiceBank(externalArpClock) ||
                            banks_[1]->canRenderSettledIdleVoiceBank(externalArpClock);
        if(count_!=maxBanks)return false;
        // Consolidation must fit one bank's current note budget as well as
        // its lane cap. Complex sources can exhaust that budget earlier.
        const auto noteLimit=banks_[0]->polyphonicNoteLimit();
        size_t active=0,notes=0;
        for(size_t i=0;i<count_;++i) {
            const auto occupied=banks_[i]->activePolyphonicNotes();
            notes+=occupied;
            active+=occupied*banks_[i]->unisonVoicesPerNote();
            if(active>virion::Engine::synthesisVoiceBudget || notes>noteLimit)return false;
        }
        return true;
    }

    void run(size_t bankIndex,size_t seen) {
        mpc::ScopedDenormalsOff denormalsOff;
        const auto& helper=helpers_[bankIndex-1];
        std::unique_lock<std::mutex> lock(mutex_);
        for(;;) {
            work_.wait(lock,[&]{return stop_ || helper.retire || (generation_!=seen && bankIndex<jobBanks_);});
            if(stop_ || helper.retire)return;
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
        bool retire=false;
    };
    // Discovery may read sysfs. Pool construction is on the host dispatcher
    // before it starts the render coordinator, including for a later 1→4 edit.
#if defined(__linux__) && defined(__aarch64__) && defined(_GNU_SOURCE)
    const dsp_lab::rt::DedicatedCpuPlan<maxBanks> preferredCpus_=preferredCpuPlan(dsp_lab::rt::captureThreadCpuMask());
    std::array<int,maxBanks> claimedCpus_=[]{std::array<int,maxBanks> cpus{};cpus.fill(-1);return cpus;}();
    inline static std::mutex cpuClaimsMutex_;
    inline static std::array<std::atomic<bool>,CPU_SETSIZE> cpuClaims_{};
    inline static std::atomic<uint32_t> releasedCpuRevision_{0};
#endif
    std::mutex configurationMutex_;
    std::atomic<size_t> protectedBanks_{0};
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
    size_t frames_=0,remaining_=0,generation_=0,jobBanks_=1,maxInlineFrames_=32;
    bool jobExternalArpClock_=false,jobPhaseAdvanced_=false,jobDeferPatchVolume_=false;
    double jobArpMatrix_=0.0;
    bool stop_=false;
#ifdef VIRION_ADAPTER_TEST
    size_t inlineSpans_=0;
    std::array<size_t,maxBanks-1> helperSpans_{};
#endif
};
