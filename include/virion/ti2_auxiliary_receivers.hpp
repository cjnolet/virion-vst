#pragma once
#include "ti2_wave_cache_producer.hpp"
#include "ti2_program_context.hpp"
#include <dsp_lab/runtime_fixed_interpolation.hpp>

namespace virion::ti2::auxiliary_receivers {
using Word=wave_cache::Word;using Space=wave_cache::Space;using I=std::int64_t;
using Journal=dsp_lab::runtime::IndexedWriteJournal<Word,unsigned,8192>;
enum class Status {applied,unsupportedCallback,invalidInput,missingWord,capacity};
struct Input {unsigned callback=0,part=0,partY=0,valueAddress=0;Word accumulator=0,y0=0;};
struct ModernStore {unsigned callback=0,address=0;bool expand=false,restoreR1=false;};
inline constexpr std::array<ModernStore,15> modernStores{{
    {0x56c9b,0x566a2},{0x56ca0,0x566a3},{0x56ca5,0x566a4,true,true},
    {0x56cb0,0x566a5},{0x57384,0x56691},{0x5738a,0x56692},
    {0x57390,0x56693},{0x5739d,0x56696},{0x57707,0x5669b},
    {0x56670,0x56687},{0x56675,0x5668c},{0x57cce,0x566a7},
    {0x57cd3,0x566a8},{0x56e47,0x566aa},{0x56e5a,0x566ad}
}};
inline const ModernStore* modernStore(unsigned callback)noexcept {
    for(const auto& store:modernStores)if(store.callback==callback)return &store;return nullptr;
}
// Bare original callback bodies. Unlike CB4, this boundary neither replaces a
// matrix base nor performs working-buffer ingress. Cold P52F6F supplies A/Y0
// and R2 independently; the actual part's X and Y bases can be on-chip.
inline bool supports(unsigned callback)noexcept {
    if(modernStore(callback))return true;
    switch(callback){
    case 0x519af:case 0x519b0:case 0x519b2:case 0x5197f:
    case 0x50978:case 0x5097a:case 0x5097f:case 0x50982:
    case 0x50992:case 0x50995:case 0x50998:case 0x5099f:
    case 0x5368f:case 0x4fc97:case 0x4fbce:case 0x4ff59:
    case 0x4fc48:case 0x4fc4b:case 0x4fc59:case 0x4fc5c:case 0x4fc68:
    case 0x4fc94:case 0x4feff:case 0x4ff02:case 0x4ff0f:case 0x4ff12:
    case 0x4fedf:case 0x4feef:case 0x51914:case 0x51915:
    case 0x519b4:case 0x519b5:case 0x4ff1b:case 0x4ff31:case 0x4ff5c:
    case 0x4f3b9:case 0x4fed3:case 0x4fed9:
    case 0x4fd72:case 0x4fe92:case 0x4ff0b:case 0x4ff0d:
    case 0x4fc56:case 0x4fc65:case 0x4fc2c:case 0x4fc33:
    case 0x4fc50:case 0x4fc53:case 0x4fc5f:case 0x4fc62:case 0x4fb97:
    case 0x4fc3a:case 0x4fc3d:case 0x4fc40:case 0x4fbb0:case 0x4fba4:case 0x4fb9b:
    case 0x4fc6b:case 0x4fc86:case 0x4fc8e:case 0x4fc91:
    case 0x4fe8d:case 0x4fde7:case 0x52226:return true;
    default:return false;
    }
}
inline Word transfer(I value)noexcept {
    return dsp_lab::runtime::floorShiftClampI64x2<24,24>({value,0})[0];
}
inline I endpoint(Word value)noexcept{return value<0x7e0000?I(value):2*I(value)-0x7e0000;}
template<class Read> Status process(const Input& in,const Read& original,Journal& output)noexcept {
    if(!supports(in.callback))return Status::unsupportedCallback;
    if(!wave_cache::word(in.accumulator)||!wave_cache::word(in.y0)||
       in.part>0xbffff||in.partY>0xbffff||in.valueAddress>0xbffff)return Status::invalidInput;
    auto pending=output;Status status=Status::applied;
    const auto read=[&](Space s,unsigned at)->std::optional<Word>{
        if(at>0xbffff)return {};
        if(const auto value=pending.latest(wave_cache::key(s,at)))return value;
        const auto value=original(s,at);return value&&wave_cache::word(*value)?value:std::nullopt;
    };
    const auto store=[&](Space s,unsigned at,Word value){
        if(at>0xbffff){status=Status::invalidInput;return false;}
        if(!pending.stage(wave_cache::key(s,at),value)){status=Status::capacity;return false;}
        return true;
    };
    const auto relative=[&](Space s,int offset,Word value){
        const auto at=I(s==Space::x?in.part:in.partY)+offset;
        if(at<0||at>0xbffff){status=Status::invalidInput;return false;}
        return store(s,unsigned(at),value);
    };
    const auto curve=[&](unsigned base,I coordinate)->std::optional<I>{
        const auto index=dsp_lab::runtime::floorShiftClampI64x2<24,32>({coordinate,0})[0];
        const auto at=I(base)+index;
        if(at<0||at>=0xbffff){status=Status::invalidInput;return {};}
        if(!store(Space::y,0x4847a,Word(in.partY)))return {};
        const auto first=read(Space::y,unsigned(at)),second=read(Space::y,unsigned(at)+1);
        if(!first||!second){status=Status::missingWord;return {};}
        return dsp_lab::runtime::interpolateSigned24Accumulator(*first,*second,
            Word((std::uint64_t(coordinate)&0xffffffu)>>1));
    };
    const auto required=[&](Space s,unsigned at)->std::optional<Word>{
        const auto value=read(s,at);if(!value)status=Status::missingWord;return value;
    };
    const auto clearFilter=[&](bool first){
        const auto count=required(Space::x,0x49236);if(!count)return false;
        // An original DO zero count means65536, outside the actual55-slot
        // physical-voice pool. Startup owns the genuine nonzero high-water.
        if(*count<1||*count>55){status=Status::invalidInput;return false;}
        constexpr unsigned firstOffsets[]{0x16,0x18,0x1a,0x1c,0x1e,0x1f};
        constexpr unsigned secondOffsets[]{0x15,0x17,0x19,0x1b};
        for(unsigned row=0;row<unsigned(*count);++row){
            const auto owner=required(Space::x,0x7c+0x32*row);if(!owner)return false;
            if(unsigned(*owner)!=in.part)continue;
            const unsigned base=0x45c80+0x3b*row;
            if(first){for(auto offset:firstOffsets)if(!store(Space::x,base+offset,0))return false;}
            else {for(auto offset:secondOffsets)if(!store(Space::x,base+offset,0))return false;}
        }
        return true;
    };
    const auto tuneFirst=[&](){
        const auto profile=required(Space::y,in.partY+0x1f),source=required(Space::x,in.part+0x20);
        if(!profile||!source)return false;auto value=*profile;
        if(*source==0xac5){if(value==0x46afd)value=0x46b0f;}
        else if(value==0x46b0f)value=0x46afd;
        return relative(Space::y,0x1f,value);
    };
    if(const auto* modern=modernStore(in.callback)){
        program_context::Selection selected;unsigned offset=0;
        const auto convert=[](program_context::Status s){return s==program_context::Status::capacity?Status::capacity:
            s==program_context::Status::invalidAddress?Status::invalidInput:Status::missingWord;};
        auto selectedStatus=program_context::select24C(in.part,read,pending,selected);
        if(selectedStatus!=program_context::Status::applied)return convert(selectedStatus);
        selectedStatus=program_context::offset124(selected.r1,read,pending,offset);
        if(selectedStatus!=program_context::Status::applied)return convert(selectedStatus);
        if(modern->restoreR1&&!read(Space::y,0x34))return Status::missingWord;
        const unsigned target=(modern->address+offset)&0xffffffu;
        if(!store(Space::x,target,modern->expand?transfer(endpoint(in.y0)*0x1000000):in.y0))return status;
        output=pending;return Status::applied;
    }
    bool accepted=true;
    switch(in.callback){
    case 0x519af:case 0x519b0:break; // Actual shared two-NOP/RTS body.
    case 0x519b2:accepted=store(Space::x,in.valueAddress,in.accumulator);break;
    case 0x519b4:case 0x519b5:{
        // P21E/P1A2 pops the receiver's return frame when bulk is nonzero.
        // The two later stores are then genuinely skipped, not deferred.
        const auto bulk=read(Space::y,0x481a6);if(!bulk)return Status::missingWord;
        if(!*bulk)accepted=store(Space::x,0x482c6,Word(in.part))&&store(Space::x,in.valueAddress,in.accumulator);
        break;
    }
    case 0x5197f:accepted=store(Space::x,0x46ead,in.accumulator);break;
    case 0x50978:accepted=store(Space::x,in.part+0x3e,in.accumulator);break;
    case 0x5097a:accepted=store(Space::y,in.partY+0x3e,transfer(2*I(in.y0)*0x500000));break;
    case 0x5097f:accepted=store(Space::y,in.partY+0x3d,transfer(endpoint(in.accumulator)*0x1000000));break;
    case 0x50992:accepted=store(Space::x,in.part+0x37,transfer(endpoint(in.accumulator)*0x1000000));break;
    case 0x50995:accepted=store(Space::y,in.partY+0x37,transfer(endpoint(in.accumulator)*0x1000000));break;
    case 0x50998:case 0x5099f:{
        // Both ASRs retain the accumulator fraction until the final store.
        const auto bias=in.callback==0x50998?9:81;
        const auto value=dsp_lab::runtime::floorShiftClampI64x2<3,24>({3*I(in.accumulator)+8*I(bias)*65536,0})[0];
        accepted=store(in.callback==0x50998?Space::x:Space::y,
                       (in.callback==0x50998?in.part:in.partY)+0x38,value);break;
    }
    case 0x50982:{
        const auto index=dsp_lab::runtime::floorShiftClampI64x2<16,32>({in.y0,0})[0];
        const auto address=unsigned(std::min<I>(I(0x46d38)+index,0x46d43));
        const auto value=read(Space::y,address);
        if(!value)return Status::missingWord;
        accepted=store(Space::x,in.part+0x3d,*value);break;
    }
    case 0x5368f:accepted=store(Space::y,in.partY+0x117,std::min(in.accumulator,Word(0x50000)));break;
    case 0x4fc97:accepted=relative(Space::y,-2,in.accumulator);break;
    case 0x4fbce:accepted=relative(Space::y,0xf,in.accumulator);break;
    case 0x4fd72:accepted=relative(Space::x,0xf,in.accumulator);break;
    case 0x4fe92:accepted=relative(Space::y,0x13,in.accumulator);break;
    case 0x4ff0b:accepted=relative(Space::x,0x1b,in.accumulator);break;
    case 0x4ff0d:accepted=relative(Space::y,0x1b,in.accumulator);break;
    case 0x4ff59:accepted=relative(Space::y,0x22,in.accumulator);break;
    case 0x4fc48:case 0x4fc4b:{
        const I value=2*(I(in.accumulator)-0x400000)*(in.callback==0x4fc48?1:-1);
        accepted=relative(in.callback==0x4fc48?Space::x:Space::y,-7,transfer(value*0x1000000));break;
    }
    case 0x52226:accepted=store(Space::x,0x48298,in.accumulator);break;
    case 0x4fe8d:case 0x4fde7:{
        const auto expanded=transfer(I(in.accumulator)*(0x1000000+0x20000+0x400));
        const auto value=curve(0x46d05,64*I(expanded));if(!value)return status;
        const auto half=dsp_lab::runtime::detail::floorShiftI64<1>(*value);
        I result=half+I(expanded)*0x800000;
        if(in.callback==0x4fe8d){
            // P23D transfers A to B through a signed24 word, discarding A0.
            const I b=I(transfer(*value))*0x1000000;
            const auto bHalf=dsp_lab::runtime::detail::floorShiftI64<1>(b);
            result=I(expanded)*0x400000+bHalf+dsp_lab::runtime::detail::floorShiftI64<1>(bHalf);
            result=dsp_lab::runtime::detail::floorShiftI64<3>(result);
        }
        accepted=relative(Space::x,in.callback==0x4fe8d?0x13:0x12,transfer(result));break;
    }
    case 0x4fc6b:{
        // The out-of-range positive selector repeats the real zero-selector body.
        const auto selector=in.accumulator>0x60000?Word(0):in.accumulator;
        const auto index=dsp_lab::runtime::detail::floorShiftI64<16>(selector);
        if(selector<0x40000){
            const auto value=required(Space::x,unsigned(I(0x46abc)+index));if(!value)return status;
            accepted=relative(Space::x,9,*value)&&relative(Space::y,9,0);
        }else{
            const auto value=required(Space::y,unsigned(I(0x51f8c)+index-4));if(!value)return status;
            accepted=relative(Space::x,9,0x6bf)&&relative(Space::y,9,*value);
        }break;
    }
    case 0x4fc86:{
        const auto expanded=transfer(endpoint(in.accumulator)*0x1000000);
        if(!relative(Space::y,-12,expanded))return status;
        const auto value=curve(0x46ab7,8*I(expanded));if(!value)return status;
        accepted=relative(Space::x,10,transfer(*value));break;
    }
    case 0x4fc8e:case 0x4fc91:{
        const auto value=curve(0x4847d,16*I(transfer(endpoint(in.accumulator)*0x1000000)));if(!value)return status;
        accepted=relative(in.callback==0x4fc91?Space::x:Space::y,in.callback==0x4fc91?11:10,transfer(*value));break;
    }
    case 0x4fb97:accepted=store(Space::y,0x46a75,transfer(2*(endpoint(in.accumulator)-0x400000)*0x1000000));break;
    case 0x4fc50:case 0x4fc53:case 0x4fc5f:case 0x4fc62:{
        // P1B9 retains A0 through both immediate fractional MACs.
        const auto value=transfer(I(in.accumulator)*(0x1000000+0x20000+0x400));
        const bool x=in.callback==0x4fc50||in.callback==0x4fc5f;
        accepted=relative(x?Space::x:Space::y,in.callback==0x4fc50||in.callback==0x4fc53?1:6,value);break;
    }
    case 0x4fc3a:case 0x4fc3d:case 0x4fc40:{
        const auto value=curve(0x46a91,32*I(transfer(endpoint(in.accumulator)*0x1000000)));if(!value)return status;
        accepted=relative(in.callback==0x4fc3d?Space::x:Space::y,in.callback==0x4fc3a?2:-6,transfer(*value));break;
    }
    case 0x4fbb0:case 0x4fba4:case 0x4fb9b:{
        const bool coupled=in.callback==0x4fb9b;
        if(coupled&&!relative(Space::x,0x10,transfer(2*(I(in.accumulator)-0x400000)*0x1000000)))return status;
        const auto value=curve(in.callback==0x4fbb0?0x46a88:0x46a7f,16*I(coupled?in.accumulator:in.y0));if(!value)return status;
        const auto result=in.callback==0x4fba4?dsp_lab::runtime::detail::floorShiftI64<1>(*value):*value;
        accepted=relative(in.callback==0x4fbb0?Space::x:Space::y,in.callback==0x4fbb0?-12:coupled?-10:-8,transfer(result));break;
    }
    case 0x4fc2c:case 0x4fc33:{
        const auto value=transfer((2*(endpoint(in.accumulator)-0x400000)-0x400000)*0x200000);
        accepted=relative(Space::y,in.callback==0x4fc2c?-4:-3,value);break;
    }
    case 0x4fc56:case 0x4fc65:case 0x4fc59:case 0x4fc5c:case 0x4fc68:{
        const auto value=transfer(2*(endpoint(in.accumulator)-0x400000)*0x1000000);
        const bool x=in.callback==0x4fc59||in.callback==0x4fc56||in.callback==0x4fc65;
        const int offset=in.callback==0x4fc56?2:(in.callback==0x4fc65||in.callback==0x4fc68)?7:3;
        accepted=relative(x?Space::x:Space::y,offset,value);break;
    }
    case 0x4fc94:case 0x4feff:case 0x4ff02:case 0x4ff0f:case 0x4ff12:{
        const bool velocity=in.callback==0x4feff||in.callback==0x4ff02;
        const unsigned base=velocity?0x48486:0x4847d;
        const auto value=curve(base,16*I(transfer(endpoint(in.accumulator)*0x1000000)));if(!value)return status;
        const auto space=in.callback==0x4feff||in.callback==0x4ff0f?Space::x:Space::y;
        const int offset=in.callback==0x4fc94?0xb:velocity?0x19:0x1c;
        accepted=relative(space,offset,transfer(*value));break;
    }
    case 0x4fedf:case 0x4feef:{
        const auto space=in.callback==0x4fedf?Space::x:Space::y;
        const auto previous=read(space,(space==Space::x?in.part:in.partY)+0x18);
        if(!previous)return Status::missingWord;
        const I magnitude=*previous<0?-I(*previous):I(*previous);
        accepted=relative(space,0x18,transfer((in.accumulator?magnitude:-magnitude)*0x1000000));break;
    }
    case 0x51914:case 0x51915:{
        const auto previous=read(Space::x,in.part+0x9f);if(!previous)return Status::missingWord;
        if(!(unsigned(*previous)&0xff0000u))accepted=relative(Space::x,0x9f,2);break;
    }
    case 0x4f3b9:{
        const I changed=I(in.accumulator)-(in.accumulator?65536:0);
        if(!relative(Space::y,0x32,transfer(changed*0x1000000)))return status;
        // The predicated SUB preserves the earlier TST condition codes.
        // Raw1 therefore still performs the first selector-table read.
        if(in.accumulator){
            const auto coordinate=transfer(changed*0x1000000);
            const auto index=dsp_lab::runtime::floorShiftClampI64x2<16,32>({coordinate,0})[0];
            const auto value=required(Space::y,unsigned(I(0x51f8c)+index));if(!value)return status;
            accepted=relative(Space::y,0x32,coordinate>0x20000?0:*value);
        }
        break;
    }
    case 0x4fed3:case 0x4fed9:{
        const bool first=in.callback==0x4fed3;
        if(!relative(first?Space::x:Space::y,0x17,in.y0))return status;
        const auto revision=required(Space::x,0x55fe4),center=required(Space::y,in.partY+0x22),
            transpose=required(Space::x,in.part-8),count=required(Space::x,0x49236);
        if(!revision||!center||!transpose||!count)return status;
        if(*count<0||*count>55)return Status::invalidInput;
        if(!store(Space::x,0x55fe4,transfer((I(*revision)+0x201)*0x1000000)))return status;
        const auto centered=transfer((endpoint(in.y0)-0x400000)*0x1000000);
        const auto coefficient=transfer(4*I(centered)*0x44a000);
        const auto offset=transfer(I(*center)*0x1000000-I(*transpose)*8388608);
        // P4FFB9's fractional MPY and ASL24 form the literal scan endpoint.
        for(unsigned row=0;row<2*unsigned(*count);++row){
            const auto owner=required(Space::x,0x7c+0x32*row);if(!owner)return status;
            if(unsigned(*owner)!=in.part)continue;
            const auto note=required(Space::x,0x7e +0x32*row);if(!note)return status;
            const auto distance=transfer((I(*note)-offset)*0x1000000);
            if(!store(Space::y,0x45c80+0x3b*row+(first?0x14:0x12),transfer(4*I(coefficient)*distance)))return status;
        }
        accepted=relative(Space::y,first?0x14:0x15,coefficient);break;
    }
    case 0x4ff1b:case 0x4ff31:{
        const bool first=in.callback==0x4ff1b;const unsigned base=first?0x46adc:0x46aec,upper=first?0x46ae3:0x46aef;
        const auto index=dsp_lab::runtime::floorShiftClampI64x2<16,32>({in.y0,0})[0];
        const unsigned row=unsigned(std::min<I>(I(base)+index,upper));
        if(first&&!relative(Space::y,0x1d,in.y0))return status;
        const int field=first?0x1f:0x21;
        const auto previous=required(Space::x,in.part+unsigned(field)),selected=required(Space::y,row);
        if(!previous||!selected)return status;if(*previous==*selected)break;
        if(!relative(Space::x,field,*selected))return status;
        const auto profile=required(Space::y,row+(first?8:4));if(!profile)return status;
        if(!relative(Space::y,field,*profile))return status;
        accepted=(!first||tuneFirst())&&clearFilter(first);break;
    }
    case 0x4ff5c:{
        if(in.y0<0)return Status::invalidInput;
        const unsigned row=0x46ad0+((unsigned(in.y0)>>16)&3u);
        const auto previous=required(Space::x,in.part+0x20),selected=required(Space::y,row);
        if(!previous||!selected)return status;if(*previous==*selected)break;
        if(!relative(Space::x,0x20,*selected))return status;
        const auto second=required(Space::y,row+4),profile=required(Space::y,row+8);
        if(!second||!profile)return status;
        accepted=relative(Space::x,0x22,*second)&&relative(Space::y,0x20,*profile)&&
            tuneFirst()&&clearFilter(true)&&clearFilter(false);break;
    }
    default:return Status::unsupportedCallback;
    }
    if(!accepted)return status;
    output=pending;return Status::applied;
}
} // namespace virion::ti2::auxiliary_receivers
