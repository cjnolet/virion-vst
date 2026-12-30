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
 cc::Receiver owner;assert(owner.initialize(all,meta));assert(owner.supports(39)&&!owner.supports(512)&&!owner.supports(511));
 auto p=part(meta,r);auto rows=physical();
 for(unsigned i=0;i<pc::PartSnapshot::count;++i){cell(Space::x,p.originalR1-0x40+i)=p.x[i];cell(Space::y,p.originalR1+0x129+i)=p.y[i];}
 for(unsigned row=0;row<55;++row)for(unsigned i=0;i<50;++i){cell(Space::x,0x50+50*row+i)=rows.rows[row].x[i];cell(Space::y,0x50+50*row+i)=rows.rows[row].y[i];}
 cell(Space::x,0x49236)=3;cell(Space::x,0x484b5)=0x3e8000;
 for(unsigned i=0;i<8;++i){cell(Space::x,0xb12+i)=r.envelope.shared[i].coefficient;cell(Space::y,0xb12+i)=r.envelope.shared[i].target;}
 bool forbidUnused=true;unsigned missing=0xffffffff;
 const auto read=[&](Space space,unsigned at)->std::optional<int>{
  if(at>0xbffff||at==missing||(forbidUnused&&((space==Space::y&&at>=7&&at<=13)||(at>=0x45c80&&at<0x45cbb))))return {};
  return cell(space,at);
 };
 const auto word=[&](unsigned ordinal,int q){return virion::ti2_control_receivers::ReceiverWord{ordinal,*meta.binding(ordinal),q};};
 Journal writes;assert(owner.receive(word(39,0x600000),p.originalR1,0,read,writes));
 assert(writes.latest(virion::ti2::wave_cache::key(Space::y,p.originalR1+0x169+0x13))==0x600000);
 assert(cell(Space::y,p.originalR1+0x169+0x13)==0); // no publication into the borrowed bank
 const auto copy=owner;Journal replay;assert(copy.receive(word(39,0x600000),p.originalR1,0,read,replay)&&equal(writes,replay));
 assert(writes.stage(0x1234,17));const auto before=writes;missing=p.originalR1;
 assert(!owner.receive(word(39,0x400000),p.originalR1,0,read,writes)&&equal(writes,before));missing=0xffffffff;
 dsp_lab::runtime::FixedWriteJournal<int,unsigned,1> full;assert(full.stage(0x1234,17));const auto saved=full;
 assert(!owner.receive(word(39,0x400000),p.originalR1,0,read,full)&&equal(full,saved));
 // A late unsupported destination must roll back earlier real target writes.
 forbidUnused=false;const auto matrices=matrix();cell(Space::y,7)=0x400000;
 cell(Space::x,p.originalR1+0xb2)=1;cell(Space::x,p.originalR1+0xb4)=0x51e0a;
 cell(Space::x,p.originalR1+0xd5)=int(meta.binding(39)->descriptor);
 cell(Space::x,p.originalR1+0xd8)=int(meta.binding(511)->descriptor);
 assert(!owner.serviceMatrix(p.originalR1,0x45c80,{},matrices,read,writes)&&equal(writes,before));
 // Matrix amount feedback is bounded by the actual executing-DSP guard cells.
 for(unsigned i=0;i<20;++i){cell(Space::x,p.originalR1+0xd5+3*i)=int(meta.binding(194)->descriptor);cell(Space::x,p.originalR1+0xc1+i)=0x10000;}
 replay.clear();assert(owner.serviceMatrix(p.originalR1,0x45c80,{},matrices,read,replay));assert(replay.latest(0x481ab)==0x51be8);
 // Route edits own the shared target and canonical working-record lifecycle.
 auto routed=owner;assert(routed.initialize(all,meta,matrices));assert(routed.supports(192)&&routed.supports(193));
 const auto commit=[&](const Journal& journal){for(unsigned i=0;i<journal.size();++i){const auto* entry=journal.at(i);cell(entry->address&0x1000000?Space::y:Space::x,entry->address&0xffffff)=entry->value;}};
 cell(Space::x,p.originalR1+0xb2)=0;cell(Space::y,p.originalR1+0x169+0xb2)=0;
 for(unsigned i=0;i<14;++i){cell(Space::x,p.originalR1+0xb3+i)=0;cell(Space::y,p.originalR1+0x169+0xb3+i)=0;}
 for(unsigned i=0;i<20;++i){cell(Space::y,p.originalR1+0x169+0xc1+i)=int(3*i);cell(Space::x,p.originalR1+0xc1+i)=0x10000;
  cell(Space::x,p.originalR1+0xd5+3*i)=0x481c0;cell(Space::x,p.originalR1+0xd6+3*i)=0;cell(Space::x,p.originalR1+0xd7+3*i)=0;
  cell(Space::y,p.originalR1+0x169+0xd5+3*i)=0;cell(Space::y,p.originalR1+0x169+0xd6+3*i)=1;}
 cell(Space::y,0x48213)=0x481bf;cell(Space::x,0x481bf)=0;cell(Space::y,0x48213+91)=0x47b9f;cell(Space::x,0x47b9f)=0x400000;
 replay.clear();assert(routed.receive(word(192,19<<16),p.originalR1,0,read,replay));commit(replay);
 cell(Space::y,0x49953)=int(p.originalR1);cell(Space::y,0x49954)=0x47b9f;cell(Space::y,0x49951)=7;
 replay.clear();assert(routed.receive(word(193,91<<16),p.originalR1,0,read,replay));assert(replay.latest(0x49951)==0);commit(replay);
 assert(cell(Space::y,p.originalR1+0x169+0x13)>0x400000);
 replay.clear();assert(routed.receive(word(193,0),p.originalR1,0,read,replay));commit(replay);assert(cell(Space::y,p.originalR1+0x169+0x13)==0x400000);
 replay.clear();assert(routed.receive(word(192,0),p.originalR1,0,read,replay));commit(replay);
 assert(cell(Space::x,p.originalR1+0xb3)==0x481c0&&cell(Space::x,p.originalR1+0xb4)==0);
 // Only the CB4 prefix is under this component's sustain contract. The
 // production535A3 kernel is bound by the note-owner composite, never faked.
 cell(Space::x,p.originalR1+0xb3)=0x47bd2;cell(Space::y,p.originalR1+0x169+0xb3)=0;
 cell(Space::x,p.originalR1+0xd5)=int(meta.binding(39)->descriptor);cell(Space::x,p.originalR1+0xd6)=0;cell(Space::x,p.originalR1+0xd7)=0;
 cell(Space::y,p.originalR1+0x169+0xc1)=0;cell(Space::x,p.originalR1+0xc1)=0x10000;
 Journal sustain;
 bool continued=false;assert(!routed.supports(64));
 const auto continuation=[&](const mw::Publication& projected,unsigned r1,unsigned r4,const auto& current,auto& pending){
  const auto cache=current(Space::y,r4+0xb3),color=current(Space::y,r4+0x13);
  continued=true;return projected.descriptor==meta.binding(64)->descriptor&&projected.coordinate==0x7f0000&&r1==p.originalR1&&r4==p.originalR1+0x169&&cache&&*cache==0x7fffff&&color&&*color>0&&pending.stage(0x61000,17);
 };
 assert(routed.receiveSustain(word(64,0x7f0000),p.originalR1,0,read,sustain,continuation)&&continued&&sustain.latest(0x61000)==17);
 const auto sustainBefore=sustain;
 const auto reject=[](const mw::Publication&,unsigned,unsigned,const auto&,auto& pending){pending.stage(0x61000,18);return false;};
 assert(!routed.receiveSustain(word(64,0x7f0000),p.originalR1,0,read,sustain,reject)&&equal(sustain,sustainBefore));
 cell(Space::x,p.originalR1+0xb3)=0x481c0;
 // Concrete live binding shares this same canonical queue and actual
 // performance descriptors; no parameter ordinal aliases are introduced.
 for(unsigned i=0;i<112;++i)cell(Space::x,0x49951+i)=0;cell(Space::y,0x481a1)=0;
 cell(Space::x,p.originalR1-7)=cell(Space::y,p.originalR1+0x169-7)=0x180000;cell(Space::y,p.originalR1+0x169+0xf)=0;
 virion::VirusSingle carrier;carrier.parameters[153]=1;virion::ti2::live_controls::Owner<cc::Receiver> live;
 assert(live.initialize(routed,meta,p.originalR1,0,carrier));Journal liveWrites;
 assert(live.editByte(39,10,read,liveWrites));commit(liveWrites);liveWrites.clear();
 assert(live.editByte(39,80,read,liveWrites));commit(liveWrites);liveWrites.clear();
 const auto unchangedCarrier=live.workingCarrier();
 // Source2 is subscribed before the pressure events; Smooth publishes its
 // current word back into the real valuecell while retaining the new target.
 cell(Space::x,p.originalR1+0xb3)=0x47b4e;cell(Space::y,p.originalR1+0x169+0xb3)=0;
 assert(live.midiChannelPressureByte(127,read,liveWrites));commit(liveWrites);liveWrites.clear();
 assert(live.midiChannelPressureByte(0,read,liveWrites));commit(liveWrites);liveWrites.clear();
 assert(cell(Space::x,0x47b4d)==0x7f0000&&cell(Space::y,p.originalR1+0x169+0xb3)==0x7fffff);
 assert(live.midiPitchBendBytes(0,0,read,liveWrites));commit(liveWrites);liveWrites.clear();
 assert(cell(Space::x,0x47b4f)==-8388608&&cell(Space::x,p.originalR1-0xa)<0);
 assert(live.midiPitchBendBytes(127,127,read,liveWrites));commit(liveWrites);liveWrites.clear();
 bool signedQueue=false;for(const auto& record:live.runtime().ingress().scheduler().records())if(record.receiver==0x47b50){signedQueue=true;assert(record.current<0&&record.target==0x7ffc00);}
 assert(signedQueue&&live.workingCarrier().parameters==unchangedCarrier.parameters);
 auto liveCopy=live;Journal liveCopyWrites;assert(live.midiPitchBendBytes(1,70,read,liveWrites));assert(liveCopy.midiPitchBendBytes(1,70,read,liveCopyWrites));assert(equal(liveWrites,liveCopyWrites));
 commit(liveWrites);liveWrites.clear();
 forbidUnused=true;allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 for(unsigned i=0;i<1024;++i){replay.clear();assert(owner.receive(word(39,int(i*1024)),p.originalR1,0,read,replay));if(i%4==0){replay.clear();assert(routed.receive(word(192,0),p.originalR1,0,read,replay));}}
 for(unsigned i=0;i<128;++i){liveWrites.clear();assert(live.midiPitchBendBytes(i%128,(i*17)%128,read,liveWrites));commit(liveWrites);}
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 std::cout<<"PASS canonical bank, projected/raw boundary, no-expanded-before-note, copy, late rollback, journal exhaustion, depth cycle and zero allocations\n";
}
