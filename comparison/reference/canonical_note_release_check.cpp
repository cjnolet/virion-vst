#include <virion/ti2_canonical_note_release.hpp>
#include <virion/ti2_canonical_arpeggiator.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_note_release;
namespace v=virion::ti2;
namespace bus=virion::ti2::canonical_bus;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
template<class Read>struct ArpCalls {
 const Read*read;c::Result result{};unsigned count=0;
 template<class Forward,class Writes>v::canonical_arpeggiator::Status operator()(unsigned entry,c::Registers&r,const Forward&,Writes&writes)noexcept {
  if(entry!=0x53569)return v::canonical_arpeggiator::Status::unsupportedCall;const auto status=c::process(c::Entry::queued53569,r,*read,writes,result);if(status==c::Status::applied){++count;return v::canonical_arpeggiator::Status::applied;}return status==c::Status::missingWord?v::canonical_arpeggiator::Status::missingWord:status==c::Status::capacity?v::canonical_arpeggiator::Status::capacity:status==c::Status::unsupportedAddressing?v::canonical_arpeggiator::Status::unsupportedAddressing:status==c::Status::invalidAddress?v::canonical_arpeggiator::Status::invalidAddress:status==c::Status::budgetExceeded?v::canonical_arpeggiator::Status::budgetExceeded:v::canonical_arpeggiator::Status::invalidInput;
 }
};
static_assert(!g_useJIT,"Matching interpreter reference required");
int main(int argc,char** argv){try {
    if(argc!=2)return 2;
    DefaultMemoryValidator validator;Peripherals56367 py;Peripherals56362 px(&py);
    Memory original(validator,0x100000,0x100000,0x20000);
    auto dspOwner=std::make_unique<DSP>(original,&px,&py);auto& dsp=*dspOwner;
    cm::Owner native;
    {
        s::Owner initial;if(initial.freshOsTirusAllocation()!=s::Status::applied)return 2;
        std::vector<cm::Seed> seeds;std::ifstream input(argv[1]);unsigned area,address,value;
        while(input>>std::hex>>area>>address>>value) {
            original.set(EMemArea(area),address,value);
            seeds.push_back({area==0?cm::Area::p:area==1?cm::Area::x:cm::Area::y,address,s::rc::pointer(value)});
        }
        if(!input.eof()||initial.load(seeds.data(),seeds.size())!=s::Status::applied)return 2;
        native=initial.memory();
    }
    const auto fixture=[&](cm::Area area,unsigned address,int value){
        original.set(area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P,address,unsigned(value)&0xffffffu);
        if(native.write(area,address,value)!=cm::Status::applied)throw std::runtime_error("fixture");
    };
    const auto wr=[&](EReg reg,unsigned value){dsp.writeReg(reg,TReg24(value&0xffffffu));};
    const auto reg=[&](EReg which){TReg24 value;dsp.readReg(which,value);return unsigned(value.var);};
    const auto acc=[&](EReg which){TReg56 value;dsp.readReg(which,value);return dsp_lab::sign_extend(std::uint64_t(value.var)&0xffffffffffffffULL,56);};
    std::mt19937 random(53569536);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,releases=0,transients=0,queued=0,physical=0,arpCalls=0,originalArpCalls=0,echoes=0,originalEchoes=0;bus::Peripherals peripherals;
    constexpr std::array<c::Entry,4> entries{{c::Entry::physical5356B,c::Entry::queued53569,c::Entry::queued53DF1,c::Entry::enqueue53D44}};
    for(unsigned scene=0;scene<640;++scene){
        const auto entry=scene>=512?c::Entry(0x515bf):entries[scene%4];const unsigned part=scene&8?0x3000:0x74040,partY=part<0x4000?part:part+0x169,program=0x79000,note=scene/4%128;
        for(unsigned i=0;i<0x300;++i){fixture(cm::Area::x,part+i,0);if(part<0x4000)fixture(cm::Area::y,part+i,0);}
        for(unsigned i=0;i<0x3f;++i)fixture(cm::Area::x,program+i,0);
        fixture(cm::Area::x,part+0x126,int(program));fixture(cm::Area::x,part+0x117,scene&16?0x10000:0);fixture(cm::Area::x,program+2,0x100000);fixture(cm::Area::x,program+0x3e,int(part));
        fixture(cm::Area::x,0x54133,scene&32?int(program):0);fixture(cm::Area::x,0x54132,word());fixture(cm::Area::x,0x54136,word());
        for(unsigned i=0;i<0x3f;++i)fixture(cm::Area::x,0x1f38+i,*native.read(cm::Area::x,program+i));
        fixture(cm::Area::x,0x49236,int(std::array<unsigned,6>{{0,1,2,17,54,55}}[scene/4%6]));fixture(cm::Area::x,0x4923b,std::array<int,4>{{0,0x10000,0x7f0000,-0x10000}}[scene/24%4]);
        for(unsigned i=0;i<55;++i){const unsigned at=0x50+0x32*i;fixture(cm::Area::x,at+0x2c,int((scene+i)%3?part:part+0x400));fixture(cm::Area::x,at+0x2e,int(i%3?note:(note+12)%128)*0x10000);fixture(cm::Area::y,at+0x2c,std::array<int,9>{{-0x40000,-0x20000,-0x10000,0,0x10000,0x20000,0x30000,0x40000,0x50000}}[(scene/4+i)%9]);fixture(cm::Area::y,at+0x2f,word());}
        const int cursor=0x4c800+int(scene%32)*32;fixture(cm::Area::x,0x53c55,cursor);fixture(cm::Area::x,0x53c57,cursor+int(std::array<unsigned,4>{{0,96,128,256}}[scene/16%4]));fixture(cm::Area::x,0x53c60,scene/4%3==0?1:0);
        fixture(cm::Area::x,0x53c5c,std::array<int,3>{{0,int(program),0x7a000}}[scene/12%3]);fixture(cm::Area::x,0x53c5d,std::array<int,3>{{0,int(program),0x7a000}}[scene/36%3]);
        fixture(cm::Area::x,0x485a4,scene&64?1:0);fixture(cm::Area::x,0x485a6,std::array<int,4>{{0,1,0x555,0xfff}}[scene/48%4]);fixture(cm::Area::x,0x485a7,scene&128?-1:0);
        for(unsigned i=0;i<12;++i){fixture(cm::Area::x,0x49b3e +i,1+int((scene+i)%2));fixture(cm::Area::x,0x49b50+i,word());fixture(cm::Area::x,0x49b32+i,word());}
        fixture(cm::Area::x,part+0x95,scene&1?0x51607:0x51608);fixture(cm::Area::x,0x48113,scene>=512&&scene&2?1:0);
        fixture(cm::Area::x,part+0x116,int(scene%16)*0x10000);fixture(cm::Area::x,0x482be,scene/5%3==0?-1:0);fixture(cm::Area::y,0x48467,scene&4?1:0);fixture(cm::Area::y,0x48466,int(scene/4%16)*0x10000);fixture(cm::Area::x,0x480c9,int(scene/8%16)*0x10000);fixture(cm::Area::x,0x29,0x4c800+int(scene%640));
        px.write(0xffffc2,0x40);const bus::Seed seed{c::Space::x,0xffffc2,s::rc::pointer(px.read(0xffffc2,Instruction(0)))};if(peripherals.prepareActual(&seed,1)!=bus::Status::applied)return 2;
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.m[0]=0xffffff;initial.r[1]=part;initial.r[4]=partY;initial.x0=word();initial.x1=word();initial.y1=int(note)*0x10000;initial.y0=0x640000;initial.a=123;initial.b=-456;
        const bus::ReadView read{&native,&peripherals};ArpCalls<decltype(read)> calls{&read};
        for(unsigned tick=0;tick<3;++tick){
            initial.r[1]=part;initial.r[4]=partY;initial.y1=int(note)*0x10000;initial.y0=0x640000;
            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<100000){if(scene>=512&&unsigned(dsp.getPC().var)==0x53569)++originalArpCalls;if(scene>=512&&unsigned(dsp.getPC().var)==0x523ed)++originalEchoes;dsp.execInterpreter();}if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();c::Result output;auto status=c::Status::applied;
            if(scene>=512){const auto before=calls.count;calls.result={};v::canonical_arpeggiator::Result arp;const auto actual=v::canonical_arpeggiator::process(v::canonical_arpeggiator::Entry::off515BF,result,read,*writes,calls,arp);if(actual!=v::canonical_arpeggiator::Status::applied){std::cerr<<"arp native scene="<<scene<<" status="<<unsigned(actual)<<'\n';return 1;}output=arp.released;arpCalls+=arp.noteOffs;echoes+=arp.echoes;if(calls.count!=before)throw std::runtime_error("native release escaped to external arp policy");}
            else status=c::process(entry,result,read,*writes,output);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));releases+=output.releases;transients+=output.transients;queued+=output.queued;physical+=output.physical;
        if(bus::publish(native,peripherals,*writes)!=bus::Status::applied)throw std::runtime_error("publication");
        for(unsigned i=0;i<8;++i)for(unsigned bank=0;bank<3;++bank){
            const auto expected=bank==0?result.r[i]:bank==1?result.m[i]:result.n[i];const auto actual=reg(EReg((bank==0?Reg_R0:bank==1?Reg_M0:Reg_N0)+i));++checked;
            if(expected!=actual){std::cerr<<"register scene="<<scene<<" bank="<<bank<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}
        }
        for(unsigned i=0;i<4;++i){const auto expected=std::array<int,4>{{result.x0,result.x1,result.y0,result.y1}}[i],actual=s::rc::pointer(reg(EReg(Reg_X0+i)));++checked;if(expected!=actual){std::cerr<<"data scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(unsigned i=0;i<2;++i){const auto expected=i?result.b:result.a,actual=acc(i?Reg_B:Reg_A);++checked;if(expected!=actual){std::cerr<<"accumulator scene="<<scene<<" index="<<i<<" native="<<std::hex<<expected<<" original="<<actual<<'\n';return 1;}}
        for(auto area:{cm::Area::x,cm::Area::y,cm::Area::p})for(unsigned at=0;at<(area==cm::Area::x?cm::Owner::end:cm::Owner::externalBegin);++at){
            if(area==cm::Area::p&&at>=0x1ef0&&at<=0x1ef2)continue;
            const auto expected=native.read(area,at);const auto actual=s::rc::pointer(original.get(area==cm::Area::x?MemArea_X:area==cm::Area::y?MemArea_Y:MemArea_P,at));++checked;
            if(!expected||*expected!=actual){std::cerr<<"memory scene="<<scene<<" area="<<unsigned(area)<<" address="<<std::hex<<at<<" native="<<(expected?*expected:0)<<" original="<<actual<<'\n';return 1;}
        }
        if(peripherals.read(c::Space::x,0xffffc2)!=s::rc::pointer(px.read(0xffffc2,Instruction(0))))throw std::runtime_error("release echo peripheral mismatch");++checked;
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);
        if(reg(Reg_SP)!=(0u)||unsigned(stackCount.var)!=(0u)||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    if(!releases||!transients||!queued||!physical||!arpCalls||originalArpCalls!=arpCalls||!echoes||echoes!=originalEchoes)throw std::runtime_error("missing release/queue/arp controls");
    std::cout<<"PASS native note release scenes=640 retainedVisits="<<visits<<" releases="<<releases<<" transients="<<transients<<" queued="<<queued<<" physical="<<physical<<" arpCalls="<<arpCalls<<" originalArpCalls="<<originalArpCalls<<" echoes="<<echoes<<" originalEchoes="<<originalEchoes<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independent physical RAM and complete represented State, actual note-off/queue/part/key-scale owners and arp release join; native MIDI echo and I/O join, not incoming MIDI frontend or ordinary playback qualification\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}
