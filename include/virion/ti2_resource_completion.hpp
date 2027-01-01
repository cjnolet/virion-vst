#pragma once
#include <dsp_lab/runtime_integer.hpp>
#include <dsp_lab/words.hpp>
#include <algorithm>
#include <array>
#include <cstdint>
#include <limits>
#include <optional>
#include <tuple>
#include <type_traits>
#include <utility>

namespace virion::ti2::resource_completion {
using Word=std::int32_t;
using Address=std::uint32_t;
inline bool word(Word value)noexcept{return value>=-8388608&&value<=8388607;}
inline Word pointer(Address value)noexcept{return Word(dsp_lab::sign_extend(value&0xffffffu,24));}
inline Address address(Word value)noexcept{return Address(value)&0xffffffu;}
inline Word transfer(std::int64_t value)noexcept {
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>({value*0x1000000,0})[0];
}
enum class Status {applied,unconfigured,invalidState,missingIdentity,capacity,exhausted,staleEvent};
struct Range {Address first=0;Word size=0;};
inline constexpr unsigned heapFirst=0x6f8bd, heapEnd=0xc0000;
// P4F129's two cold scratch pools. The reserved gaps between them and the
// ordinary external heap never become allocatable.
inline constexpr std::array<Range,2> coldScratchPools{{{0x49241,0x5bf},{0x49b5c,0x4a4}}};
inline bool allocationRange(Address at,std::size_t size,bool coldScratch)noexcept {
    if(at>=heapFirst&&at<=heapEnd&&size<=heapEnd-at)return true;
    if(!coldScratch)return false;
    for(const auto& pool:coldScratchPools){
        const auto end=pool.first+unsigned(pool.size);
        if(at>=pool.first&&at<=end&&size<=end-at)return true;
    }
    return false;
}
// The original external resource-heap aperture. A live cold-release owner
// may extend the backing view to both reclaimed scratch pools. Bounds and
// permission remain disjoint even though external physical RAM is contiguous.
struct HeapWords {
    Word* data=nullptr;Address base=0;std::size_t count=0;
    bool coldScratch=false;
    bool validBacking()const noexcept {
        if(!data||base>heapEnd||count>heapEnd-base)return false;
        if(!coldScratch)return base>=heapFirst;
        return base==coldScratchPools.front().first&&count==heapEnd-base;
    }
    bool contains(Address at,std::size_t size)const noexcept {
        return validBacking()&&at>=base&&at-base<=count&&size<=count-(at-base)&&
            allocationRange(at,size,coldScratch);
    }
    Word& at(Address location)const noexcept{return data[location-base];}
};
struct FreeTable {
    // X53B03/04/05/06 and original sentinel X(base-2), X(base-1).
    Address base=0,end=0,limit=0;Word total=0,sentinelStart=0,sentinelSize=0;
    std::array<Range,192> entries{};
    bool valid(bool coldScratch=false)const noexcept {
        if(base!=0x53983||limit!=0x53b03||end<base||end>limit||(end-base)%2||!word(total)||!word(sentinelStart)||!word(sentinelSize))return false;
        for(const auto& r:entries)if(r.first>0xffffff||!word(r.size))return false;
        const auto n=(end-base)/2;
        for(unsigned i=0;i<n;++i) {
            const auto& r=entries[i];
            if(r.size<0||!allocationRange(r.first,unsigned(r.size),coldScratch))return false;
            if(i&&std::uint64_t(entries[i-1].first)+unsigned(entries[i-1].size)>r.first)return false;
        }
        return true;
    }
};
struct DmaToken {Address block=0;std::uint64_t issue=0;};
struct Dma {
    // Actual DMA0 DSR/DDR/DCO/DCR. DDR is post-transfer for the OsTIrus
    // block-trigger fill. Completion/IRQ is still a separate genuine event.
    Address source=0,destination=0;Word counter=0;std::uint32_t control=0;
    Address pendingBlock=0;std::uint64_t issue=0;
    std::optional<DmaToken> token()const noexcept {
        if(!pendingBlock)return std::nullopt;return DmaToken{pendingBlock,issue};
    }
};
struct State {
    bool configured=false;
    FreeTable free;
    HeapWords heap;
    Word sourceY4D=0;
    Address originalR3=0,savedR3_53B07=0,savedChain53B0D=0;
    Dma dma;
    bool valid()const noexcept {
        return configured&&free.valid(heap.coldScratch)&&heap.validBacking()&&word(sourceY4D)&&
            originalR3<=0xffffff&&savedR3_53B07<=0xffffff&&savedChain53B0D<=0xffffff&&
            dma.source<=0xffffff&&dma.destination<=0xffffff&&word(dma.counter)&&dma.control<=0xffffff&&dma.pendingBlock<=0xfffff;
    }
};
struct Queue {Address head=0,tail=0,busy=0,cursor=0;};
// P53B8C, including one following-bin merge and exact stale-tail preservation.
inline Status planFreeRange(State& s,Address first,Word size)noexcept {
    if(!s.free.valid(s.heap.coldScratch)||size<=0||!allocationRange(first,unsigned(size),s.heap.coldScratch))return Status::invalidState;
    auto& f=s.free;const unsigned n=(f.end-f.base)/2;const auto finish=first+unsigned(size);
    for(unsigned i=0;i<n;++i)if(f.entries[i].size&&first<f.entries[i].first+unsigned(f.entries[i].size)&&finish>f.entries[i].first)return Status::invalidState;
    s.savedR3_53B07=s.originalR3;f.total=transfer(std::int64_t(f.total)+size);
    for(unsigned i=0;i<n;++i) {
        auto& r=f.entries[i];
        if(r.first==finish){r.first=first;r.size=transfer(std::int64_t(r.size)+size);return Status::applied;}
        if(r.first+unsigned(r.size)!=first)continue;
        r.size=transfer(std::int64_t(r.size)+size);
        if(i+1<n&&finish>=f.entries[i+1].first) {
            r.size=transfer(std::int64_t(r.size)+f.entries[i+1].size);f.end-=2;
            // P53BB5 executes at least once, even when the removed bin was
            // last. Its following unused row becomes the inactive tail.
            unsigned j=i+1;
            do {
                if(j+1<f.entries.size())f.entries[j]=f.entries[j+1];
                else f.entries[j]={f.base,pointer(f.end)}; // X53B03/04 alias
                ++j;
            } while(j<(f.end-f.base)/2);
        }
        return Status::applied;
    }
    if(f.end+2>f.limit||n==f.entries.size())return Status::capacity;
    if(std::int64_t(s.free.sentinelStart)>=first)return Status::invalidState;
    unsigned pos=n;while(pos&&f.entries[pos-1].first>=first){f.entries[pos]=f.entries[pos-1];--pos;}
    f.entries[pos]={first,size};f.end+=2;return Status::applied;
}
namespace detail {
template<class S> struct Plan {
    using Directory=std::decay_t<decltype(std::declval<S&>().resources)>;
    static constexpr std::size_t capacity=std::tuple_size<Directory>::value;
    State manager;Directory blocks;Queue queue;
    std::array<bool,capacity> headers{},released{};
    Address fillFirst=0;std::size_t fillCount=0;Word fillValue=0;
    explicit Plan(const S& s):manager(s.resourceManager),blocks(s.resources),
        queue{s.resourceHead53B09,s.resourceTail53B0A,s.resourceBusy53B0B,s.resourceCursor53B0C} {}
    std::optional<std::size_t> find(Address id)const noexcept {
        for(std::size_t i=0;i<capacity;++i)if(!released[i]&&blocks[i].identity==id&&id)return i;
        return std::nullopt;
    }
    bool coherent(std::size_t i)const noexcept {
        const auto& b=blocks[i];
        return manager.heap.contains(b.identity,2)&&
            (headers[i]||(manager.heap.at(b.identity)==b.length&&
                address(manager.heap.at(b.identity+1))==b.next));
    }
    Status poison(std::size_t i)noexcept {
        if(!coherent(i))return Status::invalidState;
        const auto id=blocks[i].identity;const auto size=blocks[i].length;
        const auto status=planFreeRange(manager,id,size);if(status!=Status::applied)return status;
        blocks[i].length=manager.sourceY4D;blocks[i].next=address(manager.sourceY4D);headers[i]=released[i]=true;
        return Status::applied;
    }
    Status service()noexcept {
        auto current=queue.head;
        for(std::size_t n=0;current&&current!=queue.busy;++n) {
            if(n==capacity)return Status::invalidState;
            const auto i=find(current);if(!i)return Status::missingIdentity;
            const auto next=blocks[*i].next;const auto status=poison(*i);
            if(status!=Status::applied)return status;
            current=next;
        }
        queue.head=current;if(!current)queue.tail=0;return Status::applied;
    }
    Status arm(Address id)noexcept {
        // Exact P53C03/DB5 command; only this original fixed-source clearing
        // transfer is modeled. There is no general DMA or timing substitute.
        const auto i=find(id);if(!i)return Status::missingIdentity;
        const auto& b=blocks[*i];
        if(!coherent(*i)||b.length<3||!manager.heap.contains(id,unsigned(b.length)))return Status::invalidState;
        if(manager.dma.issue==std::numeric_limits<std::uint64_t>::max())return Status::capacity;
        ++manager.dma.issue;manager.dma.pendingBlock=id;
        manager.dma.source=0x4d;manager.dma.destination=id+unsigned(b.length);
        manager.dma.counter=b.length-3;manager.dma.control=0xd802c1;
        fillFirst=id+2;fillCount=unsigned(b.length)-2;fillValue=manager.sourceY4D;
        return Status::applied;
    }
    Status advanceDma(Address current)noexcept {
        for(std::size_t n=0;;++n) {
            if(n>capacity)return Status::invalidState;
            queue.busy=current;
            if(!current)return Status::applied;
            const auto i=find(current);if(!i)return Status::missingIdentity;
            const auto& b=blocks[*i];
            if(!coherent(*i)||b.length<1)return Status::invalidState;
            if(b.length>=3) {
                const auto done=arm(current);if(done!=Status::applied)return done;
                queue.cursor=b.next;return Status::applied;
            }
            current=b.next;
        }
    }
    Status append(Address head)noexcept {
        if(!head)return Status::applied;
        Address current=head,last=0;
        std::array<Address,capacity> seen{};std::size_t count=0;
        while(current) {
            if(count==capacity)return Status::invalidState;
            for(std::size_t i=0;i<count;++i)if(seen[i]==current)return Status::invalidState;
            seen[count++]=current;
            const auto i=find(current);if(!i)return Status::missingIdentity;
            if(!coherent(*i)||blocks[*i].length<1)return Status::invalidState;
            last=current;current=blocks[*i].next;
        }
        if(queue.tail) {
            const auto tail=find(queue.tail);if(!tail)return Status::missingIdentity;
            if(!coherent(*tail))return Status::invalidState;
            for(std::size_t i=0;i<count;++i)if(seen[i]==queue.tail||seen[i]==queue.busy)return Status::invalidState;
            blocks[*tail].next=head;headers[*tail]=true;
            if(!queue.cursor)queue.cursor=head;
        } else {
            queue.head=head;
            const auto done=advanceDma(head);if(done!=Status::applied)return done;
        }
        queue.tail=last;return Status::applied;
    }
    void commit(S& s)const noexcept {
        // All identity, bin-capacity, cycle and payload bounds were checked
        // before touching the borrowed heap. Metadata is the final parent step.
        for(std::size_t i=0;i<capacity;++i)if(headers[i]) {
            manager.heap.at(blocks[i].identity)=blocks[i].length;
            manager.heap.at(blocks[i].identity+1)=pointer(blocks[i].next);
        }
        if(fillCount)std::fill_n(manager.heap.data+(fillFirst-manager.heap.base),fillCount,fillValue);
        s.resourceManager=manager;s.resources=blocks;
        // Directory slots are native ownership metadata, not original heap
        // words. Reclaim them only after the original poisoned header lands.
        for(std::size_t i=0;i<capacity;++i)if(released[i])s.resources[i]={};
        s.resourceHead53B09=queue.head;s.resourceTail53B0A=queue.tail;
        s.resourceBusy53B0B=queue.busy;s.resourceCursor53B0C=queue.cursor;
    }
};
} // namespace detail
// Full P53C24 service. No DMA event is manufactured when head equals busy.
template<class S> Status service(S& s)noexcept {
    if(!s.resourceManager.configured)return Status::unconfigured;
    if(!s.resourceManager.valid())return Status::invalidState;
    detail::Plan<S> plan(s);const auto done=plan.service();
    if(done==Status::applied)plan.commit(s);return done;
}
// P53BEB always services completed nodes BEFORE clearing/appending the incoming
// chain. All accepted external writes are staged until the complete operation
// passes; the retirement caller invokes this at its final fallible step.
template<class S> Status defer(S& s,Word& chain,Address originalChainCell)noexcept {
    if(!s.resourceManager.configured)return Status::unconfigured;
    if(!s.resourceManager.valid()||originalChainCell>0xffffff)return Status::invalidState;
    detail::Plan<S> plan(s);plan.manager.savedChain53B0D=originalChainCell;
    auto done=plan.service();if(done!=Status::applied)return done;
    done=plan.append(address(chain));if(done!=Status::applied)return done;
    plan.commit(s);chain=0;return Status::applied;
}
// DMA0-completion ISR BODY DB5/DC3..DD1. The caller supplies the genuine event
// corresponding to the issued transfer. OsTIrus filled its data at arm; this
// event acknowledges completion and starts the next actual queued transfer.
template<class S> Status complete(S& s,DmaToken event)noexcept {
    if(!s.resourceManager.configured)return Status::unconfigured;
    if(!s.resourceManager.valid())return Status::invalidState;
    const auto& dma=s.resourceManager.dma;
    if(!event.block||event.block!=dma.pendingBlock||event.issue!=dma.issue)return Status::staleEvent;
    if(s.resourceBusy53B0B!=event.block)return Status::invalidState;
    detail::Plan<S> plan(s);plan.manager.dma.pendingBlock=0;plan.manager.dma.control&=0x7fffff;
    const auto done=plan.advanceDma(plan.queue.cursor);
    if(done==Status::applied)plan.commit(s);return done;
}
// Standalone P53B8C metadata operation for an actual free-range call context.
inline Status freeInterval(State& state,Address first,Word size)noexcept {
    if(!state.configured)return Status::unconfigured;
    if(!state.valid())return Status::invalidState;
    auto next=state;const auto done=planFreeRange(next,first,size);
    if(done==Status::applied)state=next;return done;
}
// Private loader template for P53C3B. Unused free-table words are retained:
// later compaction can read them before their first allocation writes.
struct BootResource {
    Address tableBase=0,tableLimit=0,first=0;Word size=0,sentinelStart=0,sentinelSize=0;
    std::array<Range,192> initial{};
    static constexpr std::size_t byteSize=32+(6+384)*3;
    bool valid()const noexcept {
        if(tableBase!=0x53983||tableLimit!=0x53b03||first!=0x6f8bd||size!=0x50743||!word(sentinelStart)||!word(sentinelSize))return false;
        for(const auto& row:initial)if(row.first>0xffffff||!word(row.size))return false;
        return true;
    }
    static std::optional<BootResource> parse(const std::uint8_t* bytes,std::size_t length)noexcept {
        if(!bytes||length!=byteSize)return std::nullopt;
        constexpr dsp_lab::WordFormat h{4,32,dsp_lab::ByteOrder::little},w{3,24,dsp_lab::ByteOrder::little};
        constexpr std::array<unsigned,8> expected{{0x52434d56,1,192,6,0x53c3b,0x53b8c,0xdb5,0xd802c1}};
        for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(bytes,32,i,h)!=expected[i])return std::nullopt;
        unsigned at=0;const auto get=[&](){return unsigned(dsp_lab::read_unsigned_word(bytes+32,length-32,at++,w));};
        BootResource b;b.tableBase=get();b.tableLimit=get();b.first=get();b.size=pointer(get());b.sentinelStart=pointer(get());b.sentinelSize=pointer(get());
        for(auto& row:b.initial){row.first=get();row.size=pointer(get());}
        if(!b.valid())return std::nullopt;return b;
    }
};
// Cold loader-context restore plus actual P53C3B initialization. It fills the
// complete original heap and clears only head/tail/busy. Cursor and scratch
// cells survive, exactly as in the original function. Call outside rendering.
template<class S> Status initialize(S& s,const BootResource& boot,HeapWords heap,Word sourceY4D)noexcept {
    if(!boot.valid()||!word(sourceY4D)||s.resourceManager.configured||s.resourceManager.dma.pendingBlock||!heap.contains(boot.first,unsigned(boot.size)))return Status::invalidState;
    for(const auto& block:s.resources)if(block.identity)return Status::invalidState;
    auto next=s.resourceManager;next.configured=true;next.heap=heap;next.sourceY4D=sourceY4D;
    next.free.base=boot.tableBase;next.free.limit=boot.tableLimit;next.free.end=boot.tableBase+2;
    next.free.total=boot.size;next.free.sentinelStart=boot.sentinelStart;next.free.sentinelSize=boot.sentinelSize;
    next.free.entries=boot.initial;next.free.entries[0]={boot.first,boot.size};
    if(!next.valid())return Status::invalidState;
    std::fill_n(heap.data+(boot.first-heap.base),unsigned(boot.size),sourceY4D);
    s.resourceManager=next;s.resourceHead53B09=s.resourceTail53B0A=s.resourceBusy53B0B=0;
    return Status::applied;
}
// P53B0F/P53B23 interval allocation. The checked variants P53B38/P53B54
// additionally test twice the original total before scanning. Empty rows are
// retained exactly; capacity failure is explicit instead of a DSP DEBUG trap.
struct Allocation {Status status=Status::invalidState;Address first=0,chain=0;Word count=0;};
inline Allocation allocateInterval(State& state,Word count,bool high=false,bool checked=false)noexcept {
    if(!state.configured)return {Status::unconfigured};
    if(!state.valid()||count<1)return {};
    const auto n=unsigned((state.free.end-state.free.base)/2);
    if(checked&&std::int64_t(state.free.total)*2<count)return {Status::exhausted};
    std::optional<unsigned> selected;
    for(unsigned i=0;i<n;++i){const auto index=high?n-1-i:i;if(state.free.entries[index].size>=count){selected=index;break;}}
    if(!selected)return {Status::exhausted};
    auto next=state;auto& entry=next.free.entries[*selected];entry.size-=count;
    const auto first=high?entry.first+unsigned(entry.size):entry.first;
    if(!high)entry.first+=unsigned(count);
    next.free.total=transfer(std::int64_t(next.free.total)-count);
    state=next;return {Status::applied,first,0,count};
}
// P53B71 allocates a payload+two-word header and links the previous resource
// head. The caller publishes the returned chain at the original R6 cell.
template<class S> Allocation allocate(S& s,Word payloadCount,Word originalChain)noexcept {
    if(!s.resourceManager.configured)return {Status::unconfigured};
    if(!s.resourceManager.valid()||payloadCount<0||payloadCount>0x50741||!word(originalChain))return {};
    detail::Plan<S> plan(s);
    const auto interval=allocateInterval(plan.manager,payloadCount+2);
    if(interval.status!=Status::applied)return interval;
    if(!plan.manager.heap.contains(interval.first,unsigned(payloadCount)+2))return {Status::missingIdentity};
    auto selected=plan.find(interval.first);
    if(!selected)for(std::size_t i=0;i<plan.capacity;++i)if(!plan.blocks[i].identity){selected=i;break;}
    if(!selected)return {Status::capacity};
    plan.blocks[*selected]={interval.first,address(originalChain),payloadCount+2};plan.headers[*selected]=true;
    plan.commit(s);return {Status::applied,interval.first+2,interval.first,payloadCount};
}
} // namespace virion::ti2::resource_completion
