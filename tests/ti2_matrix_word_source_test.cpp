#include "virion/ti2_part_control_owner.hpp"
#include "virion/ti2_matrix_word_source.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace mw=virion::ti2::matrix_words;
namespace pc=virion::ti2::part_control;
namespace so=virion::ti2::source_owner;
static mw::Resources resources(){
 mw::Resources r;for(auto& s:r.sources)s={0x481c0,0x51dc0,false};
 constexpr std::array<unsigned,21> bodies{{0x51e0a,0x51e0d,0x51e10,0x51e13,0x51e16,0x51e19,0x51e1c,0x51e1f,0x51e27,0x51e2f,0x51e3b,0x51e45,0x51e4d,0x51e54,0x51e5b,0x51e62,0x51e66,0x51e6a,0x51e80,0x51e96,0x51ead}};
 for(unsigned i=0;i<21;++i)r.sources[19+i]={0x481c2+i*2,bodies[i],true};
 for(unsigned i=0;i<16;++i)r.noteWave[i]=0x100000+int(i)*1024;assert(r.valid());return r;
}
static pc::PartSnapshot part(){
 pc::PartSnapshot p;p.originalR1=0x72040;
 const auto x=[&](unsigned at)->mw::Word&{return p.x[at+0x40];};
 const auto y=[&](unsigned at)->mw::Word&{return p.y[at+0x40];};
 x(0xb2)=x(0xca)=x(0xcb)=y(0xb2)=1;
 constexpr std::array<unsigned,6> slots{{0xb4,0xb6,0xb8,0xbc,0xbe,0xc0}};
 for(auto at:slots)x(at)=0x51e0a;
 for(unsigned i=0;i<20;++i){x(0xc1+i)=0x100000;y(0xc1+i)=int(3*i);x(0xd5+3*i)=0x481c0;}
 return p;
}
struct Policy {
 unsigned calls=0,failAt=0;bool feedback=false;
 std::array<mw::Publication,20> last{};
 bool operator()(const mw::Publication& p,pc::PartSnapshot& part,pc::Expanded&,mw::Globals& globals,mw::SourceWords& sources)noexcept {
  last[calls%last.size()]=p;++calls;
  globals.notificationMarks[p.route]=int(calls);
  part.y[0x40+0x110]=int(calls);
  if(feedback)sources[6]=0x123456;
  return calls!=failAt;
 }
};
static bool same(const mw::Globals& a,const mw::Globals& b){
 return a.notificationMarks==b.notificationMarks&&a.revision55FE4==b.revision55FE4&&a.activeSource481A9==b.activeSource481A9&&a.oldSourceXB4F==b.oldSourceXB4F&&a.inputX5==b.inputX5&&a.maskedY5==b.maskedY5&&a.savedPartX4==b.savedPartX4&&a.savedPartY4==b.savedPartY4;
}
static auto words(const so::State& s){
 std::array<std::int64_t,34> r{};unsigned i=0;for(const auto& e:s.envelopes)for(auto v:{e.envelope.level48,std::int64_t(e.envelope.stage),std::int64_t(e.marker),e.timer48})r[i++]=v;
 for(const auto& l:s.lfos)for(auto v:{l.rateBasis,l.unusedY0,l.phase,l.phaseHistory,l.waveHistory,l.randomHistory})r[i++]=v;return r;
}
int main(){
 auto r=resources();
 std::array<std::uint8_t,mw::Resources::byteSize> encoded{};
 const auto put=[&](unsigned offset,unsigned value,unsigned width=4){for(unsigned byte=0;byte<width;++byte)encoded[offset+byte]=std::uint8_t(value>>(8*byte));};
 const std::array<unsigned,8> header{{0x53574d56,1,40,16,0x481eb,0x48490,20,8}};
 for(unsigned i=0;i<8;++i)put(4*i,header[i]);
 for(unsigned i=0;i<40;++i){put(32+12*i,r.sources[i].descriptor);put(36+12*i,r.sources[i].callback);put(40+12*i,unsigned(r.sources[i].dynamic));}
 for(unsigned i=0;i<16;++i)put(512+3*i,unsigned(r.noteWave[i])&0xffffff,3);
 const auto parsed=mw::Resources::parse(encoded.data(),encoded.size());assert(parsed&&parsed->noteWave==r.noteWave);
 assert(!mw::Resources::parse(nullptr,encoded.size())&&!mw::Resources::parse(encoded.data(),encoded.size()-1));
 put(40,2);assert(!mw::Resources::parse(encoded.data(),encoded.size()));put(40,0);
 put(32,0);assert(!mw::Resources::parse(encoded.data(),encoded.size()));put(32,0x481c0);
 put(0,0);assert(!mw::Resources::parse(encoded.data(),encoded.size()));put(0,header[0]);
 auto p=part();pc::Expanded ex;mw::Globals g;mw::Inputs in{0x500001,0x600123,0,{}};
 mw::SourceWords values{{0x100123,0x200345,0,0,0x333333,-1,0x444555}};
 mw::RejectReceiver reject;
 assert(mw::service(p,ex,g,values,in,r,reject)==mw::Status::applied);
 assert(p.readY(0xb3)==0x100000&&p.readY(0xb9)==0x333200&&p.readY(0xba)==-512);
 assert(g.revision55FE4==20*0x201);
 for(unsigned i=0;i<7;++i)assert(ex.at(0x2b+i)==values[i]);
 // Actual target offset aliases, retained negative state and repeated identical
 // source notifications remain distinct from rebuilding a normalized sum.
 for(unsigned i=0;i<20;++i)p.y[0x40+0xc1+i]=0;
 for(unsigned i=0;i<20;++i)p.x[0x40+0xd5+3*i]=0x47c08;
 Policy policy;policy.feedback=true;p.x[0x40+0xb6]=0x51e1c;
 assert(mw::service(p,ex,g,values,in,r,policy)==mw::Status::applied);
 assert(policy.calls==20&&p.readY(0xb5)==0x123400);
 const auto oldP=p;const auto oldEx=ex;const auto oldG=g;const auto oldValues=values;const auto oldPolicy=policy;
 policy.failAt=policy.calls+2;const auto failingPolicy=policy;
 assert(mw::service(p,ex,g,values,in,r,policy)==mw::Status::unsupportedReceiver);
 assert(p.x==oldP.x&&p.y==oldP.y&&ex.cells==oldEx.cells&&same(g,oldG)&&values==oldValues&&policy.calls==failingPolicy.calls);
 policy=oldPolicy;
 auto missing=in;missing.noteX2E.reset();p.x[0x40+0xb6]=0x51e2f;const auto missingP=p;
 assert(mw::service(p,ex,g,values,missing,r,policy)==mw::Status::missingSource);
 assert(p.x==missingP.x&&p.y==missingP.y&&same(g,oldG)&&policy.calls==oldPolicy.calls);
 p=oldP;
 // The original negative extension reads live cells256 addresses before the
 // ordinary note wave, including the reachable note0 minus5 case.
 assert(!mw::source(38,values,in,r,0,0));
 in.negativeNoteWaveX48390.emplace();in.negativeNoteWaveX48390->fill(0x400000);
 assert(mw::source(38,values,in,r,0,0)==0x30000);
 assert(mw::source(36,values,in,r,0,0)==r.noteWave[0]/128);
 in.noteX2E=0x3c0000;assert(mw::source(28,values,in,r,0,0)==0);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<4096;++i){values[0]=int(i*123);assert(mw::service(p,ex,g,values,in,r,policy)==mw::Status::applied);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 // Explicit canonical matrix context now admits source-owner matrix flags.
 p=part();for(unsigned lane=0;lane<3;++lane){const int at=-0x27+int(lane)*8;p.x[unsigned(at+1+0x40)]=0x4f51a;}
 std::array<virion::ti2::amp_envelope::Descriptor,8> shared{};auto sourcePart=pc::sourcePart(p,shared);assert(sourcePart);
 so::State state;assert(so::initializeEnvelopes(state,*sourcePart,0));
 virion::ti2::lfo_words::Resources lfo;
 const auto initial=words(state);const auto initialP=p;const auto initialG=g;auto plain=*sourcePart;plain.matrixEnabled=plain.lfo1Matrix=plain.lfo2Matrix=0;
 auto expectedState=state;const auto plainOutput=so::service(expectedState,plain,2,lfo);assert(plainOutput);
 assert(!so::service(state,*sourcePart,2,lfo)&&words(state)==initial);
 assert(so::serviceMatrix(state,*sourcePart,2,lfo,p,ex,g,in,r,reject));
 assert(words(state)==words(expectedState));
 p=initialP;g=initialG;state={};assert(so::initializeEnvelopes(state,*sourcePart,0));
 for(unsigned i=0;i<20;++i)p.x[0x40+0xd5+3*i]=0x47c08;
 const auto failedP=p;Policy failing;failing.failAt=2;
 assert(!so::serviceMatrix(state,*sourcePart,2,lfo,p,ex,g,in,r,failing));
 assert(words(state)==initial&&p.x==failedP.x&&p.y==failedP.y&&same(g,initialG)&&failing.calls==0);
 std::cout<<"PASS canonical matrix sources, route aliases, feedback ordering, explicit receivers, source-owner rollback and zero allocations\n";
}
