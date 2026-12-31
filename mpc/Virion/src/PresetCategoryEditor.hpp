#pragma once

#include "PresetCategories.hpp"
#include <dsp_lab/rt_spsc_queue.hpp>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <vector>

// Device catalogue changes are performed on Virion's display worker. The
// host's setter only posts a key and captures the active preset identity.
class VirionPresetCategoryEditor {
public:
    using Store = VirionPresetCategories;
    static constexpr size_t rowCount = 7;
    enum Mode { closed, first, second, manage, add, confirm, filter };
    enum Key {
        openFirst=1, openSecond=2, openManage=3, previous=4, next=5, openAdd=6,
        backspace=8, save=13, firstRow=16, deleteCategory=24, openFilter=25, cancel=27,
        clear=127, moveCursor, scrollTo, confirmSelection
    };
    struct Display {
        Mode mode=closed;
        std::array<std::string,2> slots;
        std::array<std::string,rowCount> rows;
        std::string draft,status;
        unsigned generation=0;
        size_t cursor=0,selectionRow=0,count=0;
        float scroll=0;
    };

    bool post(int key,int program,float value,unsigned rowGeneration) noexcept {
        if(producer_.test_and_set(std::memory_order_acquire))return false;
        auto* event=commands_.tryReserve();
        if(event) {
            *event={key,program,value,epoch_.load(std::memory_order_acquire),rowGeneration};
            commands_.publish();
        }
        producer_.clear(std::memory_order_release);
        return event!=nullptr;
    }
    void close() noexcept {epoch_.fetch_add(1,std::memory_order_release);}
    void clearFilter() noexcept {customFilter_.store(0,std::memory_order_release);}
    void toggleFilter(unsigned code) noexcept {customFilter_.fetch_xor(filterBit(code),std::memory_order_acq_rel);}
    uint32_t customFilter() const noexcept {return customFilter_.load(std::memory_order_acquire);}
    Mode mode() const noexcept {return visibleMode_.load(std::memory_order_acquire);}
    unsigned rowGeneration() const noexcept {return rowGeneration_.load(std::memory_order_acquire);}

    bool poll(Store& store,const VirionPresetLibrary& library,int program,Display& out) {
        const auto epoch=epoch_.load(std::memory_order_acquire);
        bool changed=program!=program_ || epoch!=lastEpoch_;
        if(changed){reset();rowGeneration_.fetch_add(1,std::memory_order_release);}
        program_=program;lastEpoch_=epoch;
        if(updateMetadata(store)) {
            changed=true;
            rowGeneration_.fetch_add(1,std::memory_order_release);
            rebuildList();
        }
        if(mode_==filter && filterBefore_!=customFilter())changed=true;
        while(const auto* pending=commands_.tryPeek()) {
            const auto event=*pending;commands_.consume();
            if(event.epoch!=epoch_.load(std::memory_order_acquire) || event.program!=program_)continue;
            const bool row=event.key>=firstRow && event.key<firstRow+int(rowCount);
            if(row && event.rows!=rowGeneration())continue;
            const auto previousMode=mode_;
            const auto previousTop=top_;
            handle(event.key,event.value,store,library);
            changed=true;
            const bool updated=updateMetadata(store);
            if(updated || mode_!=previousMode)rebuildList();
            if(updated || mode_!=previousMode || top_!=previousTop)
                rowGeneration_.fetch_add(1,std::memory_order_release);
        }
        filterBefore_=customFilter();
        if(!changed)return false;
        out.mode=mode_;
        out.rows={};
        out.draft=draft_;out.status=status_;
        out.generation=rowGeneration();
        out.count=entries_.size();
        out.cursor=out.selectionRow=0;
        const auto position=selectionPosition();
        if(position<out.count) {
            out.cursor=position;
            if(position>=top_ && position-top_<rowCount)out.selectionRow=position-top_+1;
        }
        const auto maximum=maxTop();
        out.scroll=maximum?float(top_)/float(maximum):0.f;
        if(listMode(mode_)) {
            if(entries_.empty() && out.status.empty())out.status=mode_==filter?"No custom categories":"No categories";
            for(size_t row=0;row<rowCount && top_+row<entries_.size();++row) {
                const unsigned code=entries_[top_+row];
                if(mode_==filter && (filterBefore_&filterBit(code)))out.rows[row]="* ";
                out.rows[row]+=choiceName(code);
            }
        }
        const auto* preset=entry(library,program_);
        const auto slots=preset?metadata_.effective(preset->favoriteKey,preset->categories):Store::Slots{};
        for(size_t slot=0;slot<slots.size();++slot)out.slots[slot]=choiceName(slots[slot]);
        visibleMode_.store(mode_,std::memory_order_release);
        return true;
    }

