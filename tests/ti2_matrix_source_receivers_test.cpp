#include "virion/ti2_matrix_source_receivers.hpp"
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
 mw::Resources r;for(auto& s:r.sources)s={0x481c0,0x51dc0,false};r.sources[19]={0x481c2,0x51e0a,true};assert(r.valid());return r;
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
static bool same(const mp::Physical& a,const mp::Physical& b) {
 if(a.count!=b.count||a.interpolationY4847A!=b.interpolationY4847A)return false;
 for(unsigned i=0;i<55;++i)if(a.rows[i].x!=b.rows[i].x||a.rows[i].y!=b.rows[i].y)return false;return true;
}
static bool same(const ms::Globals& a,const ms::Globals& b) {
 if(a.rate484B5!=b.rate484B5||a.notification481AA!=b.notification481AA||a.key4923A!=b.key4923A||a.tempoHi53EB7!=b.tempoHi53EB7||a.tempoLo53EB8!=b.tempoLo53EB8)return false;
 for(unsigned i=0;i<8;++i)if(a.shared[i].coefficient!=b.shared[i].coefficient||a.shared[i].target!=b.shared[i].target)return false;return true;
}
int main() {
 static_assert(so::OwnsSourceRows<ms::Receiver>::value);static_assert(!so::OwnsSourceRows<mp::Receiver>::value);
 const auto r=resources();const auto meta=metadata();auto p=part(meta,r);auto rows=physical();ms::Globals context;context.rate484B5=0x3e8000;
 ms::Receiver receiver;assert(receiver.initialize(r,meta,rows,context));
 // The actual signed48 and signed24 physical source projection is lossless.
 pc::PhysicalWorkingCopy patterned;for(unsigned i=0;i<50;++i){patterned.x[i]=int(i*3571)-8388608;patterned.y[i]=8388607-int(i*4733);}
 auto roundtrip=patterned;ms::writeSources(roundtrip,ms::readSources(patterned));assert(roundtrip.x==patterned.x&&roundtrip.y==patterned.y);
 auto copy=receiver;pc::Expanded ex;mw::Globals g;mw::SourceWords current{};const auto initial=receiver.physical();
 assert(copy({meta.binding(68)->descriptor,0,0},p,ex,g,current));
 assert(copy.physical().rows[0].y[13]==0&&copy.physical().rows[2].y[13]==0&&copy.physical().rows[3].y[13]==0x654321);
 assert(same(receiver.physical(),initial));
 // Custom flags retain the signed24 extension, including bit23.
 p.y[0x40-0x26]=-8388608;
 assert(copy({meta.binding(68)->descriptor,0x60000,0},p,ex,g,current));assert(p.readY(-0x26)==mw::wrap(0x800002));
 auto mismatch=receiver;assert(mismatch.initialize(r,metadata(true),rows,context));p=part(meta,r);const auto before=p;
 assert(!mismatch({meta.binding(68)->descriptor,0,0},p,ex,g,current));assert(p.x==before.x&&p.y==before.y&&same(mismatch.physical(),rows));
 auto invalid=rows;invalid.rows.back().y.back()=8388608;assert(!receiver.initialize(r,meta,invalid,context));assert(same(receiver.physical(),rows));
 const auto matrices=matrix();mw::Inputs input;
 p=part(meta,r);p.x[0x40+0xdb]=int(meta.binding(91)->descriptor);
 auto savedP=p;auto savedEx=ex;auto savedG=g;const auto savedRows=receiver.physical();const auto savedContext=receiver.globals();auto savedCurrent=current;
 assert(mw::service(p,ex,g,current,input,matrices,receiver)==mw::Status::unsupportedReceiver);
 assert(p.x==savedP.x&&p.y==savedP.y&&ex.cells==savedEx.cells&&g.revision55FE4==savedG.revision55FE4&&current==savedCurrent&&same(receiver.physical(),savedRows)&&same(receiver.globals(),savedContext));
 virion::ti2::lfo_words::Resources waves;
 assert(!receiver.serviceSources(0,2,waves,p,ex,g,input,matrices));
 assert(p.x==savedP.x&&p.y==savedP.y&&ex.cells==savedEx.cells&&same(receiver.physical(),savedRows)&&same(receiver.globals(),savedContext));
 p=part(meta,r);auto sourcePart=pc::sourcePart(p,context.shared);assert(sourcePart);auto separate=ms::readSources(rows.rows[0]);
 const auto initialSeparate=separate.envelopes[0].envelope.stage;
 assert(!so::serviceMatrix(separate,*sourcePart,2,waves,p,ex,g,input,matrices,receiver));
 assert(separate.envelopes[0].envelope.stage==initialSeparate&&same(receiver.physical(),rows));
 assert(receiver.serviceSources(0,2,waves,p,ex,g,input,matrices));
 auto currentState=ms::readSources(receiver.physical().rows[0]);
 assert(currentState.lfos[0].phaseHistory==0&&currentState.envelopes[0].envelope.stage==0xb16);
 assert(receiver.physical().rows[1].x[1]==0xb16&&receiver.physical().rows[2].x[1]==0x75040-0x3e);
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<4096;++i)assert(receiver.serviceSources(0,2,waves,p,ex,g,input,matrices));
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS actual primary/LFO/envelope destinations, signed flags, canonical row projection, owned source histories, unsafe-API rejection, copy/late rollback and zero allocations\n";
}
