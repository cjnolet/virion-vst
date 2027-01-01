#include <virion/ti2_canonical_program_note.hpp>
#include <virion/ti2_canonical_startup.hpp>
#include <virion/ti2_canonical_frame_utilities.hpp>
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
using namespace dsp56k;
namespace c=virion::ti2::canonical_program_note;
namespace bus=virion::ti2::canonical_bus;
namespace cm=virion::ti2::canonical_memory;
namespace s=virion::ti2::canonical_startup;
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
    std::mt19937 random(53405305);const auto word=[&](){return s::rc::pointer(random()&0xffffffu);};
    auto writes=std::make_unique<c::Journal>();std::uint64_t checked=0;unsigned visits=0,maximumWrites=0,phaseHits=0,phaseMisses=0,immediate=0,delayed=0,pending=0;std::array<unsigned,4> positives{};unsigned queuedOn=0,queuedOff=0,retainedAlloc=0,oddStore=0;
    constexpr std::array<c::Entry,4> entries{{c::Entry::on547DA,c::Entry::body547E5,c::Entry::off5483D,c::Entry::body5483F}};
    for(unsigned scene=0;scene<576;++scene){
        const auto entry=scene>=512?c::Entry::body547E5:entries[scene%entries.size()];const unsigned part=scene&8?0x1f38:0x72040,partY=part<0x4000?part:part+0x169,program=0x79000,physical=0x50,expanded=0x82000,work=0x74000;
        for(unsigned at=0x1f38;at<=0x1f8b;++at)fixture(cm::Area::x,at,0);
        for(unsigned at=0;at<0x300;++at){fixture(cm::Area::x,part+at,0);if(part<0x4000)fixture(cm::Area::y,part+at,0);}
        for(unsigned at=0;at<0x40;++at){fixture(cm::Area::x,work+at,0);fixture(cm::Area::x,0x74100+at,0);fixture(cm::Area::x,0x74200+at,0);}
        fixture(cm::Area::x,0x1f3b,scene/10%3==0?0x80000:0x30000);fixture(cm::Area::x,0x1f3a,0x100000);fixture(cm::Area::x,0x1f76,part);fixture(cm::Area::x,part+0x126,program);fixture(cm::Area::x,0x54133,program);fixture(cm::Area::x,0x54132,program);fixture(cm::Area::x,0x54136,0x100000);
        fixture(cm::Area::x,0x1f52,int(scene%1536));fixture(cm::Area::x,0x1f5b,int(scene%40)*0x10000);fixture(cm::Area::x,0x1f44,scene&16?0x74100:0);fixture(cm::Area::x,0x74103,0x74200);fixture(cm::Area::x,0x1f43,scene&32?0x74100:0);fixture(cm::Area::x,0x54134,scene&64?0x74200:0);fixture(cm::Area::x,0x54135,work);fixture(cm::Area::x,0x1f46,scene&128?0x74200:0);fixture(cm::Area::x,0x1f47,scene&128?0x74200:0);
        fixture(cm::Area::x,0x53983,0x80000);fixture(cm::Area::x,0x53984,0x10000);fixture(cm::Area::x,0x53b03,0x53983);fixture(cm::Area::x,0x53b04,0x53985);fixture(cm::Area::x,0x53b05,0x53b03);fixture(cm::Area::x,0x53b06,0x10000);fixture(cm::Area::x,0x1f8a,0);
        fixture(cm::Area::x,physical+0x2b,expanded);fixture(cm::Area::x,expanded+0x33,work);fixture(cm::Area::y,work+7,int(scene/10%5)*0x10000);fixture(cm::Area::y,work+8,int(scene/20%6)*0x10000);fixture(cm::Area::x,2,physical);fixture(cm::Area::y,2,expanded);
        fixture(cm::Area::x,0x547d8,int(scene%128)*0x10000);fixture(cm::Area::x,0x547d9,int(1+scene%127)*0x10000);fixture(cm::Area::x,part+0xf,scene&16?0x10000:0);fixture(cm::Area::y,0x4848f,0x48490+int(scene%17));fixture(cm::Area::x,0x5ccea,0x5cceb+int(scene%17));fixture(cm::Area::y,0x17,0x7fffff);
        fixture(cm::Area::x,0x49a61,word());fixture(cm::Area::x,0x4c000,word());fixture(cm::Area::x,0x4c001,word());
        for(unsigned i=0;i<16;++i){const unsigned at=0x49a62+5*i;fixture(cm::Area::x,at,(scene&16)&&i%3==0?int(i+1):0);fixture(cm::Area::x,at+1,i%2?int(part):int(part+0x400));for(unsigned f=2;f<5;++f)fixture(cm::Area::x,at+f,word());}
        fixture(cm::Area::x,0x55248,std::array<int,4>{{0,0x700000,0x7f0000,0x7fffff}}[scene/10%4]);fixture(cm::Area::x,0x55865,0x10000);fixture(cm::Area::x,0x54145,0x10000+std::array<int,5>{{-1024,0,32768,65536,0x1fffff}}[scene/20%5]);fixture(cm::Area::y,0x2a,64);
        fixture(cm::Area::x,0x54141,scene/30%3==0?1:0);fixture(cm::Area::x,0x548d8,int(scene%8)*0x10000);fixture(cm::Area::x,0x548d4,scene&32?0x300000:0);fixture(cm::Area::x,0x54144,scene&16?1:0);fixture(cm::Area::x,0x54142,int(scene%3));fixture(cm::Area::x,0x545fc,0);fixture(cm::Area::x,0x548cf,0x100000);fixture(cm::Area::x,0x548db,0);fixture(cm::Area::x,0x548d5,0x20000);
        const unsigned k=scene/4;
        fixture(cm::Area::y,0x16,1);fixture(cm::Area::x,0x54136,k%13==0?0:1);fixture(cm::Area::x,0x48293,k%17==0?1:0);
        fixture(cm::Area::x,part+0x37,k%19==0?1:0);fixture(cm::Area::x,part+0x38,k%7==0?0:1);
        fixture(cm::Area::x,part+4,int(k%5));fixture(cm::Area::x,part+6,k%3?3:0);fixture(cm::Area::x,part+0x39,int(k)*37);fixture(cm::Area::x,part+3,0x30000);
        fixture(cm::Area::x,part+0xb,work);fixture(cm::Area::x,part+0x1b,k%4==0?0:0x74300);
        fixture(cm::Area::x,0x55c5d,k%2);fixture(cm::Area::x,0x55c5c,int(k%4)*0x10000);fixture(cm::Area::x,0x55c62,int(k%3)-1);
        fixture(cm::Area::x,0x55868,0x10000);fixture(cm::Area::x,0x53c58,0);fixture(cm::Area::x,0x548d4,k%7==0?0x400000:0);
        fixture(cm::Area::x,0x53c60,k%11==0?1:0);fixture(cm::Area::x,0x53c5c,k%3==0?int(program):0);fixture(cm::Area::x,0x53c5d,k%5==0?int(program):0);
        fixture(cm::Area::x,0x53c55,0x4c800);fixture(cm::Area::x,0x53c57,0x4d800);
        for(unsigned n=0;n<3;++n){const unsigned p=work+0x100*n;fixture(cm::Area::x,p,program);fixture(cm::Area::x,p+2,n==2?0:int(p+0x100));fixture(cm::Area::x,p+7,int(k%6)*0x10000);fixture(cm::Area::x,p+9,n==1&&k%3==0?int((scene+3)%128)*0x10000:int(scene%128)*0x10000);fixture(cm::Area::x,p+0xa,0x450000);fixture(cm::Area::x,p+0xb,0x330000);fixture(cm::Area::x,p+0xd,17);fixture(cm::Area::x,p+0xc,19);}
        for(unsigned n=0;n<2;++n){const unsigned p=0x74300+3*n;fixture(cm::Area::x,p,n?0:int(p+3));fixture(cm::Area::x,p+1,int((scene+(n?0:2))%128)*0x10000);fixture(cm::Area::x,p+2,int(20+n)*0x10000);}
        if(scene>=512){constexpr int counts[]{-0x800000,-1,0,0xffff,0x10000,0x30000,0xf0000,0x1f0000};fixture(cm::Area::x,0x55c5c,counts[(scene-512)%8]);fixture(cm::Area::x,0x55c5d,0);fixture(cm::Area::x,0x1f3b,0x80000);}
        c::Registers initial;for(unsigned i=0;i<8;++i){initial.r[i]=random()&0xffffffu;initial.n[i]=random()&0xffffffu;initial.m[i]=scene&16?0x12ffff:0xffffff;}
        initial.r[0]=physical;initial.r[1]=part;initial.r[4]=partY;initial.r[5]=expanded;
        initial.x0=word();initial.x1=word();initial.y1=int(scene%128)*0x10000;initial.y0=int(1+scene%127)*0x10000;initial.a=123;initial.b=-456;
        const auto read=[&](c::Space area,unsigned at){return native.read(area,at);};
        for(unsigned tick=0;tick<3;++tick){
            // These are actual entry arguments supplied anew by each caller;
            // program/work scratch returned by the previous visit is retained
            // only in registers that the next caller does not overwrite.
            initial.r[0]=physical;initial.r[1]=part;initial.r[4]=partY;initial.r[5]=expanded;initial.y1=int(scene%128)*0x10000;initial.y0=int(1+scene%127)*0x10000;

            wr(Reg_SR,0x300);wr(Reg_LA,0x12345);wr(Reg_LC,7);wr(Reg_SP,0);if(!dsp.writeReg(Reg_SC,TReg5(0)))return 2;
            for(unsigned i=0;i<8;++i){wr(EReg(Reg_R0+i),initial.r[i]);wr(EReg(Reg_M0+i),initial.m[i]);wr(EReg(Reg_N0+i),initial.n[i]);}
            for(unsigned i=0;i<4;++i)wr(EReg(Reg_X0+i),unsigned(std::array<int,4>{{initial.x0,initial.x1,initial.y0,initial.y1}}[i]));
            dsp.writeReg(Reg_A,TReg56(std::uint64_t(initial.a)&0xffffffffffffffULL));dsp.writeReg(Reg_B,TReg56(std::uint64_t(initial.b)&0xffffffffffffffULL));
            original.set(MemArea_P,0x1ef0,0xbf080);original.set(MemArea_P,0x1ef1,unsigned(entry));original.set(MemArea_P,0x1ef2,0xc1ef2);dsp.setPC(0x1ef0);
            const unsigned stop=0x1ef2;
            const auto beforeCreated=phaseHits,beforeRetargeted=phaseMisses,beforeReleased=immediate,beforeRestored=delayed,beforeRemoved=pending,beforeRetained=retainedAlloc,beforeQueuedOn=queuedOn,beforeQueuedOff=queuedOff;
            unsigned steps=0;do{const auto pc=unsigned(dsp.getPC().var);for(unsigned i=0;i<entries.size();++i)positives[i]+=pc==unsigned(entries[i]);queuedOn+=pc==0x53d27;queuedOff+=pc==0x53d44;retainedAlloc+=pc==0x5480f;oddStore+=pc==0x54838;phaseHits+=pc==0x547f8;phaseMisses+=pc==0x54825;immediate+=pc==0x5485f;delayed+=pc==0x54877;pending+=pc==0x5488e;dsp.execInterpreter();}while(unsigned(dsp.getPC().var)!=stop&&++steps<100000);if(unsigned(dsp.getPC().var)!=stop)throw std::runtime_error("original watchdog");
            auto result=initial;writes->clear();c::Result output;
            const auto status=c::process(entry,result,read,*writes,output);
            if(status!=c::Status::applied){std::cerr<<"native scene="<<scene<<" tick="<<tick<<" status="<<unsigned(status)<<'\n';return 1;}

            if(output.created!=phaseHits-beforeCreated||output.retargeted!=phaseMisses-beforeRetargeted||output.released!=immediate-beforeReleased||output.restored!=delayed-beforeRestored||output.removed!=pending-beforeRemoved||output.retained!=retainedAlloc-beforeRetained||output.queued!=bool(queuedOn-beforeQueuedOn||queuedOff-beforeQueuedOff))throw std::runtime_error("native/original program-note call count mismatch");
            maximumWrites=std::max(maximumWrites,unsigned(writes->size()));
        if(native.publish(*writes)!=cm::Status::applied)throw std::runtime_error("publication");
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
        TReg5 stackCount;dsp.readReg(Reg_SC,stackCount);
        if(reg(Reg_SP)!=0u||unsigned(stackCount.var)!=0u||reg(Reg_LA)!=0x12345||reg(Reg_LC)!=7||dsp.hasPendingInterrupts())throw std::runtime_error("stack/loop/IRQ boundary mismatch");
            initial=result;++visits;
        }
    }
    for(auto n:positives)if(!n)throw std::runtime_error("missing entry positive");
    if(!queuedOn||!queuedOff||!retainedAlloc||!oddStore||!phaseHits||!phaseMisses||!immediate||!delayed||!pending)throw std::runtime_error("missing program-note branch positive");
    std::cout<<"PASS native program note scenes=576 retainedVisits="<<visits<<" createVisits="<<phaseHits<<" retargets="<<phaseMisses<<" releaseVisits="<<immediate<<" restoreVisits="<<delayed<<" removeVisits="<<pending<<" queuedOn="<<queuedOn<<" queuedOff="<<queuedOff<<" retainedAlloc="<<retainedAlloc<<" oddStore="<<oddStore<<" checks="<<checked<<" maximumWrites="<<maximumWrites<<" maxError=0; independent RAM/register-State, unmodified program notes, no ordinary streaming qualification\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}return 0;}
