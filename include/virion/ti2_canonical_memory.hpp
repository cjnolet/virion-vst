#pragma once
#include "ti2_wave_cache_producer.hpp"
#include <vector>
#include <algorithm>

namespace virion::ti2::canonical_memory {
using Word=wave_cache::Word;
enum class Area:unsigned {x=0,y=1,p=2};
enum class Status {applied,unprepared,invalidAddress,invalidWord};
struct Seed {Area area=Area::x;unsigned address=0;Word value=0;};
// TI2 external P/X/Y are the same physical RAM. On-chip banks are distinct.
// Presence describes actual initialized words, not a substitute boot image.
class Owner final {
public:
    static constexpr unsigned externalBegin=0x20000,end=0xc0000;
    static constexpr unsigned physicalWords=3*externalBegin+end-externalBegin;
    static std::optional<unsigned> key(Area area,unsigned address) noexcept {
        if(unsigned(area)>2||address>=end)return {};
        return address|(address<externalBegin?unsigned(area)<<24:0);
    }
    // Setup only; may allocate. Ordered loader writes preserve external aliases.
    // Invalid input preserves the old image; unspecified RAM remains unreadable.
    Status prepare(const Seed* records,std::size_t count) {
        if(!records&&count)return Status::invalidAddress;
        for(std::size_t i=0;i<count;++i){
            if(!key(records[i].area,records[i].address))return Status::invalidAddress;
            if(!wave_cache::word(records[i].value))return Status::invalidWord;
        }
        Owner next;next.words_.resize(physicalWords);next.defined_.resize((physicalWords+63)/64);
        for(std::size_t i=0;i<count;++i)next.store(*key(records[i].area,records[i].address),records[i].value);
        words_.swap(next.words_);defined_.swap(next.defined_);return Status::applied;
    }
    bool prepared()const noexcept{return words_.size()==physicalWords;}
    void clear() noexcept {
        // Forget the image without freeing storage on a processing thread.
        for(auto& bits:defined_)bits=0;
    }
    std::optional<Word> read(Area area,unsigned address)const noexcept {
        const auto mapped=key(area,address);return mapped?readKey(*mapped):std::nullopt;
    }
    std::optional<Word> read(wave_cache::Space area,unsigned address)const noexcept {
        if(unsigned(area)>1)return {};
        return read(Area(unsigned(area)),address);
    }
    std::optional<Word> readKey(unsigned address)const noexcept {
        const auto index=physical(address);
        if(!prepared()||!index||!(defined_[*index/64]&(std::uint64_t{1}<<(*index%64))))return {};
        return words_[*index];
    }
    // Qualified resource owners may borrow an already initialized physical
    // span. No resize/prepare/reset/clear/copy/move of this owner may occur
    // while a borrow is in use. Mutable borrowers preserve signed24 values;
    // their actual stores must follow their own transaction publication rule.
    const Word* initializedSpan(Area area,unsigned address,std::size_t count)const noexcept {
        if(!prepared()||!count||!key(area,address)||count>end-address)return nullptr;
        // Separate on-chip banks and external aliases are not adjacent here.
        if(address<externalBegin&&count>externalBegin-address)return nullptr;
        const auto first=physical(*key(area,address));if(!first)return nullptr;
        // Check complete presence words together, preserving the checked
        // borrow contract for unaligned ends and partially initialized banks.
        std::size_t cursor=*first,remaining=count;
        if(cursor%64){
            const auto take=std::min<std::size_t>(64-cursor%64,remaining);
            const auto mask=(~std::uint64_t{0}>>(64-take))<<(cursor%64);
            if((defined_[cursor/64]&mask)!=mask)return nullptr;
            cursor+=take;remaining-=take;
        }
        while(remaining>=64){
            if(defined_[cursor/64]!=~std::uint64_t{0})return nullptr;
            cursor+=64;remaining-=64;
        }
        if(remaining){
            const auto mask=~std::uint64_t{0}>>(64-remaining);
            if((defined_[cursor/64]&mask)!=mask)return nullptr;
        }
        return words_.data()+*first;
    }
    Word* initializedSpan(Area area,unsigned address,std::size_t count)noexcept {
        return const_cast<Word*>(static_cast<const Owner&>(*this).initializedSpan(area,address,count));
    }
    bool writable(Area area,unsigned address)const noexcept{return prepared()&&key(area,address).has_value();}
    bool writableKey(unsigned address)const noexcept{return prepared()&&physical(address).has_value();}
    // Only actual initializer/receiver/kernel stores may define an unknown word.
    Status write(Area area,unsigned address,Word value) noexcept {
        if(!prepared())return Status::unprepared;
        const auto mapped=key(area,address);if(!mapped)return Status::invalidAddress;
        if(!wave_cache::word(value))return Status::invalidWord;
        store(*mapped,value);return Status::applied;
    }
    // DSP Lab journals carry normalized physical TI keys. Validate the complete
    // sequence before the first store; duplicates retain their original order.
    template<class Journal> Status publish(const Journal& journal) noexcept {
        if(!prepared())return Status::unprepared;
        for(std::size_t i=0;i<journal.size();++i){
            const auto* entry=journal.at(i);
            if(!entry||!physical(entry->address))return Status::invalidAddress;
            if(!wave_cache::word(entry->value))return Status::invalidWord;
        }
        for(std::size_t i=0;i<journal.size();++i){const auto& entry=*journal.at(i);store(entry.address,entry.value);}
        return Status::applied;
    }
private:
    static std::optional<unsigned> physical(unsigned address) noexcept {
        const auto area=address>>24,at=address&0xffffff;
        if(area>2||at>=end||(at>=externalBegin&&area))return {};
        return at<externalBegin?area*externalBegin+at:3*externalBegin+at-externalBegin;
    }
    void store(unsigned address,Word value) noexcept {
        const auto index=*physical(address);words_[index]=value;
        defined_[index/64]|=std::uint64_t{1}<<(index%64);
    }
    std::vector<Word> words_;
    std::vector<std::uint64_t> defined_;
};
} // namespace virion::ti2::canonical_memory
