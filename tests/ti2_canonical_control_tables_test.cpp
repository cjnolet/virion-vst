#include "virion/ti2_canonical_control_registers.hpp"
#include "virion/ti2_live_controls.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <iostream>
namespace ms=virion::ti2::matrix_source_receivers;
namespace mw=virion::ti2::matrix_words;
namespace mp=virion::ti2::matrix_primary;
namespace pc=virion::ti2::part_control;
namespace so=virion::ti2::source_owner;
static virion::ti2_control_receivers::Metadata metadata(bool mismatch=false) {
 using M=virion::ti2_control_receivers::Metadata;std::array<std::uint8_t,M::byteSize> b{};
 const auto put=[&](unsigned at,unsigned value){for(unsigned i=0;i<4;++i)b[4*at+i]=std::uint8_t(value>>(8*i));};
 for(unsigned i=0;i<8;++i)put(i,M::header[i]);for(unsigned i=0;i<512;++i)put(8+2*i,i==153?0x51afb:0x101);
 for(auto r:virion::ti2::primary_receivers::receivers)put(8+2*r.ordinal,r.callback);
 for(auto r:virion::ti2::lfo_control::receivers)put(8+2*r.ordinal,r.callback);
 for(auto r:pc::receivers)put(8+2*r.ordinal,r.callback);
 put(8+2*64,0x535a3);put(8+2*65,0x519b4);put(8+2*66,0x519b4);put(9+2*39,1);put(8+2*39,0x4fe92);put(8+2*37,0x4fe8d);for(auto r:mw::depthReceivers)put(8+2*r.ordinal,r.callback);
 for(auto r:virion::ti2::canonical_matrix_routes::sources)put(8+2*r.ordinal,r.callback);
 for(auto r:mw::depthReceivers)put(8+2*(r.ordinal-1),0x51cb9+5*r.route);
 if(mismatch)put(8+2*68,0x4f76a);
 auto m=M::parse(b.data(),b.size());assert(m);return *m;
}
static ms::Resources resources() {
 ms::Resources r;
 r.primary.mixX[0]=r.primary.mixY[0]=0x400000;
 r.lfo.waves={0x4f51a,0x334,0x4f4eb,0x4f525,0x4f549,0x4f55c};r.lfo.exponential.fill(0x1000);
 r.lfo.clocks[1]=24;r.lfo.ratios[1]={24,1,0};
 r.envelope.envelope.hasSustainSlope=true;r.envelope.envelope.attack.fill(0x1000);r.envelope.envelope.decay.fill(0x2000);r.envelope.envelope.sustain.fill(0x400000);
 for(auto& bank:r.envelope.ordinary){bank[0]={0x1000,0x7f0000};bank[1]={-0x1000,0x500000};bank[2]={0,0x700000};bank[4]={-0x1000,0};}
 assert(r.valid());return r;
}
static mw::Resources matrix() {
 mw::Resources r;for(auto& s:r.sources)s={0x481c0,0x51dc0,false};r.sources[1]={0x47b50,0x4fbb7,false};r.sources[2]={0x47b4e,0x519b5,false};r.sources[16]={0x47bd2,0x535a3,false};r.sources[17]={0x47bd4,0x519b4,false};r.sources[18]={0x47bd6,0x519b4,false};r.sources[19]={0x481c2,0x51e0a,true};assert(r.valid());return r;
}
static pc::PartSnapshot part(const virion::ti2_control_receivers::Metadata& meta,const ms::Resources& r) {
 pc::PartSnapshot p;p.originalR1=0x72040;
 for(unsigned bank=0;bank<4;++bank)for(unsigned stage=0;stage<6;++stage){p.x[6*bank+stage]=r.envelope.ordinary[bank][stage].coefficient;p.y[6*bank+stage]=r.envelope.ordinary[bank][stage].target;}
 for(unsigned lane=0;lane<3;++lane){const int at=-0x27+int(8*lane);p.x[unsigned(at+0x40)]=0x1000;p.x[unsigned(at+1+0x40)]=0x334;p.x[unsigned(at+2+0x40)]=0x300000;p.y[unsigned(at+0x40)]=0x400000;}
 p.x[0x40+0xb2]=1;p.x[0x40+0xb4]=0x51e0a;
 for(unsigned i=0;i<20;++i){p.y[0x40+0xc1+i]=int(3*i);p.x[0x40+0xd5+3*i]=0x481c0;}
 const std::array<unsigned,3> destinations{{68,61,17}};
 for(unsigned i=0;i<3;++i){p.x[0x40+0xd5+3*i]=int(meta.binding(destinations[i])->descriptor);virion::ti2::MatrixTarget value(i==0?0:i==1?0x500000:0x400000);p.x[0x40+0xd6+3*i]=value.high();p.x[0x40+0xd7+3*i]=mw::wrap(int(value.low()));}
 return p;
}
static mp::Physical physical() {
 mp::Physical p;p.count=3;
 for(unsigned i=0;i<55;++i){p.rows[i].x[0x2c]=i==2?0x75040:0x72040;auto s=ms::readSources(p.rows[i]);
  for(unsigned b=0;b<4;++b){s.envelopes[b].envelope.stage=std::uint32_t(p.rows[i].x[0x2c])-0x3e + 6*b;s.envelopes[b].envelope.level48=std::int64_t(0x400000)*16777216;}
  for(auto& l:s.lfos){l.rateBasis=0x400000;l.phase=0x123456;l.phaseHistory=0x654321;}
  ms::writeSources(p.rows[i],s);
 }
 return p;
}

