#pragma once

#include "SoftDestinationPicker.hpp"
#include <string>
#include <vector>

// Search operates on menu ordinals. The adapter owns the mapping from an
// ordinal to the TI code or sparse native value stored in the patch.
class VirionMatrixChoiceSearch {
public:
    static constexpr int visibleRows=7;
    static constexpr size_t maxQuery=VirionSoftDestinationPicker::maxQuery;
    static constexpr size_t maxOptions=128;

    void open(const std::vector<std::string>& labels,int selected,int cursorRow=0) {
        length_=0;
        for(size_t option=0;option<labels.size();++option)order_[option]=int(option);
        std::sort(order_.begin(),order_.begin()+labels.size(),[&](int left,int right) {
            const auto& a=labels[size_t(left)];
            const auto& b=labels[size_t(right)];
            if((a=="Off")!=(b=="Off"))return a=="Off";
            return virion_soft_destination_picker::precedes(a,b);
        });
        filter(labels);
        const auto end=matches_.begin()+count_;
        const auto match=std::find(matches_.begin(),end,selected);
        move(match==end?0:int(match-matches_.begin()));
        if(cursorRow>=1 && cursorRow<=visibleRows)
            top_=std::clamp(cursor_-cursorRow+1,0,lastTop());
    }

    std::string_view query()const noexcept {return {query_.data(),length_};}
    int cursor()const noexcept {return cursor_;}
    int rowForCursor()const noexcept {return count_?cursor_-top_+1:0;}
    int count()const noexcept {return count_;}
    int option(int row)const noexcept {
        const int rank=top_+row;
        return row>=0 && row<visibleRows && rank<count_?matches_[size_t(rank)]:-1;
    }
    int selected()const noexcept {return count_?matches_[size_t(cursor_)]:-1;}
    float scrollValue()const noexcept {return lastTop()?1.f-float(top_)/float(lastTop()):1.f;}

    void move(int rank) noexcept {
        cursor_=std::clamp(rank,0,std::max(0,count_-1));
        top_=std::clamp(top_,std::max(0,cursor_-visibleRows+1),std::min(lastTop(),cursor_));
    }
    void selectRow(int row) noexcept {
        if(option(row)>=0)move(top_+row);
    }
    void scroll(float normal) noexcept {
        top_=int(std::lround((1.f-std::clamp(normal,0.f,1.f))*float(lastTop())));
        cursor_=std::clamp(cursor_,top_,top_+visibleRows-1);
    }
    void type(int key,const std::vector<std::string>& labels) {
        if(key==127)length_=0;
        else if(key==8 && length_)--length_;
        else if(key>=32 && key<=126 && length_<query_.size())query_[length_++]=char(key);
        else return;
        filter(labels);
    }

private:
    int lastTop()const noexcept {return std::max(0,count_-visibleRows);}
    void filter(const std::vector<std::string>& labels) {
        const auto text=query();
        count_=cursor_=top_=0;
        for(size_t rank=0;rank<labels.size();++rank) {
            const int option=order_[rank];
            const auto& label=labels[size_t(option)];
            if(text.empty() || std::search(label.begin(),label.end(),text.begin(),text.end(),[](char left,char right) {
                return virion_soft_destination_picker::fold(left)==virion_soft_destination_picker::fold(right);
            })!=label.end())
                matches_[size_t(count_++)]=option;
        }
    }

    std::array<int,maxOptions> order_{},matches_{};
    std::array<char,maxQuery> query_{};
    size_t length_=0;
    int count_=0,cursor_=0,top_=0;
};
