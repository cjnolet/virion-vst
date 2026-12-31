#pragma once

#include "../../../include/virion/virus_performance.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <string_view>

namespace virion_soft_destination_picker {
inline constexpr size_t destinationCount=virion::virus_performance_detail::softKnobDestinations.size();

constexpr char fold(char c) noexcept {
    return c>='A' && c<='Z'?char(c+('a'-'A')):c;
}

constexpr bool precedes(std::string_view left,std::string_view right) noexcept {
    const size_t common=std::min(left.size(),right.size());
    for(size_t i=0;i<common;++i) {
        if(fold(left[i])!=fold(right[i]))return fold(left[i])<fold(right[i]);
    }
    return left.size()<right.size();
}

constexpr auto sortedDestinations() noexcept {
    std::array<unsigned,destinationCount> codes{};
    for(size_t i=0;i<codes.size();++i)codes[i]=unsigned(i);
    // Keep Off at the head. Sorting the codes keeps the TI assignment
    // independent of the displayed row.
    for(size_t i=2;i<codes.size();++i) {
        const unsigned code=codes[i];
        size_t j=i;
        while(j>1 && precedes(virion::virusSoftKnobDestinationLabel(code),
                              virion::virusSoftKnobDestinationLabel(codes[j-1]))) {
            codes[j]=codes[j-1];
            --j;
        }
        codes[j]=code;
    }
    return codes;
}

inline constexpr auto order=sortedDestinations();
}

// Fixed-size editor state. The MPC adapter serializes its writers with the
// same command gate as the existing assignment controls.
class VirionSoftDestinationPicker {
public:
    static constexpr size_t rowCount=7, maxQuery=31;
    enum Mode { closed=0, list=1, search=2 };
    struct Selection {int slot; unsigned code;};

    void open(int slot,unsigned assigned) noexcept {
        if(slot<0 || slot>=3)return;
        mode_=list;
        slot_=slot;
        querySize_=0;
        rebuildMatches(assigned<virion_soft_destination_picker::destinationCount?int(assigned):0);
    }

    void close() noexcept {
        mode_=closed;
        slot_=-1;
        querySize_=0;
        matchCount_=0;
        top_=0;
        cursor_=-1;
    }

    Mode mode() const noexcept {return mode_;}
    int slot() const noexcept {return slot_;}
    unsigned count() const noexcept {return unsigned(matchCount_);}
    int cursor() const noexcept {return cursor_;}
    std::string_view query() const noexcept {return {query_.data(),querySize_};}
    float normalScroll() const noexcept {return lastTop()?1.f-float(top_)/float(lastTop()):1.f;}

    void move(int rank) noexcept {
        if(mode_!=list || !matchCount_)return;
        const int selected=std::clamp(rank,0,int(matchCount_-1));
        reveal(size_t(selected));
    }
    void selectRow(size_t row) noexcept {
        if(mode_==list && row<rowCount && top_+row<matchCount_)reveal(top_+row);
    }
    void scroll(float normal) noexcept {
        if(mode_!=list || !std::isfinite(normal))return;
        scrollTo(size_t(std::lround((1.f-std::clamp(normal,0.f,1.f))*float(lastTop()))));
    }

    std::array<unsigned,rowCount> rows() const noexcept {
        std::array<unsigned,rowCount> tokens{};
        for(size_t row=0;row<tokens.size() && top_+row<matchCount_;++row) {
            const size_t rank=top_+row;
            tokens[row]=matches_[rank]+1+(int(rank)==cursor_?virion_soft_destination_picker::destinationCount:0);
        }
        return tokens;
    }
    // Highlight callbacks can lag a double-tap. Compare the displayed choice
    // itself, while still rejecting empty or replaced rows after a scroll.
    static bool sameRow(unsigned delivered,unsigned expected) noexcept {
        constexpr unsigned choices=virion_soft_destination_picker::destinationCount;
        return delivered && expected && delivered<=2*choices && expected<=2*choices &&
            (delivered-1)%choices==(expected-1)%choices;
    }
    std::optional<Selection> confirm() noexcept {
        if(mode_!=list || cursor_<0)return {};
        const Selection chosen{slot_,matches_[size_t(cursor_)]};
        close();
        return chosen;
    }

    void key(unsigned command) noexcept {
        if(mode_==closed)return;
        switch(command) {
            case 4:
                if(mode_==list)mode_=search;
                return;
            case 5:
            case 27:
                close();
                return;
            case 6:
                if(mode_==list)scrollTo(top_-std::min(top_,rowCount));
                return;
            case 7:
                if(mode_==list)scrollTo(top_+rowCount);
                return;
            case 13:
                if(mode_==search)mode_=list;
                return;
            default:
                break;
        }
        if(mode_==search) {
            if(command==127)querySize_=0;
            else if(command==8 && querySize_)--querySize_;
            else if(command>=32 && command<=126 && querySize_<query_.size())query_[querySize_++]=char(command);
            else return;
            rebuildMatches(cursor_>=0?int(matches_[size_t(cursor_)]):-1);
        }
    }

private:
    size_t lastTop() const noexcept {
        return matchCount_>rowCount?matchCount_-rowCount:0;
    }
    void reveal(size_t rank) noexcept {
        cursor_=int(rank);
        if(rank<top_)top_=rank;
        else if(rank>=top_+rowCount)top_=rank-rowCount+1;
    }
    void scrollTo(size_t requestedTop) noexcept {
        const auto top=std::min(requestedTop,lastTop());
        if(!matchCount_ || top==top_)return;
        top_=top;
        const auto last=std::min(matchCount_,top_+rowCount)-1;
        cursor_=std::clamp(cursor_,int(top_),int(last));
    }

    void rebuildMatches(int preferredCode) noexcept {
        using namespace virion_soft_destination_picker;
        matchCount_=0;
        top_=0;
        cursor_=-1;
        const auto text=query();
        for(const unsigned code:order) {
            const std::string_view label=virion::virusSoftKnobDestinationLabel(code);
            const auto found=std::search(label.begin(),label.end(),text.begin(),text.end(),
                                         [](char left,char right){return fold(left)==fold(right);});
            if(text.empty() || found!=label.end())matches_[matchCount_++]=code;
        }
        if(!matchCount_)return;
        const auto end=matches_.begin()+matchCount_;
        const auto preferred=std::find(matches_.begin(),end,unsigned(preferredCode));
        reveal(preferred==end?0:size_t(preferred-matches_.begin()));
    }

    Mode mode_=closed;
    int slot_=-1;
    std::array<char,maxQuery> query_{};
    size_t querySize_=0;
    std::array<unsigned,virion_soft_destination_picker::destinationCount> matches_{};
    size_t matchCount_=0,top_=0;
    int cursor_=-1;
};
