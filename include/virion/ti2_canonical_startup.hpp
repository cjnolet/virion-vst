#pragma once
#include "ti2_part_snapshot.hpp"
#include "ti2_canonical_memory.hpp"
#include "ti2_canonical_bus.hpp"
#include "ti2_linked_allocation.hpp"
#include "ti2_canonical_resources.hpp"
#include "ti2_descriptor_compiler.hpp"
#include "ti2_program_code_relocation.hpp"
#include <utility>

namespace virion::ti2::canonical_startup {
namespace cm=canonical_memory;namespace rc=resource_completion;namespace dc=descriptor_compiler;namespace pc=program_code;
using Word=cm::Word;using Area=cm::Area;using Space=wave_cache::Space;
enum class Status {applied,unprepared,invalidResource,missingMemory,invalidState,capacity,exhausted};
inline constexpr unsigned controlClearBase=0x49951,controlClearWords=0xe0;
// This owner represents actual loader/startup stages, not renderer admission.
// Its sole RAM image is canonical_memory::Owner. The manager's heap is a
// rebound borrow into that image, including after copies, moves and resets.
class Owner final {
public:
    Owner()=default;
    Owner(const Owner& other):memory_(other.memory_),invalidScratch_(other.invalidScratch_),manager_(other.manager_),allocationReady_(other.allocationReady_),loaded_(other.loaded_),heapReady_(other.heapReady_){rebind();}
    Owner(Owner&& other)noexcept:memory_(std::move(other.memory_)),invalidScratch_(std::move(other.invalidScratch_)),manager_(other.manager_),allocationReady_(other.allocationReady_),loaded_(other.loaded_),heapReady_(other.heapReady_){rebind();other.forget();}
    Owner& operator=(const Owner& other){if(this!=&other){Owner next(other);swap(next);}return *this;}
    Owner& operator=(Owner&& other)noexcept{if(this!=&other){Owner next(std::move(other));swap(next);}return *this;}
    void swap(Owner& other)noexcept{using std::swap;swap(memory_,other.memory_);swap(invalidScratch_,other.invalidScratch_);swap(manager_,other.manager_);swap(allocationReady_,other.allocationReady_);swap(loaded_,other.loaded_);swap(heapReady_,other.heapReady_);rebind();other.rebind();}
    const cm::Owner& memory()const noexcept{return memory_;}
    const rc::State* resourceManager()const noexcept{return heapReady_?&manager_:nullptr;}
    bool loaded()const noexcept{return loaded_;}
    bool heapReady()const noexcept{return heapReady_;}
    std::optional<Word> read(Space area,unsigned address)const noexcept{return memory_.read(area,address);}
    std::optional<Word> read(Area area,unsigned address)const noexcept{return memory_.read(area,address);}
    // OsTIrus genuine-MMU dynamic-register accesses have a distinct shared
    // invalid-address backing page, repeated every1M words. This is emulator
    // memory, never physical TI RAM and never a missing-physical-word fallback.
    // FF80..FFFF dispatch belongs to peripherals and is rejected here.
    static bool invalidScratchAddress(unsigned at)noexcept{return at>=0x100000&&at<0xffff80;}
    std::optional<Word> readDsp(Area area,unsigned at)const noexcept{
        if(unsigned(area)>2)return {};if(invalidScratchAddress(at)&&invalidScratch_.size()==0x100000)return invalidScratch_[at&0xfffff];return memory_.read(area,at);
    }
    bool writable(unsigned key)const noexcept{return memory_.writableKey(key)||(invalidScratchAddress(key)&&invalidScratch_.size()==0x100000);}

    // Cold control routines precede P53871 heap setup. Their transaction may
    // update peripheral registers and RAM (including RAM-backed vectors).
    // The caller retains the journal order and admits actual device events.
    template<class Journal>
    Status publishBootStores(canonical_bus::Peripherals& peripherals, const Journal& writes) noexcept {
        if (!loaded_ || !peripherals.prepared()) return Status::unprepared;
        if (heapReady_) return Status::invalidState;
        const auto status = canonical_bus::publish(memory_, peripherals, writes);
        return status == canonical_bus::Status::applied ? Status::applied : Status::invalidState;
    }

    // Publish a clocked runtime journal with the free-table view refreshed
    // from its actual pending RAM. The mixed RAM and I/O writes are checked
    // together; a rejected DMA or allocation state publishes neither side.
    template<class Journal>
    Status publishRuntimeStores(canonical_bus::Peripherals& peripherals, const Journal& writes) noexcept {
        if(!heapReady_)return Status::unprepared;
        return publishRuntimeStores(peripherals,writes,manager_);
    }

