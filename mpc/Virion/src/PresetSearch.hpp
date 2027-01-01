#pragma once
#include "PresetLibrary.hpp"
#include <dsp_lab/rt_spsc_queue.hpp>
#include <cstdint>
#include <mutex>
#include <optional>
#include <cmath>
#include <set>
#include <utility>

// Virion browser semantics. The display worker owns all matching and steps
// through the same order it presents in the preset list.
class VirionPresetSearch {
public:
    static constexpr size_t visibleRows=7, rowBindings=21, maxText=48;
    static constexpr int previousPreset=1, nextPreset=2, toggleFavorite=3;
    static constexpr int favoritesCategoryCommand=26;
    static constexpr unsigned firstCustomCategory=23, customCategoryCount=24;
    static constexpr uint32_t categorySelectionMask=(1u<<24)-1;
    struct View {
        std::array<int,rowBindings> rows{};
        int count=0,top=0;
        unsigned textRevision=0;
    };
    void prepare(const VirionPresetLibrary& library) {
        titles_.clear();
        titles_.reserve(library.entries.size());
        for(const auto& entry:library.entries)titles_.push_back(VirionPresetLibrary::searchTitle(entry));
        order_=library.categories[0];
        std::stable_sort(order_.begin(),order_.end(),[&](int a,int b){
            if(library.entries[size_t(a)].init!=library.entries[size_t(b)].init)return library.entries[size_t(a)].init;
            return titles_[size_t(a)]<titles_[size_t(b)];
        });
        categoryMasks_.assign(library.entries.size(),0);
        favorites_.assign(library.entries.size(),false);
        for(unsigned category=1;category<library.categories.size();++category)
            for(const auto program:library.categories[category])categoryMasks_[size_t(program)]|=uint64_t{1}<<(category-1);
        matches_.reserve(library.entries.size());
        categoryMembershipDirty_=true;
    }
    // Reindex category assignments on the display worker. The original
    // catalogue and its program numbers remain immutable for the audio path.
    template<class Lookup> bool replaceCategories(const VirionPresetLibrary& library,Lookup&& lookup) {
        bool changed=false;
        for(size_t program=0;program<categoryMasks_.size();++program) {
            const auto& entry=library.entries[program];
            uint64_t mask=entry.user?1:0;
            bool classified=false;
            for(const unsigned code:lookup(entry)) {
                if(code==0 || code>=firstCustomCategory+customCategoryCount)continue;
                mask|=uint64_t{1}<<(code+1);
                classified=true;
            }
            if(!classified)mask|=uint64_t{1}<<1;
            if(categoryMasks_[program]!=mask) {
                categoryMasks_[program]=mask;
                changed=true;
            }
        }
        categoryMembershipDirty_|=changed;
        return changed;
    }
    // UI command only: ASCII 32..126, Backspace=8, Clear=127. Commands are
    // not automated or replayed from chunks. A bounded queue never blocks.
    bool type(unsigned command) noexcept {
        if(command!=8 && (command<32 || command>127))return false;
        auto* slot=commands_.tryReserve();
        if(!slot)return false;
        *slot=command;commands_.publish();return true;
    }
    std::string text() const {
        std::lock_guard<std::mutex> guard(textMutex_);
        return displayText_;
    }
    bool replaceFavorites(const VirionPresetLibrary& library,const std::set<std::string>& keys) {
        bool changed=false;
        for(size_t program=0;program<favorites_.size();++program) {
            const bool favorite=keys.count(library.entries[program].favoriteKey)!=0;
            if(favorites_[program]!=favorite) {
                favorites_[program]=favorite;
                changed=true;
            }
        }
        favoritesDirty_|=changed;
        return changed;
    }
    bool isFavorite(int program) const noexcept {
        return program>=0 && size_t(program)<favorites_.size() && favorites_[size_t(program)];
    }
    bool includesTitle(int program) const noexcept {
        return program>=0 && size_t(program)<titles_.size() &&
            titles_[size_t(program)].find(needle_)!=std::string::npos;
    }
    bool includesCategory(int program) const noexcept {
        return program>=0 && size_t(program)<categoryMasks_.size() &&
            ((!categories_ && !favoritesSelected_) || (categoryMasks_[size_t(program)]&categories_) ||
             (favoritesSelected_ && isFavorite(program)));
    }
    int positionOf(int program) const noexcept {
        const auto found=std::find(matches_.begin(),matches_.end(),program);
        return found==matches_.end()?-1:int(found-matches_.begin());
    }
    int programAt(int position) const noexcept {
        return position>=0 && size_t(position)<matches_.size()?matches_[size_t(position)]:-1;
    }
    int lastTop() const noexcept {
        return std::max(0,int(matches_.size())-int(visibleRows));
    }
    View viewport(int top) const noexcept {
        View view;
        view.count=int(matches_.size());
        view.textRevision=textRevision_;
        view.top=std::clamp(top,0,lastTop());
        for(size_t row=0;row<view.rows.size();++row)
            view.rows[row]=programAt(view.top+int(row))+1;
        return view;
    }
    int step(int program,int delta) const {
        if(matches_.empty() || !delta)return -1;
        const auto found=std::find(matches_.begin(),matches_.end(),program);
        const int size=int(matches_.size());
        const int origin=found==matches_.end()?(delta>0?-1:0):int(found-matches_.begin());
        const int target=(origin+delta%size)%size;
        return matches_[size_t(target<0?target+size:target)];
    }
    std::optional<View> update(uint32_t categories,float scroll,bool force=false,bool reset=false,
                               bool favoritesSelected=false,uint32_t customCategories=0) {
        bool edited=reset && !query_.empty();
        if(reset)query_.clear();
        while(const auto* command=commands_.tryPeek()) {
            const auto value=*command;commands_.consume();
            if(reset)continue;
            if(value==127) {edited=edited || !query_.empty();query_.clear();}
            else if(value==8) {if(!query_.empty()){query_.pop_back();edited=true;}}
            else if(query_.size()<maxText){query_+=char(value);edited=true;}
        }
        // The first 24 bits retain the existing project's category encoding.
        // Custom slots occupy a separate 24-bit selection in the editor.
        const uint64_t selected=(categories&categorySelectionMask) |
            (uint64_t(customCategories&categorySelectionMask)<<24);
        const bool membershipChanged=std::exchange(categoryMembershipDirty_,false);
        const bool categoryChanged=selected!=categories_ || favoritesSelected!=favoritesSelected_ || membershipChanged;
        const bool favoritesChanged=std::exchange(favoritesDirty_,false) && favoritesSelected;
        if(edited) {
            needle_=query_;
            for(auto& ch:needle_)if(ch>='A' && ch<='Z')ch=char(ch-'A'+'a');
            std::lock_guard<std::mutex> guard(textMutex_);
            displayText_=query_;
            // Send a visible-sized value change so the MPC refreshes the
            // string even when it ignores tiny changes to the numeric value.
            textRevision_=(textRevision_+648055u)%1048576u;
        }
        if(edited || categoryChanged || favoritesChanged) {
            categories_=selected;
            favoritesSelected_=favoritesSelected;
            matches_.clear();
            // After Init, sort by title. The MPC host catalogue groups the
            // other presets by their category-prefixed names.
            for(const auto program:order_)
                if(includesCategory(program) && includesTitle(program))matches_.push_back(program);
        }
        scroll=std::isfinite(scroll)?std::clamp(scroll,0.f,1.f):0.f;
        if(!force && initialized_ && !edited && !categoryChanged && !favoritesChanged && scroll==scroll_)return {};
        initialized_=true;scroll_=scroll;
        return viewport(int(std::lround(scroll*float(lastTop()))));
    }
private:
    dsp_lab::rt::SpscQueue<unsigned,256> commands_;
    std::vector<std::string> titles_;
    std::vector<uint64_t> categoryMasks_;
    std::vector<bool> favorites_;
    std::vector<int> order_,matches_;
    std::string query_,needle_;
    mutable std::mutex textMutex_;
    std::string displayText_;
    uint64_t categories_=0;
    unsigned textRevision_=0;
    float scroll_=-1;
    bool initialized_=false,favoritesSelected_=false,favoritesDirty_=false,categoryMembershipDirty_=false;
};
