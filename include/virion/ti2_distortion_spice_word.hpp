#pragma once
#include "ti2_distortion_common_word.hpp"

namespace virion::ti2::distortion_spice_word {
namespace c=distortion_classic_word;
namespace rt=dsp_lab::runtime;
using Word=c::Word;
inline constexpr bool selector(unsigned s)noexcept{return s>=20&&s<=25;}
// Actual shared Y555FF..Y55862 neighborhood, including instruction/template
// words reached by extreme fractional lookup coordinates. Unknown cells are
// explicit and are never substituted with a reset-image zero.
struct Resources {
 static constexpr unsigned base=0x555ff,count=0x55863-base;
 std::array<Word,count> words{};
 std::array<std::uint8_t,count> known{};
 std::array<Word,3> wideRecord{};
 static constexpr unsigned byteSize=32+4*count+9;
 bool valid()const noexcept {
  for(unsigned i=0;i<count;++i)if(!character::sampleWord(words[i])||known[i]>1||(!known[i]&&words[i]))return false;
  for(auto w:wideRecord)if(!character::sampleWord(w))return false;
  return true;
 }
 static std::optional<Resources> parse(const std::uint8_t* data,std::size_t size)noexcept {
  if(!data||size!=byteSize)return {};
  constexpr std::array<unsigned,8> header{{0x50534456,1,base,count,0x56c09,20,25,0x5581f}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(data,32,i,{4,32,dsp_lab::ByteOrder::little})!=header[i])return {};
  Resources r;for(unsigned i=0;i<count;++i){r.words[i]=Word(dsp_lab::read_signed_word(data+32,3*count,i,{3,24,dsp_lab::ByteOrder::little}));r.known[i]=data[32+3*count+i];}
  for(unsigned i=0;i<3;++i)r.wideRecord[i]=Word(dsp_lab::read_signed_word(data+32+4*count,9,i,{3,24,dsp_lab::ByteOrder::little}));
  if(!r.valid())return {};return r;
 }
 std::optional<Word> at(std::int64_t address)const noexcept {
  if(address<base||address>=base+count||!known[unsigned(address-base)])return {};
  return words[unsigned(address-base)];
 }
};
// Original P5BA4C. Y16 is the actual callback offset, not inferred from a
// selector or nominal sample rate. Both addressed cells must be published.
inline std::optional<Word> lookup(const Resources& r,unsigned table,Word input,Word offset)noexcept {
 if(!r.valid())return {};
 const auto slope=r.at(table);if(!slope||!character::sampleWord(input)||!character::sampleWord(offset))return {};
 const auto minimum=(std::int64_t(table)+offset)*c::unit;
 const auto phase=std::max(minimum,minimum+2*std::int64_t(input)* *slope);
 const auto address=rt::detail::floorShiftI64<24>(phase);
 const auto first=r.at(address),second=r.at(address+1);if(!first||!second)return {};
 return c::transfer(rt::interpolateSigned24Accumulator(*first,*second,Word((std::uint64_t(phase)&0xffffffu)>>1)));
}
inline std::optional<character::FirstOrderCoefficients> firstOrder(const c::ControlResources& r,Word cutoff,Word gain,Word rate,bool highpass)noexcept {
 if(!r.valid()||!character::sampleWord(cutoff)||!character::sampleWord(gain)||!character::sampleWord(rate))return {};
 const auto coordinate=std::max<Word>(0,c::transfer((std::int64_t(cutoff)+rate)*c::unit));
 const unsigned at=unsigned(coordinate)/65536;const auto f=Word((unsigned(coordinate)%65536)*128);
 const auto a=c::rounded(rt::interpolateSigned24Accumulator(r.firstOrder.curve[at],r.firstOrder.curve[at+1],f));
 const auto b=c::rounded(rt::interpolateSigned24Accumulator(r.firstOrder.curve[at+129],r.firstOrder.curve[at+130],f));
 const auto feed=c::transfer(2*std::int64_t(highpass?a:b)*gain);
 return character::FirstOrderCoefficients{feed,highpass?c::transfer(-2*std::int64_t(a)*gain):feed,c::transfer((std::int64_t(a)-b)*c::unit)};
}
inline std::optional<c::CommonControls> nonlinearControls(const Resources& resource,const c::ControlResources& r,unsigned s,Word drive,Word offset,Word coordinate)noexcept {
 if(!resource.valid()||!selector(s))return {};
 c::CommonResources proxy;
 // These record words are authenticated by the private extractor. Wide shares
 // its original record; Mint/Curry/Saffron use the distinct55860 record.
 proxy.record[0]=resource.wideRecord;
 for(unsigned i=0;i<3;++i){const auto w=resource.at(0x55860+i);if(!w)return {};proxy.record[1][i]=*w;}
 return c::commonControls(r,proxy,s>=23?12:13,drive,offset,coordinate);
}
inline std::optional<Word> nonlinear(const Resources& r,unsigned s,c::CommonControls controls,Word input)noexcept {
 if(!selector(s)||!r.valid())return {};
 if(s>=23){c::CommonResources proxy;return c::commonTransfer(proxy,12,controls,input);}
 if(!character::sampleWord(input)||!character::sampleWord(controls.drive)||!character::sampleWord(controls.gain))return {};
 if(c::commonOverflow(controls,13)){input=c::transfer(std::int64_t(input)*128*c::unit);controls.drive=Word(rt::detail::floorShiftI64<7>(controls.drive));}
 const auto acc=2*std::int64_t(controls.drive)*input;
 const auto scaled=c::transfer(dsp_lab::sign_extend(std::uint64_t(acc*32768)&0xffffffffffffffULL,56));
 const auto center=r.at(0x55860),slope=r.at(0x55861);if(!center||!slope)return {};
 const auto phase=std::int64_t(*center)*c::unit+2*std::int64_t(*slope)*scaled;
 const auto address=rt::detail::floorShiftI64<24>(phase);const auto a=r.at(address),b=r.at(address+1);if(!a||!b)return {};
 const auto shaped=c::transfer(rt::interpolateSigned24Accumulator(*a,*b,Word((std::uint64_t(phase)&0xffffffu)>>1)));
 return c::transfer(2*std::int64_t(shaped)*controls.gain);
}
struct Sources {Word drive=0,tone=0,unity=0,rate=0,lookupOffset=0,controlOffset=0,controlCoordinate=0;};
struct Coefficients {
 std::array<character::FirstOrderCoefficients,6> first{};
 character::BiquadCoefficients band{};
 c::CommonControls nonlinear{};
};
inline std::optional<Coefficients> produce(const Resources& r,const c::ControlResources& controls,unsigned s,Sources source)noexcept {
 if(!selector(s)||!r.valid())return {};
 for(auto w:{source.drive,source.tone,source.unity,source.rate,source.lookupOffset,source.controlOffset,source.controlCoordinate})if(!character::sampleWord(w))return {};
 Coefficients out;const auto nc=nonlinearControls(r,controls,s,source.drive,source.controlOffset,source.controlCoordinate);if(!nc)return {};out.nonlinear=*nc;
 const auto fixed=[&](unsigned address){return r.at(address);};
 const auto table=[&](unsigned address,Word value){return lookup(r,address,value,source.lookupOffset);};
 const auto fo=[&](unsigned index,std::optional<Word> cutoff,std::optional<Word> gain,bool hp=false){if(!cutoff||!gain)return false;const auto c=firstOrder(controls,*cutoff,*gain,source.rate,hp);if(!c)return false;out.first[index]=*c;return true;};
 const auto treble=[&](unsigned index,std::optional<Word> value){if(!value)return false;const auto c=c::trebleCoefficients(controls,*value,source.rate);if(!c)return false;out.first[index]=*c;return true;};
 const auto tone2=c::transfer(2*std::int64_t(source.tone)*c::unit);
 if(s==20){
  const auto tone=table(0x55608,tone2);
  if(!treble(0,fixed(0x555ff))||!fo(1,fixed(0x55600),source.unity)||!fo(2,tone,source.unity)||!fo(3,fixed(0x55601),source.unity,true))return {};
 }else if(s==21){
  if(!treble(0,table(0x5565a,source.drive))||!fo(1,fixed(0x55652),source.unity)||!fo(2,fixed(0x55653),source.unity,true))return {};
 }else if(s==22){
  if(!treble(0,fixed(0x55696))||!fo(1,fixed(0x55697),table(0x556a3,source.tone))||!fo(2,fixed(0x55698),table(0x556a9,source.tone),true)||!fo(3,fixed(0x5569b),fixed(0x5569c)))return {};
 }else if(s==23){
  if(!fo(0,fixed(0x556f3),source.unity)||!fo(1,fixed(0x556f4),source.unity,true)||!fo(2,fixed(0x556f5),table(0x556ff,source.tone))||!fo(3,fixed(0x556f6),table(0x55705,source.tone),true)||!fo(4,fixed(0x556f7),fixed(0x556f8)))return {};
 }else if(s==24){
  if(!treble(0,table(0x5576a,source.drive))||!fo(1,table(0x55770,tone2),source.unity))return {};
  const auto f=fixed(0x5575b),q=table(0x55764,source.drive);if(!f||!q)return {};
  const auto d=ti2_filterbank::denominator(*f,*q,source.unity,source.rate,controls.denominator);if(!d)return {};
  const auto a=c::transfer(std::int64_t(source.unity)*(std::int64_t(0x400000)+d->f2));
  out.band={a,0,c::transfer(-std::int64_t(source.unity)*(std::int64_t(0x400000)+d->f2)),d->f1,d->f2};
 }else if(!fo(0,fixed(0x557b9),source.unity))return {};
 return out;
}
} // namespace virion::ti2::distortion_spice_word