    // The cold scratch owner transfers precisely these two pools only after
    // P4F129 queues them. The enlarged borrow grants access while DMA is still
    // in flight. Only original P53C24 reclamation adds their free-table rows.
    template<class Journal>
    Status publishColdScratchRelease(canonical_bus::Peripherals& peripherals, const Journal& writes) noexcept {
        if(!heapReady_)return Status::unprepared;
        if(manager_.heap.coldScratch||memory_.read(Area::x,0x53b09)!=0||memory_.read(Area::x,0x53b0b)!=0)
            return Status::invalidState;
        const auto& first=rc::coldScratchPools[0];
        const auto& second=rc::coldScratchPools[1];
        const std::array<std::pair<unsigned,Word>,12> expected{{
            {0x53b09,Word(first.first)},{0x53b0a,Word(second.first)},
            {0x53b0b,Word(first.first)},{0x53b0c,Word(second.first)},
            {first.first,first.size},{first.first+1,Word(second.first)},
            {second.first,second.size},{second.first+1,0},
            {0xffffef,0x4d},{0xffffee,Word(first.first+unsigned(first.size))},
            {0xffffed,first.size-3},{0xffffec,rc::pointer(0xd802c1)},
        }};
        for(const auto& [at,word]:expected)if(writes.latest(at)!=word)return Status::invalidState;
        auto next=manager_;
        next.heap=heapView(true);
        if(!next.heap.validBacking())return Status::missingMemory;
        return publishRuntimeStores(peripherals,writes,next);
    }

