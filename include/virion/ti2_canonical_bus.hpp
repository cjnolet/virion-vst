#pragma once
#include "ti2_canonical_memory.hpp"
#include <array>

namespace virion::ti2::canonical_bus {
using Word=canonical_memory::Word;using Space=wave_cache::Space;
enum class Status {applied,unprepared,invalidAddress,invalidWord};
// DSP internal I/O belongs to the selected X/Y peripheral bank. Unlike
// external P/X/Y RAM, identical X/Y I/O addresses are different physical words.
inline constexpr unsigned peripheralBegin=0xffff80,peripheralEnd=0x1000000;
inline std::optional<unsigned> key(Space space,unsigned address)noexcept {
 if(unsigned(space)>1||address>=peripheralEnd)return {};
 if(address>=peripheralBegin)return (unsigned(space)<<24)|address;
 return canonical_memory::Owner::key(canonical_memory::Area(unsigned(space)),address);
}
struct Seed {Space space=Space::x;unsigned address=peripheralBegin;Word value=0;};
// Actual peripheral state, supplied by authenticated startup/readback. No
// register is inferred from C++ value initialization, including TX control.
// Preparation may replace an existing snapshot; processing never allocates.
class Peripherals final {
public:
 Status prepareActual(const Seed* records,std::size_t count)noexcept {
  if(!records&&count)return Status::invalidAddress;
  Peripherals next;next.prepared_=true;
  for(std::size_t i=0;i<count;++i){
   if(unsigned(records[i].space)>1||records[i].address<peripheralBegin||records[i].address>=peripheralEnd)return Status::invalidAddress;
   if(!wave_cache::word(records[i].value))return Status::invalidWord;
   next.store((unsigned(records[i].space)<<24)|records[i].address,records[i].value);
  }
  *this=next;return Status::applied;
 }
 bool prepared()const noexcept{return prepared_;}
 std::optional<Word> read(Space space,unsigned address)const noexcept {
  const auto mapped=canonical_bus::key(space,address);return mapped?readKey(*mapped):std::nullopt;
 }
 std::optional<Word> readKey(unsigned address)const noexcept {
  const auto at=index(address);if(!prepared_||!at||!(present_[*at/64]&(std::uint64_t{1}<<(*at%64))))return {};
  return words_[*at];
 }
 bool writableKey(unsigned address)const noexcept{return prepared_&&index(address).has_value();}
 Status writeKey(unsigned address,Word value)noexcept {
  if(!prepared_)return Status::unprepared;if(!index(address))return Status::invalidAddress;if(!wave_cache::word(value))return Status::invalidWord;
  store(address,value);return Status::applied;
 }
private:
 static std::optional<unsigned> index(unsigned address)noexcept {
  const unsigned area=address>>24,at=address&0xffffffu;
  if(area>1||at<peripheralBegin)return {};return area*128+at-peripheralBegin;
 }
 void store(unsigned address,Word value)noexcept {
  const unsigned at=*index(address);words_[at]=value;present_[at/64]|=std::uint64_t{1}<<(at%64);
 }
 std::array<Word,256> words_{};std::array<std::uint64_t,4> present_{};bool prepared_=false;
};
// Borrowed read view. Its two owners and journals must outlive the call; no
// owner reset/move/prepare may occur during a visit. Unknown RAM and I/O remain
// unknown. No host MIDI delivery or hardware access is performed here.
struct ReadView {
 const canonical_memory::Owner* memory=nullptr;const Peripherals* peripherals=nullptr;
 std::optional<Word> operator()(Space space,unsigned address)const noexcept {
  const auto mapped=canonical_bus::key(space,address);if(!mapped)return {};
  if(address>=peripheralBegin)return peripherals?peripherals->readKey(*mapped):std::nullopt;
  return memory?memory->readKey(*mapped):std::nullopt;
 }
};
// Validate the complete mixed journal before either owner changes. This
// publication retains actual append order and external RAM aliasing. A write
// may define a previously unknown register; read/modify/write kernels must
// first read the actual value through ReadView.
template<class WriteJournal>Status publish(canonical_memory::Owner& memory,Peripherals& peripherals,const WriteJournal& journal)noexcept {
 for(std::size_t i=0;i<journal.size();++i){
  const auto* entry=journal.at(i);if(!entry)return Status::invalidAddress;
  if(!wave_cache::word(entry->value))return Status::invalidWord;
  const auto address=entry->address&0xffffffu;
  if(address>=peripheralBegin){if(!peripherals.writableKey(entry->address))return peripherals.prepared()?Status::invalidAddress:Status::unprepared;}
  else if(!memory.writableKey(entry->address))return memory.prepared()?Status::invalidAddress:Status::unprepared;
 }
 for(std::size_t i=0;i<journal.size();++i){
  const auto& entry=*journal.at(i);
  if((entry.address&0xffffffu)>=peripheralBegin){if(peripherals.writeKey(entry.address,entry.value)!=Status::applied)return Status::invalidAddress;}
  else if(memory.write(canonical_memory::Area(entry.address>>24),entry.address&0xffffffu,entry.value)!=canonical_memory::Status::applied)return Status::invalidAddress;
 }
 return Status::applied;
}
} // namespace virion::ti2::canonical_bus