    const Store::Snapshot& metadata() const noexcept {return metadata_;}  // Display worker only.
    std::string categoryName(unsigned code) const {
        const std::lock_guard<std::mutex> lock(metadataMutex_);
        return code<=Store::maxCode?metadata_.names[code]:std::string{};
    }
    std::vector<std::string> filterNames(uint32_t mask) const {
        const std::lock_guard<std::mutex> lock(metadataMutex_);
        std::vector<std::string> names;
        for(unsigned code=Store::firstCustom;code<=Store::maxCode;++code)
            if((mask&filterBit(code)) && !metadata_.names[code].empty())names.push_back(metadata_.names[code]);
        return names;
    }
    std::string categoryText(const VirionPresetEntry& preset) const {
        const std::lock_guard<std::mutex> lock(metadataMutex_);
        const auto slots=metadata_.effective(preset.favoriteKey,preset.categories);
        if(!slots[0] || !slots[1])return slots[0]||slots[1]?metadata_.names[slots[0]?slots[0]:slots[1]]:std::string{};
        auto left=metadata_.names[slots[0]],right=metadata_.names[slots[1]];
        if(left.size()+right.size()>28) {
            const auto shorten=[](std::string& name,size_t limit) {
                if(name.size()<=limit)return;
                size_t cut=limit-3;
                while(cut && (static_cast<unsigned char>(name[cut])&0xc0)==0x80)--cut;
                name.resize(cut);
                name+="...";
            };
            shorten(left,28-std::min<size_t>(right.size(),14));
            shorten(right,28-left.size());
        }
        return left+" / "+right;
    }

private:
    struct Event {int key=0,program=-1;float value=0;uint64_t epoch=0;unsigned rows=0;};
    static const VirionPresetEntry* entry(const VirionPresetLibrary& library,int program) {
        return program>=0 && size_t(program)<library.entries.size()?&library.entries[size_t(program)]:nullptr;
    }
    static uint32_t filterBit(unsigned code) {
        return code>=Store::firstCustom && code<=Store::maxCode?uint32_t(1)<<(code-Store::firstCustom):0;
    }
    bool updateMetadata(Store& store) {
        if(loaded_ && metadata_.revision==store.revision())return false;
        auto next=store.snapshot();
        uint32_t available=0;
        for(unsigned code=Store::firstCustom;code<=Store::maxCode;++code)
            if(!next.names[code].empty() && (!loaded_ || metadata_.names[code]==next.names[code]))
                available|=filterBit(code);
        customFilter_.fetch_and(available,std::memory_order_acq_rel);
        const std::lock_guard<std::mutex> lock(metadataMutex_);
        metadata_=std::move(next);
        loaded_=true;
        return true;
    }
    std::string choiceName(unsigned code) const {return code?metadata_.names[code]:"Uncategorized";}
    static bool listMode(Mode mode) noexcept {return (mode>=first && mode<=manage) || mode==filter;}
    size_t maxTop() const noexcept {return entries_.size()>rowCount?entries_.size()-rowCount:0;}
    size_t selectionPosition() const {
        return size_t(std::find(entries_.begin(),entries_.end(),unsigned(selection_))-entries_.begin());
    }
    void selectPosition(size_t position) {
        if(position>=entries_.size())return;
        selection_=int(entries_[position]);
        if(position<top_)top_=position;
        else if(position>=top_+rowCount)top_=position-rowCount+1;
    }
    void scrollToTop(size_t requested) {
        const auto top=std::min(requested,maxTop());
        if(entries_.empty() || top==top_)return;
        top_=top;
        selectPosition(std::clamp(selectionPosition(),top_,std::min(top_+rowCount,entries_.size())-1));
        tapped_=-1;
    }
    void reset() {
        mode_=returnMode_=closed;top_=0;candidate_=0;selection_=tapped_=-1;
        draft_.clear();status_.clear();expectedName_.clear();
        entries_.clear();
    }
    void rebuildList() {
        entries_.clear();
        if(!listMode(mode_))return;
        if(mode_==first || mode_==second)entries_.push_back(0);
        const auto firstCode=mode_==filter?Store::firstCustom:1u;
        for(unsigned code=firstCode;code<=Store::maxCode;++code)
            if(!metadata_.names[code].empty())entries_.push_back(code);
        std::sort(entries_.begin()+(mode_==first || mode_==second?1:0),entries_.end(),[this](unsigned a,unsigned b) {
            const auto ordering=[](std::string_view one,std::string_view two) {
                return std::lexicographical_compare(one.begin(),one.end(),two.begin(),two.end(),[](char left,char right) {
                    const auto fold=[](char ch){return ch>='A' && ch<='Z'?char(ch-'A'+'a'):ch;};
                    return fold(left)<fold(right);
                });
            };
            return ordering(metadata_.names[a],metadata_.names[b]);
        });
        top_=std::min(top_,maxTop());
        const auto position=selectionPosition();
        selectPosition(position<entries_.size()?position:top_);
        tapped_=-1;
    }
    static std::string_view message(Store::Result result) {
        switch(result) {
            case Store::Result::ok:return "";
            case Store::Result::duplicate:return "Category already exists";
            case Store::Result::full:return "Category library is full";
            case Store::Result::inUse:return "Category is in use";
            case Store::Result::ioError:return "Could not save categories";
            case Store::Result::invalid:return "Invalid category or name";
        }
        return "Category edit failed";
    }
    void handle(int key,float value,Store& store,const VirionPresetLibrary& library) {
        if(key==openFirst || key==openSecond || key==openManage || key==openFilter) {
            reset();
            mode_=key==openFilter?filter:Mode(key);
            if(mode_==first || mode_==second)
                if(const auto* preset=entry(library,program_))
                    selection_=int(metadata_.effective(preset->favoriteKey,preset->categories)[size_t(mode_-first)]);
            return;
        }
        if(mode_==closed)return;
        status_.clear();
        if(key==cancel) {
            if(mode_==add || mode_==confirm) {
                mode_=mode_==add?returnMode_:manage;
                draft_.clear();expectedName_.clear();
            } else reset();
            return;
        }
        if(mode_==add) {
            if(key==save) {
                unsigned added=0;
                status_=message(store.add(draft_,&added));
                if(status_.empty()){mode_=returnMode_;selection_=int(added);draft_.clear();}
            } else if(key==clear)draft_.clear();
            else if(key==backspace && !draft_.empty())draft_.pop_back();
            else if(key>=32 && key<clear && draft_.size()<Store::maxNameBytes)draft_+=char(key);
            return;
        }
        if(mode_==confirm) {
            if(key==deleteCategory) {
                status_=message(store.remove(candidate_,library,expectedName_));
                mode_=manage;expectedName_.clear();
            } else status_=expectedName_;
            return;
        }
        if(key==openAdd && mode_!=filter){returnMode_=mode_;mode_=add;draft_.clear();return;}
        if(key==previous){scrollToTop(top_>rowCount?top_-rowCount:0);return;}
        if(key==next){scrollToTop(top_+rowCount);return;}
        if(key==scrollTo){scrollToTop(size_t(std::lround(std::clamp(value,0.f,1.f)*maxTop())));return;}
        if(entries_.empty())return;
        if(key==moveCursor) {
            const auto position=size_t(std::clamp<long>(std::lround(value),0,long(entries_.size()-1)));
            if(position!=selectionPosition()){selectPosition(position);tapped_=-1;}
            return;
        }
        if(key>=firstRow && key<firstRow+int(rowCount)) {
            const auto position=top_+size_t(key-firstRow);
            if(position>=entries_.size())return;
            const auto code=entries_[position];
            if(mode_==filter){toggleFilter(code);return;}
            selection_=int(code);
            if(tapped_!=selection_){tapped_=selection_;return;}
        } else if(key!=confirmSelection)return;
        if(selection_<0)return;
        const auto code=unsigned(selection_);
        tapped_=-1;
        if(mode_==manage) {
            if(metadata_.inUse(code,library)) {
                status_=message(Store::Result::inUse);
            } else {
                candidate_=code;expectedName_=choiceName(code);
                mode_=confirm;status_=expectedName_;
            }
            return;
        }
        const auto* preset=entry(library,program_);
        if(!preset){status_="No preset selected";return;}
        status_=message(store.assign(preset->favoriteKey,preset->categories,size_t(mode_-first),code,
                                     code?std::optional<std::string_view>(metadata_.names[code]):std::nullopt));
        if(status_.empty())reset();
    }

    dsp_lab::rt::SpscQueue<Event,64> commands_;
    std::atomic_flag producer_=ATOMIC_FLAG_INIT;
    std::atomic<uint64_t> epoch_{0};
    std::atomic<uint32_t> customFilter_{0};
    std::atomic<unsigned> rowGeneration_{0};
    std::atomic<Mode> visibleMode_{closed};
    mutable std::mutex metadataMutex_;
    Store::Snapshot metadata_;
    bool loaded_=false;
    uint64_t lastEpoch_=0;
    uint32_t filterBefore_=0;
    int program_=-1;
    Mode mode_=closed,returnMode_=closed;
    size_t top_=0;
    int selection_=-1,tapped_=-1;
    unsigned candidate_=0;
    std::vector<unsigned> entries_;
    std::string draft_,status_,expectedName_;
};