    // Explicit actual-reference construction, not firmware BSS or a default
    // for missing words. OsTIrus fresh mmap backing is zero; its MMU self-test
    // leaves these six real stored values behind before the loader executes.
    // Call once on a new owner; warm resets/load overlays preserve all words.
    Status freshOsTirusAllocation(){
        if(memory_.prepared()||loaded_||allocationReady_)return Status::invalidState;
        cm::Owner fresh;if(fresh.prepare(nullptr,0)!=cm::Status::applied)return Status::invalidState;
        for(auto area:{Area::x,Area::y,Area::p})for(unsigned at=0;at<cm::Owner::externalBegin;++at)fresh.write(area,at,0);
        for(unsigned at=cm::Owner::externalBegin;at<cm::Owner::end;++at)fresh.write(Area::x,at,0);
        for(auto seed:std::array<cm::Seed,6>{{{Area::x,0x1ffff,0x111111},{Area::y,0x1ffff,0x222222},{Area::p,0x1ffff,0x333333},{Area::x,0x20000,0x444444},{Area::x,0x20001,0x555555},{Area::x,0x20002,0x666666}}})fresh.write(seed.area,seed.address,seed.value);
        std::vector<Word> backing(0x100000,0);memory_=std::move(fresh);invalidScratch_=std::move(backing);allocationReady_=true;return Status::applied;
    }
    // Setup only. Records are the authenticated local firmware loader stores,
    // in original order, with no filled gaps or captured live-node snapshot.
    Status load(const cm::Seed* stores,std::size_t count){
        cm::Owner next;
        if(allocationReady_){next=memory_;if(!stores&&count)return Status::invalidResource;for(std::size_t i=0;i<count;++i)if(!cm::Owner::key(stores[i].area,stores[i].address)||!rc::word(stores[i].value))return Status::invalidResource;for(std::size_t i=0;i<count;++i)next.write(stores[i].area,stores[i].address,stores[i].value);}
        else if(next.prepare(stores,count)!=cm::Status::applied)return Status::invalidResource;
        const auto anchor=[&](Area area,unsigned at,unsigned value){const auto v=next.read(area,at);return v&&rc::address(*v)==value;};
        if(!anchor(Area::p,0xd0c,0x84)||!anchor(Area::p,0x53c3b,0x60f400)||!anchor(Area::x,0x53b03,0x53983)||!anchor(Area::x,0x53b05,0x53b03)||!anchor(Area::p,0x53c40,0x6f8bd)||!anchor(Area::p,0x53c43,0x50743)||!anchor(Area::y,0x16,1))return Status::invalidResource;
        auto freshInvalid=invalidScratch_.empty()?std::vector<Word>(0x100000,0):invalidScratch_; // fresh mmap only once; firmware reload retains backing
        memory_=std::move(next);invalidScratch_=std::move(freshInvalid);manager_={};loaded_=true;heapReady_=false;return Status::applied;
    }
    // Private ordered loader resource produced by the authenticated extractor.
    // The caller retains its provenance/resource SHA256 receipt. This parser
    // validates format, firmware identity and original anchor instructions.
    Status loadResource(const std::uint8_t* bytes,std::size_t length){
        if(!bytes||length<64)return Status::invalidResource;
        constexpr dsp_lab::WordFormat format{4,32,dsp_lab::ByteOrder::little};
        const auto get=[&](std::size_t index){return unsigned(dsp_lab::read_unsigned_word(bytes,length,index,format));};
        if(get(0)!=0x43534256||get(1)!=1||get(2)>500000||length!=64+std::size_t(get(2))*12||get(3)!=0xd0c||get(4)!=0x51f8f||get(5)!=0x53c3b||get(6)!=0x551cc||get(7)!=0x57d5e)return Status::invalidResource;
        constexpr std::array<unsigned char,32> firmware{{0x8e,0x3d,0xae,0xa8,0x55,0x2f,0x9e,0xcb,0x1b,0x72,0x05,0xbb,0x5f,0x81,0xe7,0x39,0x1d,0xcf,0x40,0x6e,0x86,0xaf,0x81,0xfc,0x71,0x24,0xdb,0xa0,0x0f,0xb5,0xcd,0x6a}};
        for(unsigned i=0;i<firmware.size();++i)if(bytes[32+i]!=firmware[i])return Status::invalidResource;
        std::vector<cm::Seed> stores;stores.reserve(get(2));
        for(unsigned i=0;i<get(2);++i){const auto area=get(16+3*i),at=get(17+3*i),value=get(18+3*i);if(area>2||value>0xffffff||!cm::Owner::key(Area(area),at))return Status::invalidResource;stores.push_back({Area(area),at,rc::pointer(value)});}
        return load(stores.data(),stores.size());
    }
    // Actual P53C3B→P198→P19B stores. Unused free-table rows, DMA
    // cursor/scratch and all unrelated words retain their existing presence.
    // Calling this on a retained allocation graph is forbidden.
    Status initializeHeap()noexcept{
        if(!loaded_)return Status::unprepared;if(heapReady_)return Status::invalidState;
        const auto fill=memory_.read(Area::y,0x4d);if(!fill)return Status::missingMemory;
        for(unsigned at=0x53981;at<0x53b03;++at)if(!memory_.read(Area::x,at))return Status::missingMemory;

        for(unsigned i=0;i<heapCount;++i)if(memory_.write(Area::x,heapFirst+i,*fill)!=cm::Status::applied)return Status::invalidState;
        for(const auto& store:std::array<cm::Seed,9>{{{Area::x,0x53983,Word(heapFirst)},{Area::x,0x53984,Word(heapCount)},{Area::x,0x53b04,0x53985},{Area::x,0x53b06,Word(heapCount)},{Area::x,0x482c0,0x101},{Area::x,0x482be,0},{Area::x,0x53b09,0},{Area::x,0x53b0a,0},{Area::x,0x53b0b,0}}})if(memory_.write(store.area,store.address,store.value)!=cm::Status::applied)return Status::invalidState;
        manager_={};manager_.configured=true;manager_.sourceY4D=*fill;heapReady_=true;rebind();
        if(!refreshManager()){heapReady_=false;manager_={};return Status::missingMemory;}return Status::applied;
    }
    // Actual P551CC high allocation, with allocator53B23 stores staged in
    // the same DSP Lab journal. Retained reset never reallocates the heap.
    Status bootstrapCompiler()noexcept{
        if(!heapReady_)return Status::unprepared;
        const auto read=[&](unsigned at){return memory_.read(Area::x,at);};
        const auto writable=[&](unsigned at){return memory_.writable(Area::x,at);};
        dc::Journal writes;
        const auto allocateHigh=[](Word count,const auto& original,const auto& canWrite,auto& pending)->std::optional<Word>{
            source_bindings::Access<std::decay_t<decltype(original)>,std::decay_t<decltype(canWrite)>> access(original,canWrite,pending);
            const auto begin=access.read(0x53b03),end=access.read(0x53b04),total=access.read(0x53b06);if(!begin||!end||!total||count<1||*end<*begin||(*end-*begin)%2)return {};
            for(unsigned row=rc::address(*end);row>rc::address(*begin);){row-=2;const auto first=access.read(row),size=access.read(row+1);if(!first||!size)return {};if(*size<count)continue;
                const auto rest=rc::transfer(std::int64_t(*size)-count);const auto result=rc::transfer(std::int64_t(*first)+rest);
                if(!access.write(0x53b06,rc::transfer(std::int64_t(*total)-count))||!access.write(row+1,rest))return {};return result;
            }return {};
        };
        dc::Addressing addressing;addressing.actual=true;addressing.m.fill(0xffffff);
        const auto result=dc::bootstrap(read,writable,writes,allocateHigh,addressing);if(result!=dc::Status::applied)return result==dc::Status::missingMemory?Status::missingMemory:result==dc::Status::capacity?Status::capacity:Status::exhausted;
        if(memory_.publish(writes)!=cm::Status::applied)return Status::invalidState;
        return refreshManager()?Status::applied:Status::invalidState;
    }
    // Actual P57D5E code catalog bootstrap. On-chip P records are re-keyed
    // before one atomic canonical publication, preserving external P/X alias.
    Status bootstrapCode(unsigned* attempts=nullptr)noexcept{
        if(!heapReady_)return Status::unprepared;
        const auto read=[&](unsigned at){return memory_.read(Area::x,at);};const auto writable=[&](unsigned at){return memory_.writable(Area::x,at);};
        const auto pWritable=[&](unsigned at){return memory_.writable(Area::p,at);};
        pc::Journal writes;pc::Programs programs;pc::Registers registers;
        const auto result=pc::bootstrap(read,writable,pWritable,{cm::Owner::externalBegin,true},writes,programs,registers,attempts);
        if(result!=pc::Status::applied)return result==pc::Status::capacity?Status::capacity:result==pc::Status::missingMemory?Status::missingMemory:Status::invalidState;
        for(std::size_t i=0;i<programs.writes.size();++i){const auto& entry=*programs.writes.at(i);if(!writes.stage(*cm::Owner::key(Area::p,entry.address),entry.value))return Status::capacity;}
        if(memory_.publish(writes)!=cm::Status::applied)return Status::invalidState;
        return refreshManager()?Status::applied:Status::invalidState;
    }
    // Concrete cold control/part leaf initializers from P4F0F9. These stores
    // do not replace the other dispatcher calls or assert complete boot.
    Status initializeControlLeaves()noexcept{
        if(!loaded_)return Status::unprepared;
        wave_cache::Writes writes;
        const auto put=[&](Area area,unsigned at,Word v){return writes.stage(*cm::Owner::key(area,at),v);};
        for(unsigned i=0;i<controlClearWords;++i)if(!put(Area::y,controlClearBase+i,0))return Status::capacity; //51B0B
        for(auto s:std::array<cm::Seed,20>{{{Area::x,0xc2e,0x80000},{Area::x,0xc1a,0x334},{Area::x,0xc22,0x334},{Area::x,0xc2a,0x334},{Area::x,0x7c,-65536},{Area::y,0x7c,-262144},{Area::x,0x49237,0x50},{Area::x,0x49236,1},{Area::x,0x80,0},{Area::x,0xd58,0},{Area::x,0xcd7,0xce1},{Area::y,0xcd7,0xce1},{Area::x,0xcda,0},{Area::x,0xc87,0x334},{Area::x,0xcd3,0},{Area::x,0x49940,0},{Area::x,0x49941,0},{Area::x,0x4994b,0},{Area::x,0x4994f,0},{Area::x,0x4994e,0}}})if(!put(s.area,s.address,s.value))return Status::capacity;
        //51DC1 exact Single matrix lists. P1D6 gives R4=R1=C40.
        if(!put(Area::y,2,-65536))return Status::capacity;
        for(unsigned i=0;i<20;++i)if(!put(Area::x,0x481ab+i,0))return Status::capacity;
        unsigned part=0xc40;
        for(unsigned i=0;i<3;++i){if(!put(Area::x,part+0xb3,0)||!put(Area::y,part+0xb3,0))return Status::capacity;++part;if(!put(Area::x,part+0xb3,0))return Status::capacity;++part;}
        for(unsigned i=0;i<2;++i){if(!put(Area::y,part+0xb3,0))return Status::capacity;++part;}
        for(unsigned i=0;i<3;++i){if(!put(Area::x,part+0xb3,0)||!put(Area::y,part+0xb3,0))return Status::capacity;++part;if(!put(Area::x,part+0xb3,0))return Status::capacity;++part;}
        for(unsigned i=0;i<20;++i,++part)if(!put(Area::x,part+0xb3,0)||!put(Area::y,part+0xb3,Word(i*3)))return Status::capacity;
        for(unsigned i=0;i<20;++i){if(!put(Area::x,part+0xb3,0x481c0)||!put(Area::y,part+0xb3,0))return Status::capacity;++part;if(!put(Area::x,part+0xb3,0)||!put(Area::y,part+0xb3,1))return Status::capacity;++part;if(!put(Area::x,part+0xb3,0))return Status::capacity;++part;}
        //50C89: short #80 is signed24 -800000; MPY minus with
        // immediate shift13 transfers high24=400, qualified in original.
        if(!put(Area::y,0xb48,0x400))return Status::capacity;
        for(unsigned i=0;i<64;++i)if(!put(Area::x,0x4c000+i,0))return Status::capacity;
        for(unsigned i=0;i<=0x50;++i)if(!put(Area::x,0x49a61+i,0))return Status::capacity;
        return memory_.publish(writes)==cm::Status::applied?Status::applied:Status::invalidState;
    }
    // P52F46: replicate both prototype banks into all55 physical voice
    // contexts, then connect each context's actual scalar-vector storage.
    Status initializeVoiceTemplates()noexcept{
        if(!loaded_)return Status::unprepared;wave_cache::Writes writes;
        const auto get=[&](Area area,unsigned at)->std::optional<Word>{const auto key=cm::Owner::key(area,at);if(!key)return {};if(const auto value=writes.latest(*key))return value;return memory_.read(area,at);};
        const auto put=[&](Area area,unsigned at,Word value){const auto key=cm::Owner::key(area,at);return key&&writes.stage(*key,value);};
        for(unsigned i=0;i<50;++i)for(auto area:{Area::x,Area::y}){const auto value=get(area,0x50+i);if(!value)return Status::missingMemory;for(unsigned voice=1;voice<55;++voice)if(!put(area,0x50+i+50*voice,*value))return Status::capacity;}
        for(unsigned i=0;i<59;++i){const auto value=get(Area::x,0x45c80+i);if(!value)return Status::missingMemory;for(unsigned voice=1;voice<55;++voice)if(!put(Area::x,0x45c80+i+59*voice,*value))return Status::capacity;}
        for(unsigned voice=0;voice<55;++voice)if(!put(Area::x,0x50+50*voice+0x2b,Word(0x45c80+59*voice))||!put(Area::x,0x45c80+59*voice+0x32,Word(0x50+50*voice)))return Status::capacity;
        return publish(writes);
    }
    struct PartBootstrapContext {
        // Original entry hardware stack, bottom first. Cold PD0C→51F8F→
        //4F0F9→56287 has these two authenticated return PCs. A direct original
        // qualification wrapper supplies its own real entry PC instead.
        std::array<Word,12> returnPCs{{0x51ffe,0x4f126}};
        unsigned count=2;Word previousLA=0;
        canonical_control::CallbackRegisters snapshotRegisters;
        bool valid()const noexcept{if(!snapshotRegisters.m4||!snapshotRegisters.m5)return false;for(const auto* value:{&snapshotRegisters.r3,&snapshotRegisters.r6,&snapshotRegisters.m0,&snapshotRegisters.m1,&snapshotRegisters.m4,&snapshotRegisters.m5,&snapshotRegisters.m6})if(*value&&!rc::word(**value))return false;if(count>11||!rc::word(previousLA))return false;for(unsigned i=0;i<count;++i)if(!rc::word(returnPCs[i]))return false;return true;}
    };
    // P56287 and its real cold P5432C/P5423A/P542AA/P561EC/P54342
    // descendants. All16queued descriptors retain their allocation chains.
    // Actual receiver defaults run before this entry; no parameter recipe or
    // captured node graph is substituted. The overload with a concrete receiver
    // also services actual pending rows; the cold overload rejects any active
    // row requiring an unavailable receiver. Both use the same snapshot owner.
    Status initializeParts(const PartBootstrapContext& context)noexcept{
        canonical_control::Receiver receiver;return initializeParts(context,receiver);
    }
    Status initializeParts(const PartBootstrapContext& context,const canonical_control::Receiver& receiver)noexcept{
        if(!heapReady_||!context.valid())return Status::invalidState;
        const auto get=[&](unsigned at){return memory_.read(Area::x,at);};
        const auto put=[&](unsigned at,Word value){return memory_.write(Area::x,at,value)==cm::Status::applied;};
        const auto copy=[&](Area from,unsigned source,Area to,unsigned target,unsigned count)->bool{for(unsigned i=0;i<count;++i){const auto value=memory_.read(from,source+i);if(!value||memory_.write(to,target+i,*value)!=cm::Status::applied)return false;}return true;};
        const auto linked=[&](Word count,unsigned chain,Word& result)->Status{
            source_bindings::Journal writes;const auto read=[&](unsigned at){return readDsp(Area::x,at);};const auto writable=[&](unsigned at){return this->writable(at);};const auto allocated=allocateLinked(count,chain,read,writable,writes);if(!allocated)return Status::exhausted;const auto status=publish(writes);if(status==Status::applied)result=*allocated;return status;
        };
        const auto saved=get(0x55fd7);if(!saved)return Status::missingMemory;unsigned flat=rc::address(*saved);
        if(!flat){flat=0x55d05;if(!put(0x55fd7,Word(flat))||!copy(Area::x,0xc00,Area::x,flat,0x169)||!copy(Area::y,0xc00,Area::x,flat+0x169,0x169)||!copy(Area::x,0x50,Area::x,0xb59,50)||!copy(Area::y,0x50,Area::y,0xb59,50))return Status::missingMemory;}
        if(!put(0,Word(flat+0x40))||memory_.write(Area::y,0,Word(program_context::partY(flat+0x40)))!=cm::Status::applied||!put(0x55fd8,0))return Status::invalidState;
        for(unsigned i=0;i<16;++i)if(!put(0x48469+i,Word(flat+0x40)))return Status::invalidState;
        if(!put(0x54136,0x100000))return Status::invalidState;
        for(unsigned part=0;part<16;++part){
            for(unsigned i=0;i<0x3f;++i)if(!put(0x1f38+i,0))return Status::invalidState;
            Word descriptor=0;auto status=linked(0x3f,0x1f4e,descriptor);if(status!=Status::applied)return status;
            if(!put(0x54132,descriptor)||!put(0x54133,descriptor))return Status::invalidState;
            const auto previousPart=get(0);if(!previousPart)return Status::missingMemory;
            for(const auto row:std::array<std::array<unsigned,2>,11>{{{{0x1f76,rc::address(*previousPart)}},{{0x1f3a,0x100000+part}},{{0x1f5c,0x56684}},{{0x1f5e,0x2e}},{{0x1f60,0x55af3}},{{0x1f61,0x55af3}},{{0x1f63,0x56523}},{{0x1f66,0x565ba}},{{0x1f69,0x56525}},{{0x1f6c,0x56522}},{{0x1f57,0x18000}}}})if(!put(row[0],Word(row[1])))return Status::invalidState;
            const auto queued=get(0x5412f),release=get(0x546a5);if(!queued||!release)return Status::missingMemory;
            if(!put(0x1f3b,0x80000)||!put(0x550a3,0x80000)||!put(0x5412f,rc::transfer(std::int64_t(*queued)+1))||!put(0x1f50,*release)||!put(0x1f51,*release))return Status::invalidState;
            Word parameters=0;status=linked(0x2e,0x1f4e,parameters);if(status!=Status::applied)return status;
            if(!put(0x1f5d,parameters)||!put(0x1f5f,rc::transfer(std::int64_t(parameters)-0x56684))||!put(0x561eb,descriptor))return Status::invalidState;
            part_snapshot::Context snapshotContext;snapshotContext.callback=context.snapshotRegisters;snapshotContext.count=context.count+4;snapshotContext.y1=parameters;snapshotContext.y0=0x2e;
            for(unsigned i=0;i<4;++i)snapshotContext.returnPCs[i]=i==0?0x54255:i==1?0x562e5:i==2?0x562b6:context.previousLA;
            for(unsigned i=0;i<context.count;++i)snapshotContext.returnPCs[4+i]=context.returnPCs[context.count-1-i];
            part_snapshot::Journal snapshotWrites;const auto snapshotRead=[&](Space area,unsigned at){return read(area,at);};const auto snapshotWritable=[&](unsigned at){return writable(at);};unsigned current=0x1f38;
            const auto snapshotStatus=part_snapshot::process(0x1f38,snapshotContext,receiver,snapshotRead,snapshotWritable,snapshotWrites,current);
            if(snapshotStatus!=part_snapshot::Status::applied)return snapshotStatus==part_snapshot::Status::capacity?Status::capacity:snapshotStatus==part_snapshot::Status::allocation?Status::exhausted:snapshotStatus==part_snapshot::Status::missingWord?Status::missingMemory:Status::invalidState;
            status=publish(snapshotWrites);if(status!=Status::applied)return status;const unsigned currentY=program_context::partY(current);
            const auto head=get(0x54131);if(!head||!put(0x54131,descriptor)||!put(0x1f39,*head))return Status::missingMemory;if(*head&&!put(rc::address(*head),descriptor))return Status::invalidState;
            if(!copy(Area::x,0x1f38,Area::x,rc::address(descriptor),0x3f)||!copy(Area::x,0x56684,Area::x,rc::address(parameters),0x2e))return Status::missingMemory;
            if(!put(currentY+0x116,Word(0x100000+part))||!put(current+0x116,Word(part<<16))||!put(current+0x115,Word(current))||!put(0x54136,Word(0x100001+part)))return Status::invalidState;
        }
        const auto first=get(0x48469);if(!first)return Status::missingMemory;
        for(auto pair:std::array<std::array<unsigned,2>,4>{{{{0x48468,rc::address(*first)}},{{0x55e5b,0x100000}},{{0x55fc4,0}},{{0x55e6b,0}}}})if(!put(pair[0],Word(pair[1])))return Status::invalidState;
        return Status::applied;
    }
    // Actual P53871 resource dispatcher, including aligned linked buffers.
    // actualR3 is the caller's real preserved R3, not a synthesized register.
    Status initializeResources(unsigned actualR3)noexcept{
        if(!loaded_||heapReady_||actualR3>0xffffff)return Status::invalidState;
        auto result=initializeHeap();if(result!=Status::applied)return result;
        const auto put=[&](unsigned at,Word value){return memory_.write(Area::x,at,value)==cm::Status::applied;};
        Word pointer=0;
        result=allocateAligned(0xffc,0x8f0000,actualR3,pointer);if(result!=Status::applied)return result;
        if(!put(0x6f818,pointer)||!put(0x6f819,pointer))return Status::invalidState;
        //5396A's real eight-record DMA free list. Peripheral enable bits are
        // outside this RAM owner; no completion or IRQ is manufactured.
        if(!put(0x5388f,0x53932))return Status::invalidState;
        for(unsigned i=0;i<7;++i)if(!put(0x53932+7*i,Word(0x53932+7*(i+1))))return Status::invalidState;
        for(unsigned at:{0x53963u,0x5388du,0x5388eu})if(!put(at,0))return Status::invalidState;
        result=allocateAligned(0x7fe,0x8f0000,actualR3,pointer);if(result!=Status::applied)return result;
        if(!put(0x55863,pointer)||!put(0x55864,pointer))return Status::invalidState;
        result=allocateInterval(9,false,pointer);if(result!=Status::applied)return result;if(!put(0x559f9,pointer))return Status::invalidState;
        //5833F preserves read-before-write ordering for mirrored ROM tables.
        for(auto row:std::array<std::array<unsigned,3>,2>{{{{0x58655,0x58653,0x300}},{{0x58bd6,0x58bd4,0x180}}}})for(unsigned i=0;i<row[2];++i){const auto v=memory_.read(Area::x,row[0]+i);if(!v)return Status::missingMemory;if(!put(row[1]-i,*v))return Status::invalidState;}
        for(unsigned i=0;i<100;++i)if(!put(0x5ff2c+2*i,0))return Status::invalidState;
        result=bootstrapCode();if(result!=Status::applied)return result;
        //5435A: actual loader sets part-loop count0. No hypothetical parts.
        for(unsigned at:{0x5412eu,0x5412fu,0x54132u,0x54133u,0x54141u,0x54142u,0x54131u,0x54134u,0x5cc3eu,0x545fbu,0x545fdu,0x54143u,0x54144u,0x548d4u,0x54136u})if(!put(at,0))return Status::invalidState;
        const auto first=memory_.read(Area::x,0x55863);if(!first||!put(0x55864,*first))return Status::missingMemory;
        for(unsigned at:{0x1fb5u,0x1fb6u}){result=allocateInterval(512,false,pointer);if(result!=Status::applied)return result;if(!put(at,pointer))return Status::invalidState;}
        if(!put(0x5c69c,0))return Status::invalidState;
        result=allocateAligned(0xac4,0x8f0000,actualR3,pointer);if(result!=Status::applied)return result;
        return put(0x5f163,pointer)?Status::applied:Status::invalidState;
    }
    // Literal aligned allocatorP5C422, including real header/chain stores and
    // ordered free-row insertion. No zero chain or successful allocation is
    // inferred:8F0000 reads the independently owned OsTIrus cold backing.
    Status allocateAligned(Word count,unsigned chain,unsigned actualR3,Word& result)noexcept{
        if(!heapReady_||count<1||count>0x50741||!writable(chain)||actualR3>0xffffff)return Status::invalidState;
        source_bindings::Journal writes;
        const auto read=[&](unsigned at){return readDsp(Area::x,at);};const auto canWrite=[&](unsigned at){return writable(at);};
        source_bindings::Access<decltype(read),decltype(canWrite)> a(read,canWrite,writes);
        const auto total=a.read(0x53b06),begin=a.read(0x53b03),end=a.read(0x53b04),one=memory_.read(Area::y,0x16);if(!total||!begin||!end||!one||*one!=1)return Status::missingMemory;
        if(!a.write(0x53b07,rc::pointer(actualR3)))return Status::capacity;
        if(std::int64_t(*total)*2<count){result=0;return publish(writes);}
        unsigned alignment=2;while(alignment<unsigned(count))alignment*=2;
        for(unsigned row=rc::address(*end);row>rc::address(*begin);){row-=2;const auto start=a.read(row),size=a.read(row+1);if(!start||!size)return Status::missingMemory;if(*size<count)continue;
            const auto raw=(std::int64_t(*start)+*size-count)&-std::int64_t(alignment);const auto candidate=raw-2;if(candidate<*start)continue;
            const auto prefix=Word(candidate-*start),suffix=Word(std::int64_t(*size)-prefix-count-2);if(!a.write(row+1,prefix))return Status::capacity;
            if(suffix){const auto following=Word(candidate+count+2);if(!prefix){if(!a.write(row,following)||!a.write(row+1,suffix))return Status::capacity;}
                else{const auto limit=a.read(0x53b05);if(!limit)return Status::missingMemory;if(rc::address(*end)+2>rc::address(*limit))return Status::capacity;
                    if(!a.write(0x53b04,rc::transfer(std::int64_t(*end)+2)))return Status::capacity;
                    unsigned cursor=rc::address(*end)-2;
                    for(;;){const auto first=a.read(cursor),words=a.read(cursor+1);if(!first||!words)return Status::missingMemory;if(*first<following){if(!a.write(cursor+2,following)||!a.write(cursor+3,suffix))return Status::capacity;break;}if(!a.write(cursor+2,*first)||!a.write(cursor+3,*words))return Status::capacity;if(cursor<2)return Status::invalidState;cursor-=2;}
                }
            }
            const auto previous=a.read(chain);if(!previous)return Status::missingMemory;
            if(!a.write(chain,Word(candidate))||!a.write(unsigned(candidate),count+2)||!a.write(unsigned(candidate)+1,*previous)||!a.write(0x53b06,rc::transfer(std::int64_t(*total)-count-2)))return Status::capacity;
            const auto published=publish(writes);if(published==Status::applied)result=Word(candidate+2);return published;
        }
        const auto published=publish(writes);if(published==Status::applied)result=0;return published;
    }
    Status allocateInterval(Word count,bool high,Word& result)noexcept{
        if(!heapReady_)return Status::unprepared;auto next=manager_;const auto allocation=rc::allocateInterval(next,count,high);if(allocation.status!=rc::Status::applied)return Status::exhausted;
        source_bindings::Journal writes;if(!stageFree(next,writes))return Status::capacity;const auto published=publish(writes);if(published==Status::applied)result=Word(allocation.first);return published;
    }
    // Kernel/control journal publication leaves allocation metadata coherent.
    template<class Journal> Status publish(const Journal& writes)noexcept{
        if(!loaded_)return Status::unprepared;
        auto physical=writes;physical.clear();
        for(std::size_t i=0;i<writes.size();++i){const auto* v=writes.at(i);if(!v||!rc::word(v->value)||!writable(v->address))return Status::invalidState;if(!invalidScratchAddress(v->address)&&!physical.stage(v->address,v->value))return Status::capacity;}
        auto next=manager_;const auto read=[&](Space area,unsigned at){return memory_.read(area,at);};if(heapReady_&&canonical_resources::forwardManager(read,writes,next)!=wave_cache::Status::applied)return Status::invalidState;
        if(memory_.publish(physical)!=cm::Status::applied)return Status::invalidState;
        for(std::size_t i=0;i<writes.size();++i){const auto& v=*writes.at(i);if(invalidScratchAddress(v.address))invalidScratch_[v.address&0xfffff]=v.value;}
        if(heapReady_)manager_=next;return Status::applied;
    }
    template<class Journal> Status stageDeferChain(unsigned chain,unsigned actualR3,const Journal& preceding,wave_cache::Plan& output)const noexcept{
        if(!heapReady_)return Status::unprepared;auto pending=manager_;const auto read=[&](Space area,unsigned at){return memory_.read(area,at);};
        if(canonical_resources::forwardManager(read,preceding,pending)!=wave_cache::Status::applied)return Status::invalidState;
        const auto result=canonical_resources::stageDeferChain(read,pending,chain,actualR3,preceding,output);
        return result==wave_cache::Status::applied?Status::applied:result==wave_cache::Status::capacity?Status::capacity:result==wave_cache::Status::missingWord?Status::missingMemory:Status::invalidState;
    }
    Status publish(const wave_cache::Plan& plan)noexcept{
        if(!heapReady_||!plan.manager.valid()||plan.manager.heap.data!=manager_.heap.data||plan.manager.heap.base!=manager_.heap.base||plan.manager.heap.count!=manager_.heap.count||plan.manager.heap.coldScratch!=manager_.heap.coldScratch)return Status::invalidState;
        auto writes=plan.writes;if(!stageFree(plan.manager,writes))return Status::capacity;const auto result=publish(writes);if(result==Status::applied){manager_=plan.manager;rebind();}return result;
    }
private:
    static constexpr unsigned heapFirst=rc::heapFirst,heapCount=rc::heapEnd-heapFirst;
    void forget()noexcept{manager_={};allocationReady_=loaded_=heapReady_=false;}
    rc::HeapWords heapView(bool coldScratch)noexcept {
        const auto base=coldScratch?rc::coldScratchPools.front().first:heapFirst;
        const auto count=rc::heapEnd-base;
        return {memory_.initializedSpan(Area::x,base,count),base,count,coldScratch};
    }
    void rebind()noexcept{if(heapReady_)manager_.heap=heapView(manager_.heap.coldScratch);}
    template<class Journal>
    Status publishRuntimeStores(canonical_bus::Peripherals& peripherals,const Journal& writes,rc::State next)noexcept {
        const auto read=[&](Space area,unsigned at){return memory_.read(area,at);};
        if(canonical_resources::forwardManager(read,writes,next)!=wave_cache::Status::applied ||
           canonical_bus::publish(memory_,peripherals,writes)!=canonical_bus::Status::applied)
            return Status::invalidState;
        manager_=next;
        return Status::applied;
    }
    template<class Read> bool gatherManager(rc::State& next,const Read& read)const noexcept{
        const auto both=[&](Space area,unsigned at)->std::optional<Word>{return area==Space::x?read(at):memory_.read(area,at);};return canonical_resources::gatherManager(both,next)==wave_cache::Status::applied;
    }
    bool refreshManager()noexcept{return gatherManager(manager_,[&](unsigned at){return memory_.read(Area::x,at);});}
    template<class Journal> static bool stageFree(const rc::State& manager,Journal& writes)noexcept{
        const auto& f=manager.free;if(!f.valid(manager.heap.coldScratch))return false;
        if(!writes.stage(0x53b03,Word(f.base))||!writes.stage(0x53b04,Word(f.end))||!writes.stage(0x53b05,Word(f.limit))||!writes.stage(0x53b06,f.total))return false;
        for(unsigned i=0;i<f.entries.size();++i)if(!writes.stage(0x53983+2*i,Word(f.entries[i].first))||!writes.stage(0x53984+2*i,f.entries[i].size))return false;return true;
    }
    cm::Owner memory_;std::vector<Word> invalidScratch_;rc::State manager_{};bool allocationReady_=false,loaded_=false,heapReady_=false;
};
} // namespace virion::ti2::canonical_startup
