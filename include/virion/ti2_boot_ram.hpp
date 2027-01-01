#pragma once
#include "ti2_canonical_memory.hpp"
#include "ti2_shared_noise_owner.hpp"
namespace virion::ti2::boot_ram {
using Area=canonical_memory::Area;using Word=wave_cache::Word;using Journal=wave_cache::Writes;
enum class Core {master,slave};
enum class Status {applied,invalidInput,missingWord,capacity};
inline constexpr std::array<canonical_memory::Seed,4> hostSetupStores{{
    {Area::x,0x29,0x4c800},{Area::x,0x2a,0x4c800},
    {Area::x,0x482c0,0x101},{Area::x,0x482be,0},
}};
inline constexpr std::array<canonical_memory::Seed,10> controlDefaultStores{{
    {Area::x,0xc2e,0x80000},{Area::x,0xc1a,0x334},{Area::x,0xc22,0x334},{Area::x,0xc2a,0x334},
    {Area::x,0x7c,-65536},{Area::y,0x7c,-262144},{Area::x,0x49237,0x50},{Area::x,0x49236,1},
    {Area::x,0x80,0},{Area::x,0xd58,0},
}};
inline constexpr std::array<canonical_memory::Seed,7> lateControlDefaultStores{{
    {Area::x,0xc87,0x334},{Area::x,0xcd3,0},{Area::x,0x49940,0},{Area::x,0x49941,0},
    {Area::x,0x4994b,0},{Area::x,0x4994f,0},{Area::x,0x4994e,0},
}};
// RAM stores of51F8F/51F48/51F4D/51FF8 and523C3/19B. Core is the actual
// OsTIrusHDI08 role written byDspMultiTI, not an inferred processing owner.
// Peripheral programming, external clock readiness and ADC calibration are
// separate: this producer does not fabricate any hardware response.
template<class Read> Status initialize(Core core,const Read& read,Journal& writes)noexcept{
 if(core!=Core::master&&core!=Core::slave)return Status::invalidInput;auto pending=writes;
 const auto put=[&](Area area,unsigned at,Word value){const auto key=canonical_memory::Owner::key(area,at);return key&&pending.stage(*key,value);};
 if(!put(Area::y,0x55247,0x4a000))return Status::capacity;
 for(unsigned i=0;i<0x2000;++i)if(!put(Area::y,0x4a000+i,0))return Status::capacity;
 if(!put(Area::y,0x48293,core==Core::slave?0x8000:0))return Status::capacity;
 if(core==Core::slave){
  if(!put(Area::y,0x55251,0x51f06)||!put(Area::p,0x7e,0xd0d3f))return Status::capacity;
  for(unsigned i=0;i<18;++i){const auto key=*canonical_memory::Owner::key(Area::x,0x51f7a+i);const auto value=pending.latest(key)?pending.latest(key):read(Area::x,0x51f7a+i);if(!value)return Status::missingWord;if(!put(Area::x,0x51f68+i,*value))return Status::capacity;}
 }
 if(!put(Area::x,0x52033,0x52034))return Status::capacity;
 for(const auto& cell:hostSetupStores)if(!put(cell.area,cell.address,cell.value))return Status::capacity;
 writes=pending;return Status::applied;
}
// Actual505D6/5222B buffers, at their real current canonical pointer.
template<class Read> Status initializeInputScratch(const Read& read,Journal& writes)noexcept{
 auto pending=writes;const auto key=*canonical_memory::Owner::key(Area::x,0x1f00);const auto pointer=pending.latest(key)?pending.latest(key):read(Area::x,0x1f00);if(!pointer)return Status::missingWord;const unsigned first=unsigned(*pointer)&0xffffffu;if(first>0xc0000-128)return Status::invalidInput;
 for(unsigned i=0;i<128;++i)if(!pending.stage(*canonical_memory::Owner::key(Area::x,first+i),0)||!pending.stage(*canonical_memory::Owner::key(Area::x,0x4c200+i),0))return Status::capacity;writes=pending;return Status::applied;
}
// Real post-default52F29/4F8B3/4FE94/505D6/5222B/5308D stores.
// actualR5 is the retained caller register spilled/restored by52F8A; preserving
// that exact word avoids inventing a successful prototype scratch context.
template<class Read> Status postDefaults(const Read& read,Word actualR5,Journal& writes)noexcept{
 if(!wave_cache::word(actualR5))return Status::invalidInput;auto pending=writes;
 const auto get=[&](Area area,unsigned at)->std::optional<Word>{const auto key=canonical_memory::Owner::key(area,at);if(!key)return {};if(const auto value=pending.latest(*key))return value;return read(area,at);};
 const auto put=[&](Area area,unsigned at,Word value){const auto key=canonical_memory::Owner::key(area,at);return key&&pending.stage(*key,value);};
 const auto selected=get(Area::x,0x48469);if(!selected)return Status::missingWord;const unsigned part=unsigned(*selected)&0xffffff;if(part>0xc0000-0x117)return Status::invalidInput;
 if(!put(Area::x,part+0x116,0))return Status::capacity;
 for(unsigned voice=0;voice<55;++voice){const auto mode=get(Area::x,part+0xf);if(!mode)return Status::missingWord;Word value=*mode;
  if(!value){const auto pointer=get(Area::y,0x4848f);if(!pointer)return Status::missingWord;const unsigned raw=unsigned(*pointer)&0xffffff,at=raw>0x4849f?0x48490:raw;const auto tuning=get(Area::x,at);if(!tuning)return Status::missingWord;value=*tuning;if(!put(Area::y,0xe,actualR5)||!put(Area::y,0x4848f,Word(at+1)))return Status::capacity;}
  if(!put(Area::x,0x6a+50*voice,value))return Status::capacity;
 }
 for(unsigned i=0;i<64;++i)if(!put(Area::x,0x4c000+i,0))return Status::capacity;
 const auto scratch=initializeInputScratch(read,pending);if(scratch!=Status::applied)return scratch;
 for(unsigned i=0;i<=0x50;++i)if(!put(Area::x,0x49a61+i,0))return Status::capacity;
 writes=pending;return Status::applied;
}
// P922 is already qualified by the shared-noise owner; publish its four real
// cells and Y46AC3 into this same canonical bank, without another RNG owner.
template<class Read> Status randomizeSharedNoise(const Read& read,Journal& writes)noexcept{
 auto pending=writes;std::array<Word,4> cells;
 for(unsigned i=0;i<4;++i){const auto key=*canonical_memory::Owner::key(Area::x,0x4c000+i);const auto value=pending.latest(key)?pending.latest(key):read(Area::x,0x4c000+i);if(!value)return Status::missingWord;cells[i]=*value;}
 const auto result=shared_noise::randomizeFilterSeed(cells);if(!result)return Status::invalidInput;
 for(unsigned i=0;i<4;++i)if(!pending.stage(*canonical_memory::Owner::key(Area::x,0x4c000+i),cells[i]))return Status::capacity;
 if(!pending.stage(*canonical_memory::Owner::key(Area::y,0x46ac3),*result))return Status::capacity;writes=pending;return Status::applied;
}
} // namespace virion::ti2::boot_ram