namespace cc=virion::ti2::canonical_control;using Space=virion::ti2::wave_cache::Space;
using Journal=dsp_lab::runtime::FixedWriteJournal<int,unsigned,8192>;
static std::array<int,0x20000> bankX{},bankY{};static std::array<int,0xa0000> external{};
static int& cell(Space space,unsigned at){return at>=0x20000?external[at-0x20000]:(space==Space::x?bankX[at]:bankY[at]);}
template<class A,class B> static bool equal(const A& a,const B& b){if(a.size()!=b.size())return false;for(unsigned i=0;i<a.size();++i)if(a.at(i)->address!=b.at(i)->address||a.at(i)->value!=b.at(i)->value)return false;return true;}
int main(){
 const auto meta=metadata();const auto r=resources();cc::Resources all{r,{}};all.noise.volume=r.envelope.envelope;
 cc::Receiver receiver;assert(receiver.initialize(all,meta));auto p=part(meta,r);auto rows=physical();
 const unsigned partX=p.originalR1,partY=partX+0x169,expanded=0x45c80;
 for(unsigned i=0;i<pc::PartSnapshot::count;++i){cell(Space::x,partX-0x40+i)=p.x[i];cell(Space::y,partY-0x40+i)=p.y[i];}
 for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i){cell(Space::x,0x50+50*row+i)=rows.rows[row].x[i];cell(Space::y,0x50+50*row+i)=rows.rows[row].y[i];}
 cell(Space::x,0x49236)=3;cell(Space::x,0x484b5)=0x3e8000;cell(Space::x,2)=0x50;
 for(unsigned i=0;i<8;++i){cell(Space::x,0xb12+i)=r.envelope.shared[i].coefficient;cell(Space::y,0xb12+i)=r.envelope.shared[i].target;}
 unsigned missing=0xffffffff;const auto read=[&](Space space,unsigned at)->std::optional<int>{if(at>0xbffff||at==missing)return {};return cell(space,at);};
 const auto word=[&](unsigned ordinal,int q){return virion::ti2_control_receivers::ReceiverWord{ordinal,*meta.binding(ordinal),q};};
 const auto key=[](Space space,unsigned at){return virion::ti2::wave_cache::key(space,at);};
 Journal writes;
 cc::CallbackRegisters returned{partX,partY,0x65432,0x76543,-1,-1,-1,-1,0};
 {Journal endpoint;assert(receiver.receive(word(55,0x200000),returned,expanded,read,endpoint));assert(returned.r1==partX+6&&returned.r4==partY+6&&returned.r3==0x65432&&returned.r6==0x76543&&returned.m6==0);
  returned={partX,partY,std::nullopt,std::nullopt,-1,-1,-1,-1,5};returned.m0.reset();const auto saved=endpoint;assert(!receiver.receive(word(55,0x200000),returned,expanded,read,endpoint)&&equal(endpoint,saved)&&returned.r1==partX);
  returned.m0=-1;missing=0x46a83;assert(!receiver.receive(word(26,0x400000),returned,expanded,read,endpoint)&&equal(endpoint,saved)&&returned.r1==partX);missing=0xffffffff;
 }

 cell(Space::y,0x46a83)=-123456;cell(Space::y,0x46a84)=456789;
 assert(receiver.dispatch(word(26,0x400000),partX,0,read,writes));assert(writes.latest(key(Space::y,partY-10))==-123456);
 writes.clear();assert(writes.stage(key(Space::y,0x46a83),-222222));
 assert(receiver.dispatch(word(26,0x400000),partX,0,read,writes));assert(writes.latest(key(Space::y,partY-10))==-222222);
 const auto before=writes;missing=0x46a84;assert(!receiver.dispatch(word(26,0x400000),partX,0,read,writes)&&equal(before,writes));missing=0xffffffff;
 auto invalidBootstrap=r;invalidBootstrap.envelope.envelope.attack[0]=-65536;assert(!invalidBootstrap.valid());
 cell(Space::y,0x4694c)=-65536;cell(Space::y,0x4694d)=111;
 writes.clear();assert(receiver.dispatch(word(59,0),partX,0,read,writes));assert(writes.latest(partX-0x40)==-64000);
 cell(Space::y,0x4696f)=-1000;cell(Space::y,0x46970)=-1000;
 writes.clear();assert(receiver.dispatch(word(67,0x7f0000),partX,0,read,writes));assert(writes.latest(partX-0x27)&&*writes.latest(partX-0x27)<0);
 auto matrixResources=matrix();matrixResources.sources[36]={0x481e4,0x51e6a,true};
 cc::DynamicMatrixOwner matrixOwner;assert(matrixOwner.initialize(receiver,matrixResources));
 struct Context{std::optional<unsigned> r3{0x73040},r6{0x74040},m5{0xffffff};};Context context;
 const auto originalContext=context;
 const auto disabledOnly=[&](Space space,unsigned at)->std::optional<int>{return space==Space::x&&at==partX+0xb2?std::optional<int>{0}:std::nullopt;};
 writes.clear();assert(matrixOwner(partX,partY,0x50,expanded,disabledOnly,writes,context)&&writes.size()==0);
 assert(context.r3==originalContext.r3&&context.r6==originalContext.r6&&context.m5==originalContext.m5);
 cell(Space::x,partX+0xb2)=1;cell(Space::y,partY+0xb2)=0;
 for(unsigned offset:{0xb4u,0xb6u,0xb8u,0xbcu,0xbeu,0xc0u})cell(Space::x,partX+offset)=0;
 cell(Space::x,partX+0xb4)=0x51e6a;cell(Space::x,0x50+0x2e)=60*65536;cell(Space::x,0x4849c)=0x100000;
 for(unsigned i=0;i<20;++i){cell(Space::x,partX+0xd5+3*i)=0x481c0;cell(Space::x,partX+0xc1+i)=0;cell(Space::y,partY+0xc1+i)=int(3*i);}
 cell(Space::x,partX+0xca)=cell(Space::x,partX+0xcb)=1;
 writes.clear();assert(matrixOwner(partX,partY,0x50,expanded,read,writes,context));assert(writes.latest(key(Space::y,partY+0xb3))==0x2000);
 assert(!writes.latest(key(Space::y,partY+0xb9))&&!writes.latest(key(Space::y,partY+0xba))); // P37B tail is absent
 auto copied=matrixOwner;Journal copiedWrites;assert(copied(partX,partY,0x50,expanded,read,copiedWrites,context)&&equal(writes,copiedWrites));
 missing=0x4849c;const auto saved=writes;assert(!matrixOwner(partX,partY,0x50,expanded,read,writes,context)&&equal(saved,writes));missing=0xffffffff;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> full;assert(full.stage(0x1234,17));
 assert(!matrixOwner(partX,partY,0x50,expanded,read,full,context)&&full.size()==1&&full.latest(0x1234)==17);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<1024;++i){writes.clear();assert(matrixOwner(partX,partY,0x50,expanded,read,writes,context));}
 allocation_probe::trackAllocations=false;assert(!allocation_probe::allocations);
 std::cout<<"PASS current signed curves, pending aliases, strict bootstrap authentication, C79-only lazy physical reads, rollback, copies and zero allocations\n";
}
