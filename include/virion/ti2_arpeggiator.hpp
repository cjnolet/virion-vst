#pragma once
#include "ti2_canonical_wave_source.hpp"
#include "ti2_program_context.hpp"
#include <type_traits>

namespace virion::ti2::arpeggiator {
using Word=wave_cache::Word;using I=wave_cache::I;using Space=wave_cache::Space;
using Journal=canonical_wave::Journal;
enum class Status {applied,invalidInput,missingWord,capacity,ownerRejected,invalidSequence};
// These are original DSP entry points. The consumer executes the corresponding
// canonical note/program owner against the SAME journal before returning.
// In particular pitch/velocity are signed24 Q16 and time is X54145, not a host
// frame offset. A native MIDI callback is not an implementation of this owner.
enum class Endpoint:unsigned {retireProgram=0x5419e,noteOn=0x53379,
    noteOnLegato=0x5348d,noteOff=0x53569,clearNotes=0x535af,
    modeOff=0x535f1,modeOn=0x535f5,matrixOn=0x53372,matrixOff=0x5355f,
    sendOn=0x523eb,sendOff=0x523ed};
// Original address/modulo registers needed by synchronous downstream calls.
// Absence is unavailable context, never an assumed firmware reset value.
struct Context {std::optional<Word> n5{},m0{},m6{},r5{},m1{},transmitControl{},r3{},m5{},r6{},m2{},m4{};};
struct Request {Endpoint entry;unsigned part=0,partY=0,program=0;
    Word pitch=0,velocity=0,control=0;Context context{};};
struct Registers {unsigned part=0,partY=0;Word pitch=0,velocity=0;Context context{};};
inline Word store(I n)noexcept{return Word(dsp_lab::sign_extend(std::uint64_t(n)&0xffffffu,24));}
inline Word transfer(I n)noexcept{return wave_cache::transfer(n);}
template<unsigned Shift> inline I floor(I n)noexcept{return dsp_lab::runtime::detail::floorShiftI64<Shift>(n);}
inline unsigned bits(Word n)noexcept{return unsigned(n)&0xffffffu;}
inline I roundProduct(I x,I y)noexcept {
    return dsp_lab::runtime::roundShiftEvenClampI64x2<24,24,
        dsp_lab::runtime::IntegerTransferBackend::portable>({2*x*y,0})[0];
}
// The original key list is [part+A1,part+B1): sixteen entries. Octaves are
// retained separately. No MIDI128-note set, locally seeded PRNG, host BPM or
// generated factory patterns occur in this processor.
template<class Read,class Consume> class Machine final {
public:
 Machine(const Read& read,Consume& consume,Journal& writes,Registers input)noexcept:
    original_(read),consumer_(consume),writes_(writes),r_(input){}
 Registers registers()const noexcept{return r_;}
 Status status=Status::applied;
 Word get(Space s,unsigned at)noexcept {
    if(status!=Status::applied)return 0;
    if(at>0xbffff){status=Status::invalidInput;return 0;}
    auto value=writes_.latest(wave_cache::key(s,at));if(!value)value=original_(s,at);
    if(!value||!wave_cache::word(*value)){status=Status::missingWord;return 0;}return *value;
 }
 void put(Space s,unsigned at,I value)noexcept {
    if(status!=Status::applied)return;
    if(at>0xbffff){status=Status::invalidInput;return;}
    // An actual store defines its destination. Pattern allocation need not
    // fabricate initialized buffer contents just to admit its first write.
    if(!writes_.stage(wave_cache::key(s,at),store(value)))status=Status::capacity;
 }
 Word x(unsigned at)noexcept{return get(Space::x,at);}
 Word y(unsigned at)noexcept{return get(Space::y,at);}
 void sx(unsigned at,I value)noexcept{put(Space::x,at,value);}
 void sy(unsigned at,I value)noexcept{put(Space::y,at,value);}
 Word px(unsigned offset)noexcept{return x(r_.part+offset);}
 Word py(unsigned offset)noexcept{return y(r_.partY+offset);}
 void spx(unsigned offset,I v)noexcept{sx(r_.part+offset,v);}
 void spy(unsigned offset,I v)noexcept{sy(r_.partY+offset,v);}
 unsigned keyY(unsigned at)const noexcept{return at+(at>=0x4000?0x169u:0u);}
 bool call(Endpoint endpoint,unsigned program=0,Word control=0)noexcept {
    if(status!=Status::applied)return false;
    Request request{endpoint,r_.part,r_.partY,program,r_.pitch,r_.velocity,control,r_.context};
    if(!consumer_(request,original_,writes_))status=Status::ownerRejected;
    else {r_.context=request.context;r_.pitch=request.pitch;r_.velocity=request.velocity;lastProgram_=request.program;}
    return status==Status::applied;
 }
 bool retireProgram(bool fromPart)noexcept {
    program_context::Selection selected;
    const auto result=fromPart?program_context::select24C(r_.part,original_,writes_,selected):
        program_context::select113(bits(px(0x126)),original_,writes_,selected);
    if(result!=program_context::Status::applied){status=result==program_context::Status::capacity?Status::capacity:
        result==program_context::Status::invalidAddress?Status::invalidInput:Status::missingWord;return false;}
    return call(Endpoint::retireProgram,selected.r1);
 }
 // P51585: a retrigger resets precisely six cursor/direction words.
 void retrigger()noexcept {
    r_.context.r5=py(0x9e);
    spx(0x9d,py(0x9e));spx(0x9c,0);spy(0x9d,0);spy(0x96,0);
    spx(0x98,0);spy(0x98,0x51608);
 }
 // P517DD removes released entries while preserving physical order; a deleted
 // entry before the selected pointer decrements that pointer, including ties.
 void compact()noexcept {
    const unsigned base=bits(x(0x46eae));unsigned end=bits(py(0x97));
    if(!keyRange(base,end))return;
    if(end>base)r_.context.n5=base>=0x4000?0x169:0;
    for(unsigned at=base;at<end;){
        if(y(keyY(at))!=-65536){++at;continue;}
        auto selected=bits(px(0x97));if(selected>=at&&selected!=base)spx(0x97,selected-1);
        for(unsigned from=at+1;from<=end;++from){const auto velocity=y(keyY(from)),pitch=x(from);sy(keyY(from-1),velocity);sx(from-1,pitch);r_.context.r5=Word(from+1);}
        --end;spy(0x97,end);
    }
 }
 // P51569: note origin plus retained octave, and step-relative velocity.
 // A nonpositive sum becomes one Q16 unit; positive fractional sums survive.
 // There is no upper MIDI127 clamp at this boundary.
 void noteWords()noexcept {
    const auto at=bits(px(0x97));const auto octave=py(0x96);
    r_.pitch=transfer((I(x(at))+I(octave)*0xc0000)*0x1000000);
    const auto velocity=y(keyY(at));I step=x(0x46eb0);
    if(step<0x10000)r_.velocity=0;
    else {const auto sum=step+velocity-0x640000;r_.velocity=transfer((sum<=0?I(0x10000):sum)*0x1000000);}
 }
 void emitOn(bool conditional=false)noexcept {
    if(conditional&&(bits(px(0x9f))&4))return;
    if(!r_.velocity)return;
    spy(0x9a,x(0x46eb0));if(px(0x95)==0x51607)return;
    if(x(0x48113)&&!call(Endpoint::sendOn))return;
    call((py(0x118)==0||py(0x118)==0x50000)?Endpoint::noteOn:Endpoint::noteOnLegato);
 }
 void emitOff()noexcept {
    if(px(0x95)==0x51607)return;
    if(x(0x48113)){if(!call(Endpoint::sendOff))return;r_.velocity=0;} // P523EE
    call(Endpoint::noteOff);
 }
 // P51610/P5162A use strict pitch comparisons. Duplicate pitches retain the
 // first physical occurrence. Sentinel127/0 and pointer fallback are literal.
 bool find(bool ascending,Word threshold,unsigned& selected,Word& pitch)noexcept {
    const unsigned base=bits(x(0x46eae)),end=bits(py(0x97));if(!keyRange(base,end)||base==end){status=Status::invalidSequence;return false;}
    selected=base;pitch=ascending?0x7f0000:0;
    for(unsigned at=base;at<end;++at){const auto v=x(at);if(ascending?(v>threshold&&v<pitch):(v<threshold&&v>pitch)){pitch=v;selected=at+1;}}
    --selected;r_.context.r5=Word(selected);return pitch!=(ascending?0x7f0000:0);
 }
 void extreme(bool ascending)noexcept {
    const unsigned base=bits(x(0x46eae)),end=bits(py(0x97));if(!keyRange(base,end)||base==end){status=Status::invalidSequence;return;}
    unsigned selected=base;Word pitch=ascending?0x7f0000:0;
    for(unsigned at=base;at<end;++at){const auto v=x(at);if(ascending?v<pitch:v>pitch){pitch=v;selected=at+1;}}
    r_.context.r5=Word(selected-1);spx(0x97,selected-1);spx(0x98,pitch);
 }
 // P5163B/P5166F preserve TI up/down octave endpoints. Up&Down changes
 // direction and immediately searches the opposite direction at each end.
 void wrapSelection(bool ascending)noexcept {
    const auto maximum=px(0x96);auto octave=I(py(0x96))+(ascending?1:-1);
    const bool bounce=px(0x95)==0x51601;
    if(ascending){spy(0x96,bounce?octave:(octave>maximum?0:octave));if(bounce&&octave>maximum){spy(0x96,maximum);spy(0x98,0x51622);selectSorted(false,false);return;}}
    else {spy(0x96,bounce?octave:(octave<0?maximum:octave));if(bounce&&octave<0){spy(0x96,0);spy(0x98,0x51608);selectSorted(true,false);return;}}
    extreme(ascending);
 }
 void selectSorted(bool ascending,bool mayWrap=true)noexcept {
    unsigned selected=0;Word pitch=0;
    if(find(ascending,px(0x98),selected,pitch)){spx(0x97,selected);spx(0x98,pitch);}
    else if(mayWrap)wrapSelection(ascending);
 }
 void selectNote()noexcept {
    const auto mode=px(0x95);
    if(mode==0x515cb){ // As Played increments the physical pointer first.
        const unsigned base=bits(x(0x46eae)),end=bits(py(0x97));const auto next=bits(px(0x97))+1;
        spx(0x97,next>=end?base:next);if(next>=end){auto octave=py(0x96)+1;if(octave>px(0x96))octave=0;spy(0x96,octave);}
    } else if(mode==0x515e6){
        auto random=I(x(0x4c000))+x(0x4c001);sx(0x4c000,random);sy(0x46ac3,random);
        auto fraction=transfer((random<0?-random:random)*0x1000000);
        const auto base=x(0x46eae);const auto span=I(py(0x97))-base;
        spx(0x97,transfer(I(base)*0x1000000+2*I(fraction)*span));
        random=I(x(0x4c000))+x(0x4c001);sx(0x4c000,random);sy(0x46ac3,random);
        fraction=transfer((random<0?-random:random)*0x1000000);
        spy(0x96,transfer(2*I(fraction)*(I(px(0x96))+1)));
    } else if(mode==0x51608||mode==0x51607)selectSorted(true);
    else if(mode==0x51622)selectSorted(false);
    else if(mode==0x51601){const auto direction=py(0x98);r_.context.r5=direction;if(direction==0x51608)selectSorted(true);else if(direction==0x51622)selectSorted(false);else status=Status::invalidSequence;}
    else if(mode!=0x51600)status=Status::invalidInput;
 }
 void onset(bool release)noexcept {
    if(px(0x95)!=0x51600){if(!release)selectNote();noteWords();if(release)emitOff();else emitOn();return;}
    spx(0x97,x(0x46eae));
    for(unsigned i=0;i<17&&status==Status::applied;++i){noteWords();const auto next=bits(px(0x97))+1;if(next>bits(py(0x97))){if(release)wrapSelection(true);return;}
        spx(0x97,next);if(release)emitOff();else {sx(1,r_.part);sy(1,r_.partY);emitOn();r_.part=bits(x(1));r_.partY=bits(y(1));}}
 }
 // P5186A compiles each event to the original packed on/rest stream and
 // repositions the live cursor using the prior cycle length and elapsed word.
 void compile(Word flags)noexcept {
    spx(0x9f,flags);const unsigned destination=bits(py(0x9e));unsigned source=destination+0x81;
    if(bits(flags)&0xff0000){const auto row=std::min<unsigned>(0x47b4c,0x47b0d+(bits(flags)>>16));source=bits(x(row));}
    unsigned out=destination;I position=0;bool ended=false;
    for(unsigned n=0;n<512&&status==Status::applied;++n){
        const auto clock=py(0x9c),noteLength=py(0x9f);
        const auto factor=transfer(4*I(clock)*noteLength);
        const auto length=x(source++);if(length==-65536){sx(out++,-65536);ended=true;break;}
        I gate=roundProduct(length,factor);if(!gate)gate=1;sx(0x0e,gate);
        const auto duration=x(source++);sy(0x0e,duration);if(duration<0){status=Status::invalidSequence;break;}
        const I pairs=duration&0xfe0000,rest=duration-pairs;position+=pairs;
        const I left=(position&0xffff)?0x10000-(position&0xffff):0;
        const I first=left>rest?0:left;position+=first;
        const bool odd=(position>>16)&1;const I second=std::min<I>(rest-first,0x10000),third=rest-first-second;
        position+=rest-first;
        sx(0xb30,first);sx(0xb31,second);sx(0xb32,third);
        const auto slope1=odd?py(0xa0):px(0xa0),slope2=odd?px(0xa0):py(0xa0);
        const auto swung=transfer(4*(first*slope2+second*slope1+third*slope2));
        const auto ticks=roundProduct((duration&0xfe0000)+swung,clock);
        gate=std::min<I>(gate,ticks);
        const auto velocity=x(source++);sx(out++,I(velocity)+gate);sx(out++,gate-ticks);
    }
    if(!ended){status=Status::invalidSequence;return;}
    const auto clock=py(0x9c),old=px(0x9e);const auto cycle=transfer(2*I(clock)*transfer(position*0x1000000));spx(0x9e,cycle);
    I elapsed=I(py(0x9d))-old;for(unsigned n=0;n<16&&elapsed<0;++n)elapsed+=cycle;
    spy(0x9d,elapsed);unsigned cursor=destination;bool selected=false;
    for(unsigned n=0;n<4096&&status==Status::applied;++n){auto segment=x(cursor++);if(segment==-65536){cursor=destination;continue;}
        const auto duration=std::abs(I(segment))&0xffff;elapsed-=duration;if(elapsed>=0)continue;
        spx(0x9d,cursor);spx(0x9c,-elapsed);selected=true;
        r_.context.r5=Word(cursor);
        if(segment<=0){r_.context.r5=Word(r_.part+0xa1);sx(0x46eae,r_.part+0xa1);if(bits(py(0x97))!=r_.part+0xa1){onset(true);compact();}}break;}
    if(!selected)status=Status::invalidSequence;
 }
 // P5191F converts actual private user words, including the leading rest.
 // The editable length is stored in X47E4F; user data are interleaved by two
 // external words, not an assumed native ArpUserStep array layout.
 void user(Word flags)noexcept {
    spx(0x9f,flags);const auto destination=bits(py(0x9e))+0x81;
    const auto count=std::min<I>(x(0x47e4f),0x1f0000)+0x10000;
    const unsigned end=0x47e51+unsigned(floor<14>(count)+floor<1>(floor<14>(count)));
    sx(0x51913,end);sy(0x34,destination);unsigned source=0x47e51,out=destination;
    for(unsigned n=0;n<32&&source<end&&status==Status::applied;++n){
        unsigned next=source+6;I gap=y(0x16);
        while(next<end){next+=6;if(bits(x(next-2))&0x10000){next-=6;break;}gap+=y(0x16);}
        r_.context.r3=Word(next);
        const auto length=x(source),velocity=x(source+2),enabled=x(source+4);
        sx(out++,floor<7>(I(length)*gap));sy(out++,I(gap)*0x10000);
        sx(out++,(bits(enabled)&0x10000)?(velocity?velocity:0x10000):0);source=next;
    }
    sx(out,-65536);compile(x(destination+2)==0?4:0);
 }
 void markReleased()noexcept { // P517A6
    const unsigned base=r_.part+0xa1,end=bits(py(0x97));if(!keyRange(base,end))return;
    if(base==end)return;
    // The original post-increment comparison also visits the end word.
    for(unsigned at=base;at<=end;++at)if(bits(y(keyY(at)))&1){spx(0x9a,std::max<I>(I(px(0x9a))-1,0));sy(keyY(at),-65536);}
 }
 void holdCleanup()noexcept { // P517BC
    const unsigned base=r_.part+0xa1,end=bits(py(0x97));sx(0x46eae,base);if(!keyRange(base,end))return;
    bool anyDown=false;for(unsigned at=base;at<end;++at)anyDown|=(bits(y(keyY(at)))&1)==0;
    if(end>base)r_.context.n5=base>=0x4000?0x169:0;
    if(!anyDown&&end>base){markReleased();sx(0x46eb2,py(0x99));}
 }
 void keyOff()noexcept { // P51772, after ordinary note receive admission
    const unsigned base=r_.part+0xa1,end=bits(py(0x97));if(!keyRange(base,end))return;
    for(unsigned at=base;at<end;++at){if(x(at)!=r_.pitch||y(keyY(at))<0)continue;
        if(!py(0x95)&&!py(0x99)){spx(0x9a,std::max<I>(I(px(0x9a))-1,0));sy(keyY(at),-65536);return;}
        sy(keyY(at),bits(y(keyY(at)))|1u);
    }
 }
 void keyOn()noexcept { // P516AE, after the mode7 pass-through decision
    sx(1,r_.part);sy(1,r_.partY);
    if(!retireProgram(false))return;
    r_.partY=bits(y(1));r_.part=bits(x(1));r_.pitch=x(3);r_.velocity=y(3);
    sx(0x46eb2,0);if(py(0x99))holdCleanup();
    spx(0x115,0x7f0000);const unsigned base=r_.part+0xa1,end=bits(py(0x97));
    if(!keyRange(base,end)||end>=r_.part+0xb1)return;
    sy(keyY(end),r_.velocity);sx(end,r_.pitch);spy(0x97,end+1);
    const auto oldCount=px(0x9a);spx(0x9a,I(oldCount)+1);
    if(oldCount||x(0x46eb2)){
        r_.context.r5=px(0x9d);if(px(0x95)==0x51600){const auto segment=x(bits(px(0x9d)));r_.context.r5=store(I(*r_.context.r5)+1);if(segment!=-65536&&segment<=0)emitOn(true);}return;
    }
    sx(0x46eae,base);
    r_.context.r5=px(0x9d);
    if(end!=base){const auto segment=x(bits(px(0x9d)));if(segment!=-65536&&segment<=0)onset(true);}
    compact();r_.pitch=x(3);r_.velocity=y(3);
    auto lead=std::max<I>(floor<10>(store(I(y(0x54145))-y(0x55865))),0);spy(0x9b,lead);
    constexpr I unit=I(1)<<24;auto phase=I(y(0x53eb7))*unit+bits(y(0x53eb8))+floor<7>(2*I(y(0x53ec0))*lead);
    const auto unwrapped=phase;
    phase=dsp_lab::sign_extend(std::uint64_t(phase)&((std::uint64_t(1)<<56)-1)&~(std::uint64_t(1)<<46),56)*2;
    spx(0x9b,transfer(phase));
    if(x(0x53eba)<=0){spx(0x99,-65536);spx(0x9b,I(px(0x9b))-1);return;}
    const auto high=transfer(2*unwrapped);
    const auto fraction=store(2*I(high)*0xaaaaa);
    I elapsed=floor<1>(roundProduct(fraction,12)*unit);if(elapsed==6*unit)elapsed=-elapsed;
    spy(0x9d,transfer(elapsed));spy(0x96,0);spx(0x98,0);spy(0x98,0x51608);
    if(elapsed>=0){r_.context.r5=py(0x9e);sx(0x46eb0,x(bits(py(0x9e))));if(px(0x95)!=0x51600){selectNote();noteWords();}emitOn(true);}
    compile(px(0x9f));
 }
 void keyOnInput()noexcept { // P516A4
    sx(3,r_.pitch);sy(3,r_.velocity);const bool matrix=px(0x95)==0x51607;
    keyOn();if(matrix){r_.pitch=x(3);r_.velocity=y(3);call(Endpoint::matrixOn);}
 }
 void keyOffInput()noexcept { // P51768
    sx(3,r_.pitch);sy(3,r_.velocity);const bool matrix=px(0x95)==0x51607;
    keyOff();if(matrix){r_.pitch=x(3);r_.velocity=y(3);call(Endpoint::matrixOff);}
 }
 void resetKeys()noexcept {spx(0x97,r_.part+0xa1);spy(0x97,r_.part+0xa1);spx(0x9a,0);} // P51974
 void alignTransport()noexcept {spy(0x9d,y(0x48573));compile(px(0x9f));} // P51597
 void sustain(Word value)noexcept { // P5179C
    if(px(0x95)==0x51607){call(Endpoint::clearNotes,0,value);return;}
    spy(0x95,value);if(!value)markReleased();
 }
 void hold(Word value)noexcept {spy(0x99,value);markReleased();} // P51829
 void userChanged()noexcept {if(!(bits(px(0x9f))&0xff0000))spx(0x9f,2);} // P51915
 void mode(Word value)noexcept { // P51807
    if(!x(0x46ead))value=0;
    r_.velocity=value;
    const unsigned row=0x46eb3+(bits(value)>>16);if(row>0x46eba)return;
    const auto previous=px(0x95),next=y(row);spx(0x95,next);spx(0x117,0);
    if(previous==next)return;
    if(!value)call(Endpoint::modeOff,0,value);
    else if(!previous||previous==0x51600)call(Endpoint::modeOn,0,value);
 }
 // P514FD..51567: one original musical pulse. A gate boundary and the next
 // onset can execute in the same visit, in their original order.
 void pulse()noexcept {
    I remaining=I(px(0x9c))-1,elapsed=I(py(0x9d))+1;unsigned cursor=bits(px(0x9d));r_.context.r5=Word(cursor);spx(0x9c,remaining);spy(0x9d,elapsed);if(remaining>0)return;
    const auto start=bits(py(0x9e));
    for(unsigned n=0;n<1024&&status==Status::applied;++n){auto segment=x(cursor++);
        if(segment==-65536){cursor=start;elapsed=0;continue;}
        sx(0x46eb0,segment);remaining=segment>0?(bits(segment)&0xffff):std::abs(I(segment));
        r_.context.r5=Word(cursor);spx(0x9d,cursor);spx(0x9c,remaining);spy(0x9d,elapsed);
        if(segment>0){compact();if(bits(py(0x97))==bits(x(0x46eae)))return;onset(false);return;}
        onset(true);compact();if(remaining)return;
        cursor=bits(px(0x9d));elapsed=py(0x9d);
    }
    if(status==Status::applied)status=Status::invalidSequence;
 }
 // P5148C: clock input is the executing service's rawY35/36/37 and retained
 // per-part lookahead. The global musical phase must already have advanced.
 void service()noexcept {
    const I unit=I(1)<<24;const auto phase=I(y(0x35))*unit+bits(y(0x36));const auto rate=y(0x37),lead=py(0x9b);
    auto a=phase+floor<7>(2*I(rate)*lead);
    a=dsp_lab::sign_extend(std::uint64_t(a)&((std::uint64_t(1)<<56)-1)&~(std::uint64_t(1)<<46),56)*2;
    const auto low=store(a);
    const auto one=y(0x16);I history=I(px(0x9b))*unit-I(one)*unit;
    if(a<history)history=a;else history+=2*I(one)*unit;
    const bool tick=a>=history;if(tick)history=a;else history-=I(one)*unit;
    spx(0x9b,transfer(history));sx(0x46eb1,tick?one:0);
    if(tick){const auto reciprocal=x(0x53ebd);I time=floor<10>(I(y(0x55865))*unit)-floor<10>(2*I(low)*reciprocal)+I(lead)*unit;time*=1024;sy(0x54145,store(floor<24>(time)));}
    const auto target=y(0x5586b);spy(0x9b,lead<=target?std::min<I>(I(lead)+16,target):std::max<I>(I(lead)-16,target));
    sx(0x46eae,r_.part+0xa1);
    r_.context.r5=Word(r_.part+0xa1);
    auto flags=px(0x9f);if(bits(flags)&2)user(store(bits(flags)&~2u));
    flags=px(0x9f);if(bits(flags)&1)compile(store(bits(flags)&~1u));
    r_.partY=bits(y(0));r_.part=bits(x(0));
    if(bits(py(0x97))==bits(x(0x46eae))){call(Endpoint::clearNotes);return;}
    const auto counter=px(0x99);const auto reset=counter<0?transfer(-I(counter)*unit):0;
    spx(0x115,1);spx(0x99,reset);sx(0x46eaf,reset);if(reset)retrigger();
    if(!retireProgram(true))return;const auto program=lastProgram_;
    r_.context.r5=Word(program);
    r_.partY=bits(y(0));r_.part=bits(x(0));if(!py(0x99))sy(program+0x13,y(0x17));
    if(x(0x46eb1))pulse();
 }
private:
 bool keyRange(unsigned base,unsigned end)noexcept {if(base>0xbffff||end<base||end-base>16){status=Status::invalidSequence;return false;}return true;}
 const Read& original_;Consume& consumer_;Journal& writes_;Registers r_;unsigned lastProgram_=0;
};
enum class Operation {service,pulse,retrigger,compact,selectNote,compile,user,noteWords,
    keyOn,keyOff,sustain,hold,userChanged,mode,resetKeys,alignTransport};
template<class Read,class Consume> Status process(Operation op,Registers input,const Read& read,
        Consume&& consumer,Journal& writes,Word flags=0,Registers* output=nullptr)noexcept {
    if(input.part>0xbfe00||input.partY>0xbfe00||!wave_cache::word(input.pitch)||!wave_cache::word(input.velocity)||!wave_cache::word(flags))return Status::invalidInput;
    auto pending=writes;Machine<Read,std::remove_reference_t<Consume>> m(read,consumer,pending,input);
    switch(op){case Operation::service:m.service();break;case Operation::pulse:m.pulse();break;
    case Operation::retrigger:m.retrigger();break;case Operation::compact:m.compact();break;
    case Operation::selectNote:m.selectNote();break;case Operation::compile:m.compile(flags);break;
    case Operation::user:m.user(flags);break;case Operation::noteWords:m.noteWords();break;
    case Operation::keyOn:m.keyOnInput();break;case Operation::keyOff:m.keyOffInput();break;
    case Operation::sustain:m.sustain(flags);break;case Operation::hold:m.hold(flags);break;
    case Operation::userChanged:m.userChanged();break;case Operation::mode:m.mode(flags);break;
    case Operation::resetKeys:m.resetKeys();break;case Operation::alignTransport:m.alignTransport();break;}
    if(m.status==Status::applied){writes=pending;if(output)*output=m.registers();}return m.status;
}
} // namespace virion::ti2::arpeggiator
