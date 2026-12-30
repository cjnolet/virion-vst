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
        assigned_=assigned<virion_soft_destination_picker::destinationCount?assigned:0;
        querySize_=0;
        rebuildMatches();
        for(size_t rank=0;rank<matchCount_;++rank)if(matches_[rank]==assigned_) {
            top_=rank<rowCount?0:rank-rowCount+1;
            break;
        }
    }

    void close() noexcept {
        mode_=closed;
        slot_=-1;
        querySize_=0;
        matchCount_=0;
        top_=0;
    }

    Mode mode() const noexcept {return mode_;}
    int slot() const noexcept {return slot_;}
    std::string_view query() const noexcept {return {query_.data(),querySize_};}
    float normalScroll() const noexcept {return lastTop()?1.f-float(top_)/float(lastTop()):1.f;}

    void scroll(float normal) noexcept {
        if(mode_!=list || !std::isfinite(normal))return;
        top_=size_t(std::lround((1.f-std::clamp(normal,0.f,1.f))*float(lastTop())));
    }

    std::array<unsigned,rowCount> rows() const noexcept {
        std::array<unsigned,rowCount> tokens{};
        for(size_t row=0;row<tokens.size() && top_+row<matchCount_;++row) {
            const unsigned code=matches_[top_+row];
            tokens[row]=code+1+(code==assigned_?virion_soft_destination_picker::destinationCount:0);
        }
        return tokens;
    }

    std::optional<Selection> key(unsigned command) noexcept {
        if(mode_==closed)return {};
        switch(command) {
            case 4:
                if(mode_==list)mode_=search;
                return {};
            case 5:
            case 27:
                close();
                return {};
            case 6:
                if(mode_==list)top_-=std::min(top_,rowCount);
                return {};
            case 7:
                if(mode_==list)top_=std::min(top_+rowCount,lastTop());
                return {};
            case 13:
                if(mode_==search)mode_=list;
                return {};
            default:
                break;
        }
        if(mode_==list && command>=16 && command<16+rowCount) {
            const size_t rank=top_+command-16;
            if(rank>=matchCount_)return {};
            const Selection chosen{slot_,matches_[rank]};
            close();
            return chosen;
        }
        if(mode_==search) {
            if(command==127)querySize_=0;
            else if(command==8 && querySize_)--querySize_;
            else if(command>=32 && command<=126 && querySize_<query_.size())query_[querySize_++]=char(command);
            else return {};
            rebuildMatches();
        }
        return {};
    }

private:
    size_t lastTop() const noexcept {
        return matchCount_>rowCount?matchCount_-rowCount:0;
    }

    void rebuildMatches() noexcept {
        using namespace virion_soft_destination_picker;
        matchCount_=0;
        top_=0;
        const auto text=query();
        for(const unsigned code:order) {
            const std::string_view label=virion::virusSoftKnobDestinationLabel(code);
            const auto found=std::search(label.begin(),label.end(),text.begin(),text.end(),
                                         [](char left,char right){return fold(left)==fold(right);});
            if(text.empty() || found!=label.end())matches_[matchCount_++]=code;
        }
    }

    Mode mode_=closed;
    int slot_=-1;
    unsigned assigned_=0;
    std::array<char,maxQuery> query_{};
    size_t querySize_=0;
    std::array<unsigned,virion_soft_destination_picker::destinationCount> matches_{};
    size_t matchCount_=0,top_=0;
};
