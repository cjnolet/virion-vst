#pragma once
#include "PresetLibrary.hpp"
#include <dsp_lab/rt_spsc_queue.hpp>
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
    struct View {
        std::array<int,rowBindings> rows{};
        int count=0,top=0;
        unsigned textRevision=0;
    };
    void prepare(const VirionPresetLibrary& library) {
        titles_.reserve(library.entries.size());
        for(const auto& entry:library.entries)titles_.push_back(VirionPresetLibrary::searchTitle(entry));
        order_=library.categories[0];
        std::stable_sort(order_.begin(),order_.end(),[&](int a,int b){return titles_[size_t(a)]<titles_[size_t(b)];});
        categoryMasks_.resize(library.entries.size());
        favorites_.resize(library.entries.size());
        for(unsigned category=1;category<library.categories.size();++category)
            for(const auto program:library.categories[category])categoryMasks_[size_t(program)]|=1u<<(category-1);
        matches_.reserve(library.entries.size());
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
    int step(int program,int delta) const {
        if(matches_.empty() || !delta)return -1;
        const auto found=std::find(matches_.begin(),matches_.end(),program);
        const int size=int(matches_.size());
        const int origin=found==matches_.end()?(delta>0?-1:0):int(found-matches_.begin());
        const int target=(origin+delta%size)%size;
        return matches_[size_t(target<0?target+size:target)];
    }
    std::optional<View> update(uint32_t categories,float scroll,bool force=false,bool reset=false,bool favoritesOnly=false) {
        bool edited=reset && !query_.empty();
        if(reset)query_.clear();
        while(const auto* command=commands_.tryPeek()) {
            const auto value=*command;commands_.consume();
            if(reset)continue;
            if(value==127) {edited=edited || !query_.empty();query_.clear();}
            else if(value==8) {if(!query_.empty()){query_.pop_back();edited=true;}}
            else if(query_.size()<maxText){query_+=char(value);edited=true;}
        }
        categories&=0xffffffu;
        const bool categoryChanged=categories!=categories_ || favoritesOnly!=favoritesOnly_;
        const bool favoritesChanged=std::exchange(favoritesDirty_,false) && favoritesOnly;
        if(edited) {
            std::lock_guard<std::mutex> guard(textMutex_);
            displayText_=query_;
            // Send a visible-sized value change so the MPC refreshes the
            // string even when it ignores tiny changes to the numeric value.
            textRevision_=(textRevision_+648055u)%1048576u;
        }
        if(edited || categoryChanged || favoritesChanged) {
            auto needle=query_;
            for(auto& ch:needle)if(ch>='A' && ch<='Z')ch=char(ch-'A'+'a');
            matches_.clear();
            // List order uses the title alone; the MPC host catalogue retains
            // its category-prefixed names and original program identities.
            for(const auto program:order_)
                if((!favoritesOnly || isFavorite(program)) &&
                        (!categories || (categoryMasks_[size_t(program)]&categories)) &&
                        titles_[size_t(program)].find(needle)!=std::string::npos)matches_.push_back(program);
            categories_=categories;
            favoritesOnly_=favoritesOnly;
        }
        scroll=std::isfinite(scroll)?std::clamp(scroll,0.f,1.f):0.f;
        if(!force && initialized_ && !edited && !categoryChanged && !favoritesChanged && scroll==scroll_)return {};
        initialized_=true;scroll_=scroll;
        View view;view.count=int(matches_.size());view.textRevision=textRevision_;
        const auto maximum=matches_.size()>visibleRows?matches_.size()-visibleRows:0;
        view.top=int(std::lround(scroll*float(maximum)));
        for(size_t row=0;row<view.rows.size();++row) {
            const auto offset=size_t(view.top)+row;
            if(offset<matches_.size())view.rows[row]=matches_[offset]+1;
        }
        return view;
    }
private:
    dsp_lab::rt::SpscQueue<unsigned,256> commands_;
    std::vector<std::string> titles_;
    std::vector<uint32_t> categoryMasks_;
    std::vector<bool> favorites_;
    std::vector<int> order_,matches_;
    std::string query_;
    mutable std::mutex textMutex_;
    std::string displayText_;
    uint32_t categories_=0xffffffffu;
    unsigned textRevision_=0;
    float scroll_=-1;
    bool initialized_=false,favoritesOnly_=false,favoritesDirty_=false;
};
