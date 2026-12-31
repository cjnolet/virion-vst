#pragma once
#include "ti2_source_bindings.hpp"
namespace virion::ti2::canonical_startup {
// P53B0F unchecked low-interval allocation. Its DEBUG exhaustion has no
// successful native substitute; a failed plan leaves the journal unchanged.
template<class Read,class Writable,class WriteJournal> std::optional<source_bindings::Word> allocateRaw(source_bindings::Word count,const Read& read,const Writable& writable,WriteJournal& writes)noexcept{
    if(count<1||count>0x50743)return {};auto next=writes;source_bindings::Access<Read,Writable,WriteJournal> a(read,writable,next);
    const auto begin=a.read(0x53b03),end=a.read(0x53b04),total=a.read(0x53b06);if(!begin||!end||!total||*end<*begin||(*end-*begin)%2)return {};
    for(unsigned row=resource_completion::address(*begin);row<resource_completion::address(*end);row+=2){const auto first=a.read(row),size=a.read(row+1);if(!first||!size)return {};if(*size<count)continue;
        if(!a.write(0x53b06,resource_completion::transfer(std::int64_t(*total)-count))||!a.write(row,resource_completion::transfer(std::int64_t(*first)+count))||!a.write(row+1,resource_completion::transfer(std::int64_t(*size)-count)))return {};
        writes=next;return *first;
    }return {};
}
// P53B71 composes that exact raw allocation with its actual two-word linked
// header and canonical X chain cell. Count0 still allocates a real header.
template<class Read,class Writable,class WriteJournal> std::optional<source_bindings::Word> allocateLinked(source_bindings::Word count,unsigned chain,const Read& read,const Writable& writable,WriteJournal& writes)noexcept{
    if(count<0||count>0x50741||chain>0xffffff)return {};auto next=writes;
    const auto first=allocateRaw(count+2,read,writable,next);if(!first)return {};
    source_bindings::Access<Read,Writable,WriteJournal> a(read,writable,next);const auto previous=a.read(chain);if(!previous)return {};const auto header=resource_completion::address(*first);if(header>0xfffffdu)return {};
    if(!a.write(chain,*first)||!a.write(header,count+2)||!a.write(header+1,*previous))return {};
    writes=next;return resource_completion::pointer(header+2);
}
} // namespace virion::ti2::canonical_startup
