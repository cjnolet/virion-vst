#pragma once
#include "ti2_classic_delay.hpp"
#include "ti2_phaser_words.hpp"
#include "ti2_part_control_owner.hpp"
#include <dsp_lab/runtime_fixed_filters.hpp>
namespace virion::ti2::classic_eq_phaser {
using Word=std::int32_t;using I=std::int64_t;namespace rt=dsp_lab::runtime;namespace cd=classic_delay;
using Stereo=cd::Stereo;constexpr I unit=I{1}<<24;
inline bool word(Word v)noexcept{return cd::word(v);}inline Word transfer(I v)noexcept{return cd::transfer(v);}
struct Resources {
 static constexpr unsigned base=0x46b18,count=0x279,byteSize=32+3*(count+6);
 std::array<Word,count> curve{};std::array<std::array<Word,3>,2> mix{};
 bool valid()const noexcept {for(auto w:curve)if(!word(w))return false;for(auto row:mix)for(auto w:row)if(!word(w))return false;return true;}
 std::optional<Word> at(I address)const noexcept {if(address<base||address>=base+count)return {};return curve[unsigned(address-base)];}
 static std::optional<Resources> parse(const std::uint8_t* p,std::size_t n)noexcept {
  if(!p||n!=byteSize)return {};constexpr std::array<unsigned,8> h{{0x50455156,1,base,count,6,0x56388,0x50773,0x509d6}};
  for(unsigned i=0;i<8;++i)if(dsp_lab::read_unsigned_word(p,32,i,{4,32,dsp_lab::ByteOrder::little})!=h[i])return {};
  Resources r;unsigned i=0;const auto get=[&](){return Word(dsp_lab::read_signed_word(p+32,n-32,i++,{3,24,dsp_lab::ByteOrder::little}));};
  for(auto& w:r.curve)w=get();for(auto& row:r.mix)for(auto& w:row)w=get();if(!r.valid())return {};return r;
 }
};
// Literal shared PART cells37..50. Low/high EQ histories overlap the following
// controls; copying precisely the original four cells preserves those aliases.
struct State {
 std::array<Word,0x1a> x{},y{};
 Word& X(unsigned at)noexcept{return x[at-0x37];}Word X(unsigned at)const noexcept{return x[at-0x37];}
 Word& Y(unsigned at)noexcept{return y[at-0x37];}Word Y(unsigned at)const noexcept{return y[at-0x37];}
 bool valid()const noexcept{for(auto w:x)if(!word(w))return false;for(auto w:y)if(!word(w))return false;return true;}
};
struct Scratch {
 Word frequency46AC9=0,shape46ACB=0,gain46ACD=0,width46ACE=0,callback46ACF=0,gainXF=0;
 std::array<Word,5> coefficientsX{},coefficientsY{};
 std::array<Word,4> historyX{},historyY{};std::array<Word,24> phaserYC00{};
 Word phaserTerminalB48=0;
 unsigned phaserJump50AAF=0,phaserJump50AE4=0;
};
struct Context {
 Word vocoderX93=0,enabled48085=0,rate484B7=0,budget46D78=0,requests46D77=0;
 std::optional<Word> vocoderY116{};
 unsigned lfoShift4856B=0;std::optional<lfo_words::SourceContext> noise{};
 std::optional<cd::Memory> memory{};Scratch scratch{};
 std::optional<resource_completion::State> resourceManager{};
 Word chain1F02=0;
 std::optional<resource_completion::Allocation> newAllocation{};
 const cd::CombWriteJournal* priorCombWrites=nullptr;
 bool valid()const noexcept {for(auto w:{vocoderX93,enabled48085,rate484B7,budget46D78,requests46D77})if(!word(w))return false;return (!vocoderY116||word(*vocoderY116))&&lfoShift4856B<=7&&(!memory||memory->contains(memory->base,memory->count));}
};
inline std::optional<I> lookup(const Resources& r,I phase)noexcept {
 const auto at=rt::detail::floorShiftI64<24>(phase);const auto a=r.at(at),b=r.at(at+1);if(!a||!b)return {};
 return rt::interpolateSigned24Accumulator(*a,*b,Word((std::uint64_t(phase)&0xffffffu)>>1));
}
struct Gains{Word first=0,second=0;};
inline std::optional<Gains> gains(const Resources& r,Word raw,Scratch& s)noexcept {
 const auto scale=lookup(r,I(0x46d66)*unit+32*I(raw));
 const auto a=lookup(r,I(0x46d44)*unit+32*I(raw)),b=lookup(r,I(0x46d55)*unit+32*I(raw));
 if(!scale||!a||!b)return {};s.gainXF=transfer(cd::shift(2*I(s.gainXF)*transfer(*scale),3));
 return Gains{transfer(*a),transfer(*b)};
}
// P508ED: the pairwise-interpolated first-order curve. This keeps the full
// accumulator into its fractional lookup and performs no coefficient fitting.
inline std::optional<std::array<I,2>> shelfBasis(const Resources& r,Word frequency,Word rate)noexcept {
 const auto f=std::max<Word>(0,transfer((I(frequency)+rate)*unit));
 auto coordinate=2*I(f)*0x2000-0x100*unit;if(coordinate<0)coordinate=0;
 coordinate=rt::detail::floorShiftI64<8>(coordinate);const auto index=rt::detail::floorShiftI64<24>(coordinate);
 const auto a=r.at(0x46cc1+2*index),b=r.at(0x46cc2+2*index),aa=r.at(0x46cc3+2*index),bb=r.at(0x46cc4+2*index);
 if(!a||!b||!aa||!bb)return {};const auto frac=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 return std::array<I,2>{{rt::interpolateSigned24Accumulator(*a,*aa,frac),rt::interpolateSigned24Accumulator(*b,*bb,frac)}};
}
inline std::optional<rt::FixedFirstOrder24Q22Coefficients> shelf(const Resources& r,Word frequency,Word rate,Gains g,bool high)noexcept {
 const auto p=shelfBasis(r,frequency,rate);if(!p)return {};const auto difference=transfer((*p)[0]-(*p)[1]);
 const auto basis=transfer((*p)[high?0:1]);
 return rt::FixedFirstOrder24Q22Coefficients{transfer(4*(I(g.second)*0x400000+I(g.first)*basis)),
  transfer(4*(-I(g.second)*difference+(high?-1:1)*I(g.first)*basis)),difference};
}
struct Basis{I mixed=0,cosine=0;};
inline std::optional<Basis> secondBasis(const Resources& r,I coordinate,Word shape)noexcept {
 const auto index=rt::detail::floorShiftI64<24>(coordinate);
 const auto u=Word((std::uint64_t(coordinate)&0xffffffu)>>1);
 const auto spread=transfer(2*I(shape)*0x800);
 auto row=2*I(spread)*0x100000;
 row=cd::high(row,(std::uint32_t(cd::raw(rt::detail::floorShiftI64<24>(row)))&0xfe0u));
 const auto address=std::uint32_t(transfer(cd::wrap(row+(I(0x46b18)+index)*unit)))&0xffffffu;
 const auto a=r.at(address),aa=r.at(address+1);
 const auto b=r.at(address+32),bb=r.at(address+33);
 const auto c=r.at(0x46c78+index),cc=r.at(0x46c79+index);
 if(!a||!aa||!b||!bb||!c||!cc)return {};
 const auto first=rt::interpolateSigned24Accumulator(*a,*aa,u),next=rt::interpolateSigned24Accumulator(*b,*bb,u);
 const auto v=Word((std::uint32_t(spread)&255u)*32768u);
 return Basis{first+2*I(transfer(next-first))*v,rt::interpolateSigned24Accumulator(*c,*cc,u)};
}
inline std::optional<rt::FixedSecondOrder24Q22Coefficients> middle(const Resources& r,Word frequency,Word shape,Word rate,Gains g)noexcept {
 const auto f=std::max<Word>(0,transfer((I(frequency)+rate)*unit));
 auto coordinate=2*I(f)*0x2000-0x100*unit;if(coordinate<0)coordinate=0;coordinate=rt::detail::floorShiftI64<8>(coordinate);
 const auto basis=secondBasis(r,coordinate,shape);if(!basis)return {};const auto a=-basis->mixed;
 const auto feedback=transfer(2*I(transfer(basis->cosine))*transfer(0x400000*unit-a));
 const auto oldA=transfer(a),width=transfer(a+0x400000*unit);
 const I first=I(width)*g.first;const auto transferred=transfer(first);
 return rt::FixedSecondOrder24Q22Coefficients{transfer(2*(first+2*I(0x400000)*g.second)),
  transfer(-4*I(g.second)*feedback),transfer(-4*I(g.second)*oldA-2*I(transferred)*unit),feedback,oldA};
}
inline bool equalize(State& state,const Resources& resources,Context& context,Stereo& audio)noexcept {
 if(!state.valid()||!resources.valid()||!context.valid())return false;for(auto row:audio)for(auto w:row)if(!word(w))return false;
 auto s=state;auto c=context;auto result=audio;c.scratch.gainXF=0x4000;
 if(c.enabled48085){
  if(s.Y(0x3d)!=0x400000){const auto g=gains(resources,s.Y(0x3d),c.scratch);if(!g)return false;
   c.scratch.frequency46AC9=s.X(0x3e);c.scratch.shape46ACB=s.Y(0x3e);
   if(g->first){c.scratch.gain46ACD=g->first;c.scratch.width46ACE=std::min(g->second,Word(0x400000));c.scratch.callback46ACF=0x509be;
   const auto co=middle(resources,s.X(0x3e),s.Y(0x3e),c.rate484B7,{c.scratch.gain46ACD,c.scratch.width46ACE});if(!co)return false;
   c.scratch.coefficientsX=c.scratch.coefficientsY={co->b0,co->b1,co->b2,co->f1,co->f2};
   for(unsigned ch=0;ch<2;++ch){auto& mem=ch?s.y:s.x;rt::FixedSecondOrder24Q22State h{mem[0x40-0x37],mem[0x3f-0x37],mem[0x42-0x37],mem[0x41-0x37]};
    for(auto& w:result[ch])w=rt::fixedSecondOrder24Q22ShiftedFeedforward<0,rt::FixedFilterRounding::floor>(w,*co,h);
    mem[0x3f-0x37]=h.input2;mem[0x40-0x37]=h.input1;mem[0x41-0x37]=h.output2;mem[0x42-0x37]=h.output1;for(unsigned k=0;k<4;++k)(ch?c.scratch.historyY:c.scratch.historyX)[k]=mem[0x3f+k-0x37];}}
  }
  for(unsigned high=0;high<2;++high){const auto q=high?s.Y(0x37):s.X(0x37);if(q==0x400000)continue;
   const auto g=gains(resources,q,c.scratch);if(!g)return false;Word frequency=high?s.Y(0x38):s.X(0x38);const auto delta=I(g->second)-0x400000;
   if(delta>0)frequency=transfer((high?std::max<I>(0,I(frequency)-delta):I(frequency)+delta)*unit);
   c.scratch.frequency46AC9=frequency;c.scratch.shape46ACB=0x400000;if(!g->first)continue;
   c.scratch.gain46ACD=g->first;c.scratch.width46ACE=std::min(g->second,Word(0x400000));c.scratch.callback46ACF=high?0x50968:0x50958;
   const auto co=shelf(resources,frequency,c.rate484B7,{c.scratch.gain46ACD,c.scratch.width46ACE},high!=0);if(!co)return false;
   c.scratch.coefficientsX[0]=c.scratch.coefficientsY[0]=co->b0;c.scratch.coefficientsX[1]=c.scratch.coefficientsY[1]=co->b1;c.scratch.coefficientsX[2]=c.scratch.coefficientsY[2]=co->feedback;
   const unsigned at=high?0x3b:0x39;
   for(unsigned ch=0;ch<2;++ch){auto& mem=ch?s.y:s.x;rt::FixedFirstOrder24Q22State h{mem[at-0x37],mem[at+1-0x37]};
    for(auto& w:result[ch])w=rt::fixedFirstOrder24Q22Floor(w,*co,h);mem[at-0x37]=h.previousInput;mem[at+1-0x37]=h.previousOutput;for(unsigned k=0;k<4;++k)(ch?c.scratch.historyY:c.scratch.historyX)[k]=mem[at+k-0x37];}
  }
 }
 if(c.scratch.gainXF>0x4000)for(auto& row:result)for(auto& w:row)w=transfer(cd::shift(2*I(w)*c.scratch.gainXF,9));
 state=s;context=c;audio=result;return true;
}
struct Stage {unsigned sections=0,jumpLeft=0,jumpRight=0;Word highpass=0,terminal=0;};
inline std::optional<Stage> stage(const Resources& r,Word coordinate)noexcept {
 const auto phase=std::min(I(0x46d8d)*unit,I(0x46d79)*unit+1024*I(coordinate));
 const auto at=rt::detail::floorShiftI64<24>(phase);
 const auto cutoff=r.at(at),left=r.at(at+1),right=r.at(at+2),terminal=r.at(at+3);
 if(!cutoff||!left||!right||!terminal)return {};
 for(unsigned i=0;i<6;++i)if(*left==Word(i?0x50acc-7*(i-1):0x50ad3)&&
   *right==Word(i?0x50b01-7*(i-1):0x50b08)&&*terminal==Word(0xc0c+2*i))
    return Stage{i+1,unsigned(*left),unsigned(*right),*cutoff,*terminal};
 return {};
}
inline std::optional<rt::FixedSecondOrder24Q22Coefficients> phaserCoefficients(
 const Resources& r,I effective,Word spread,Word rate)noexcept {
 const auto frequency=std::max<Word>(0,transfer(cd::wrap(effective+I(rate)*unit)));
 const auto coordinate=transfer(0x200*unit+2*I(frequency)*0x1d00);
 const auto basis=secondBasis(r,I(coordinate)*65536,spread);if(!basis)return {};
 const auto h=2*I(transfer(basis->cosine))*transfer(0x400000*unit+basis->mixed);
 return rt::FixedSecondOrder24Q22Coefficients{transfer(basis->mixed),transfer(-h),0x400000,transfer(h),transfer(-basis->mixed)};
}
using WriteJournal=rt::FixedWriteJournal<Word,std::uint32_t,128>;
enum class Status{applied,invalidInput,missingMemory,missingAllocation,unsupportedVocoder,unsupportedStage,missingResource,unsupportedReceiver,missingMetadata,receiverMismatch};
inline Status phaser(State& state,const Resources& r,const lfo_words::Resources& waves,
 Context& context,Stereo& audio,WriteJournal& writes)noexcept {
 if(!state.valid()||!r.valid()||!context.valid())return Status::invalidInput;
 for(auto row:audio)for(auto w:row)if(!word(w))return Status::invalidInput;
 auto s=state;auto c=context;auto result=audio;WriteJournal journal;
 c.newAllocation.reset();
 if(I(s.X(0x4a))+s.Y(0x4d)==0||(!s.X(0x4a)&&c.budget46D78>=3)){writes.clear();context=c;return Status::applied;}
 c.requests46D77=transfer((I(c.requests46D77)+1)*unit);
 if(!s.X(0x4a)){
  if(!c.resourceManager||!word(c.chain1F02))return Status::missingAllocation;
  const auto allocated=resource_completion::allocateInterval(*c.resourceManager,50);
  if(allocated.status!=resource_completion::Status::applied)return Status::missingAllocation;
  if(!c.memory||!c.memory->contains(allocated.first,50)||!c.resourceManager->heap.contains(allocated.first,50)||
     &c.memory->at(allocated.first)!=&c.resourceManager->heap.at(allocated.first))return Status::missingMemory;
  if(!journal.stage(allocated.first,50)||!journal.stage(allocated.first+1,c.chain1F02))return Status::invalidInput;
  c.chain1F02=resource_completion::pointer(allocated.first);
  c.newAllocation=resource_completion::Allocation{resource_completion::Status::applied,allocated.first+2,allocated.first,48};
  s.X(0x4a)=resource_completion::pointer(allocated.first+2);s.Y(0x4a)=resource_completion::pointer(allocated.first+26);
 }
 const auto first=resource_completion::address(s.X(0x4a));
 if(s.Y(0x4a)!=Word(first+24)||!c.memory||!c.memory->contains(first,48))return Status::missingMemory;
 std::array<Word,48> memory{};for(unsigned i=0;i<48;++i){memory[i]=c.priorCombWrites?c.priorCombWrites->latest(first+i).value_or(c.memory->at(first+i)):c.memory->at(first+i);if(!word(memory[i]))return Status::invalidInput;}
 const auto chosen=stage(r,s.Y(0x49));if(!chosen)return Status::unsupportedStage;
 c.scratch.phaserTerminalB48=chosen->terminal;c.scratch.phaserJump50AAF=chosen->jumpLeft;c.scratch.phaserJump50AE4=chosen->jumpRight;
 if(s.X(0x4e)>0){
  c.scratch.frequency46AC9=0;c.scratch.shape46ACB=chosen->terminal;c.scratch.gain46ACD=0x7f0000;c.scratch.width46ACE=std::min(chosen->highpass,Word(0x400000));c.scratch.callback46ACF=0x50952;
  const auto basis=shelfBasis(r,0,c.rate484B7);if(!basis)return Status::missingResource;
  const rt::FixedFirstOrder24Q22Coefficients co{transfer((*basis)[0]),transfer(-(*basis)[0]),transfer((*basis)[0]-(*basis)[1])};
  c.scratch.coefficientsX[0]=c.scratch.coefficientsY[0]=co.b0;c.scratch.coefficientsX[1]=c.scratch.coefficientsY[1]=co.b1;c.scratch.coefficientsX[2]=c.scratch.coefficientsY[2]=co.feedback;
  for(unsigned ch=0;ch<2;++ch){auto& mem=ch?s.y:s.x;rt::FixedFirstOrder24Q22State history{mem[0x4f-0x37],mem[0x50-0x37]};for(auto& w:result[ch])w=rt::fixedFirstOrder24Q22Floor(w,co,history);mem[0x4f-0x37]=history.previousInput;mem[0x50-0x37]=history.previousOutput;(ch?c.scratch.historyY:c.scratch.historyX)[0]=history.previousInput;(ch?c.scratch.historyY:c.scratch.historyX)[1]=history.previousOutput;}
 }
 lfo_words::State phase{s.X(0x43),s.Y(0x43),s.X(0x44),s.Y(0x44),s.X(0x45),s.Y(0x45)};
 lfo_words::Descriptor descriptor{s.X(0x46),unsigned(s.X(0x47))&0xffffffu,s.Y(0x48),s.Y(0x46),unsigned(s.Y(0x47))&0xffffffu,0};
 const auto lfo=lfo_words::service(phase,descriptor,c.lfoShift4856B,&waves,c.noise?&*c.noise:nullptr);if(!lfo||!lfo->bipolarAccumulator)return Status::invalidInput;
 s.X(0x43)=phase.rateBasis;s.Y(0x43)=phase.unusedY0;s.X(0x44)=phase.phase;s.Y(0x44)=phase.phaseHistory;s.X(0x45)=phase.waveHistory;s.Y(0x45)=phase.randomHistory;
 const auto source=transfer(cd::wrap(*lfo->bipolarAccumulator+0x400000*unit));
 const I left=cd::wrap(I(s.X(0x4b))*unit+2*I(source)*s.X(0x4c));
 const std::array<I,2> effective{{left,cd::wrap((I(transfer(left))+0x20000)*unit)}};
 for(unsigned ch=0;ch<2;++ch){
  const auto coefficient=phaserCoefficients(r,effective[ch],s.Y(0x4b),c.rate484B7);if(!coefficient)return Status::missingResource;
  c.scratch.coefficientsX=c.scratch.coefficientsY={coefficient->b0,coefficient->b1,coefficient->b2,coefficient->f1,coefficient->f2};
  std::array<ti2_phaser_words::Coefficients,6> row;row.fill(*coefficient);ti2_phaser_words::ChannelState history;
  for(unsigned j=0;j<6;++j)history.sections[j]={memory[ch*24+2*j],memory[ch*24+2*j+1],memory[ch*24+12+2*j],memory[ch*24+13+2*j]};
  ti2_phaser_words::process(result[ch],result[ch],row,chosen->sections,s.X(0x4d),s.Y(0x4d),s.Y(0x4e),history);
  for(unsigned j=0;j<6;++j){memory[ch*24+2*j]=history.sections[j].input1;memory[ch*24+2*j+1]=history.sections[j].input2;memory[ch*24+12+2*j]=history.sections[j].output1;memory[ch*24+13+2*j]=history.sections[j].output2;}
 }
 for(unsigned i=0;i<24;++i)c.scratch.phaserYC00[i]=memory[24+i];
 for(unsigned i=0;i<48;++i)if(!journal.stage(first+i,memory[i]))return Status::invalidInput;
 state=s;context=c;audio=result;writes=journal;return Status::applied;
}
inline bool constructEqualizer(State& s)noexcept {
 if(!s.valid())return false;for(unsigned at:{0x39u,0x3au,0x3bu,0x3cu,0x3fu,0x40u,0x41u,0x42u})s.X(at)=s.Y(at)=0;return true;
}
inline bool constructPhaser(State& s)noexcept {
 if(!s.valid())return false;s.X(0x4a)=0;s.X(0x4f)=s.Y(0x4f)=s.X(0x50)=s.Y(0x50)=0;return true;
}
inline bool rawControl(Word q)noexcept{return q>=0&&q<=0x7fffff;}
// Body-level receiver laws. The control frontend owns actual dispatch and its
// metadata, original A/Y0 inputs and the service time; these are not UI units.
inline Status receive(State& state,const Resources& r,unsigned ordinal,Word q,WriteJournal& writes,
 const cd::Memory* memory=nullptr)noexcept {
 if(!state.valid()||!r.valid()||!rawControl(q))return Status::invalidInput;
 auto s=state;WriteJournal journal;const auto depth=[&](){s.X(0x4c)=transfer(2*I(s.Y(0x4c))*transfer((0x7fffff-I(s.X(0x4b)))*unit));};
 switch(ordinal){
 case 173:case 174:{const I a=rt::detail::floorShiftI64<2>(I(q)*unit);const auto b=rt::detail::floorShiftI64<1>(a);const auto v=transfer(a+b+I(ordinal==173?0x90000:0x510000)*unit);if(ordinal==173)s.X(0x38)=v;else s.Y(0x38)=v;break;}
 case 219:{const auto phase=std::min(I(0x46d43)*unit,I(0x46d38)*unit+256*I(q));const auto row=r.at(rt::detail::floorShiftI64<24>(phase));if(!row)return Status::missingResource;s.X(0x3d)=*row;break;}
 case 220:s.Y(0x3d)=cd::expand(q);break;
 case 221:s.X(0x3e)=q;break;
 case 222:s.Y(0x3e)=transfer(2*I(q)*0x500000);break;
 case 223:s.X(0x37)=cd::expand(q);break;
 case 224:s.Y(0x37)=cd::expand(q);break;
 case 212:{s.Y(0x49)=std::min(q,Word(0x50000));if(s.X(0x4a)){const auto first=resource_completion::address(s.X(0x4a));if(!memory||!memory->contains(first,48))return Status::missingMemory;for(unsigned i=0;i<48;++i)if(!journal.stage(first+i,0))return Status::invalidInput;}break;}
 case 213:{const I raw=(I(cd::expand(q))-0x400000)*2*unit;const auto value=transfer(raw);const unsigned slope=raw<0?1:2;s.X(0x4d)=transfer(rt::detail::floorShiftI64<2>(I(r.mix[0][0])*unit+2*I(r.mix[0][slope])*value));s.Y(0x4d)=transfer(I(r.mix[1][0])*unit+2*I(r.mix[1][slope])*value);break;}
 case 215:s.Y(0x4c)=q;depth();break;
 case 216:s.X(0x4b)=q;depth();break;
 case 217:{const auto value=transfer((I(q)-0x400000)*2*unit);s.X(0x4e)=s.Y(0x4e)=transfer(2*I(value)*0x780000);break;}
 case 218:s.Y(0x4b)=transfer(I(0x500000)*unit-2*I(q)*0x500000);break;
 default:return Status::unsupportedReceiver;
 }
 state=s;writes=journal;return Status::applied;
}
inline bool receiveRate(State& state,const lfo_words::Resources& r,Word actualY0,Word rate484B5,
 Word& notification481AA,std::optional<Word> predecessor4696C={})noexcept {
 if(!state.valid())return false;cd::State adapter;adapter.oscillator.flags=unsigned(state.Y(0x47))&0xffffffu;
 if(!cd::lfoRateFromY0(adapter,r,actualY0,rate484B5,notification481AA,predecessor4696C))return false;
 state.X(0x46)=adapter.oscillator.rate;state.X(0x48)=adapter.rateRawX62;return true;
}
struct Receiver{unsigned ordinal,callback;};
inline constexpr std::array<Receiver,15> receivers{{{173,0x50998},{174,0x5099f},{212,0x50b3d},{213,0x50b64},{214,0x50b9c},{215,0x50b7e},{216,0x50b79},{217,0x50b8b},{218,0x50b95},{219,0x50982},{220,0x5097f},{221,0x50978},{222,0x5097a},{223,0x50992},{224,0x50995}}};
inline std::optional<State> fromPart(const part_control::PartSnapshot& part)noexcept {
 if(!part.valid())return {};State s;for(unsigned at=0x37;at<=0x50;++at){s.X(at)=part.readX(int(at));s.Y(at)=part.readY(int(at));}return s;
}
inline bool publishPart(const State& s,part_control::PartSnapshot& part)noexcept {
 if(!s.valid()||!part.valid())return false;for(unsigned at=0x37;at<=0x50;++at){part.x[0x40+at]=s.X(at);part.y[0x40+at]=s.Y(at);}return true;
}
inline bool constructCells(part_control::PartSnapshot& actual)noexcept {
 auto state=fromPart(actual);return state&&constructEqualizer(*state)&&constructPhaser(*state)&&publishPart(*state,actual);
}
inline void constructWaveformDefault(Word& actualXC87)noexcept{actualXC87=0x334;}
struct ControlContext {Word rate484B5=0,notification481AA=0;std::optional<Word> predecessor4696C{};std::optional<cd::Memory> memory{};};
// Receiver adapter updates the caller's existing authoritative PART snapshot.
// Publication of returned physical-memory stores belongs to that control event.
inline Status receivePart(const Resources& resources,const lfo_words::Resources& waves,
 const ti2_control_receivers::Metadata& metadata,unsigned ordinal,Word raw,
 part_control::PartSnapshot& actual,ControlContext& globals,WriteJournal& stores)noexcept {
 const Receiver* receiver=nullptr;for(const auto& r:receivers)if(r.ordinal==ordinal){receiver=&r;break;}if(!receiver)return Status::unsupportedReceiver;
 if(!metadata.valid())return Status::missingMetadata;const auto binding=metadata.binding(ordinal);if(!binding||binding->callback!=receiver->callback)return Status::receiverMismatch;
 auto state=fromPart(actual);if(!state)return Status::invalidInput;auto context=globals;WriteJournal journal;
 if(ordinal==214){if(!receiveRate(*state,waves,raw,context.rate484B5,context.notification481AA,context.predecessor4696C))return Status::invalidInput;}
 else {const auto status=receive(*state,resources,ordinal,raw,journal,context.memory?&*context.memory:nullptr);if(status!=Status::applied)return status;}
 if(!publishPart(*state,actual))return Status::invalidInput;globals=context;stores=journal;return Status::applied;
}
inline Status process(State& state,const Resources& r,const lfo_words::Resources& waves,
 Context& context,Stereo& audio,WriteJournal& writes)noexcept {
 if(!context.valid())return Status::invalidInput;if(context.vocoderX93&&(!context.vocoderY116||*context.vocoderY116))return Status::unsupportedVocoder;
 auto s=state;auto c=context;auto result=audio;WriteJournal journal;
 if(!equalize(s,r,c,result))return Status::invalidInput;
 const auto done=phaser(s,r,waves,c,result,journal);if(done!=Status::applied)return done;
 state=s;context=c;audio=result;writes=journal;return Status::applied;
}
struct ImmediateNull {
 Word vocoderX93=0,enabled48085=0,allocationX4A=0,wetY4D=0,budget46D78=0;
 std::optional<Word> vocoderY116{};
 bool valid()const noexcept{return word(vocoderX93)&&word(enabled48085)&&word(allocationX4A)&&word(wetY4D)&&word(budget46D78)&&(!vocoderY116||word(*vocoderY116))&&(!vocoderX93||(vocoderY116&&!*vocoderY116))&&!enabled48085&&
  (I(allocationX4A)+wetY4D==0||(!allocationX4A&&budget46D78>=3));}
};
class Owner final {
public:
 Owner()=default;Owner(const Owner& o):state_(o.state_){}Owner& operator=(const Owner& o)noexcept{if(this!=&o){state_=o.state_;staged_=false;writes_.clear();memory_={};}return *this;}
 bool restore(const State& actual)noexcept{if(!actual.valid())return false;state_=actual;staged_=false;writes_.clear();memory_={};return true;}
 bool publishActualState(const State& actual)noexcept{return state_&&restore(actual);}
 const State* state()const noexcept{return state_?&*state_:nullptr;}
 Status stage(const Resources& r,const lfo_words::Resources& waves,Context& c,Stereo& audio)noexcept{
  staged_=false;writes_.clear();memory_={};if(!state_)return Status::missingResource;auto next=*state_;WriteJournal journal;
  const auto status=process(next,r,waves,c,audio,journal);if(status!=Status::applied)return status;
  scratch_=next;writes_=journal;if(c.memory)memory_=*c.memory;staged_=true;return Status::applied;
 }
 void commit()noexcept {if(!staged_)return;for(std::size_t i=0;i<writes_.size();++i){const auto* w=writes_.at(i);memory_.at(w->address)=w->value;}state_=scratch_;writes_.clear();memory_={};staged_=false;}
 const WriteJournal& writes()const noexcept{return writes_;}
 bool staged()const noexcept{return staged_;}
private:
 std::optional<State> state_{};State scratch_{};WriteJournal writes_{};cd::Memory memory_{};bool staged_=false;
};
} // namespace virion::ti2::classic_eq_phaser
