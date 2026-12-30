// Actual original receivers/packing/template and alias differential. No audio claim.
#include "virion/ti2_part_control_owner.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>
using namespace dsp56k;
namespace pc=virion::ti2::part_control;
static std::vector<std::uint8_t> bytes(const char* path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(int argc,char** argv){
 if(argc!=5)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;
 Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 std::ifstream seed(argv[1]);unsigned area,address,value;
 while(seed>>std::hex>>area>>address>>value)memory.set(EMemArea(area),address,value);
 if(!seed.eof())return 2;
 auto raw=bytes(argv[2]);auto resource=pc::Resources::parse(raw.data(),raw.size());raw=bytes(argv[3]);
 const auto metadata=virion::ti2_control_receivers::Metadata::parse(raw.data(),raw.size());
 raw=bytes(argv[4]);if(!resource||!metadata||raw.size()!=59*3)return 2;
 pc::Expanded actualTemplate;constexpr dsp_lab::WordFormat wf{3,24,dsp_lab::ByteOrder::little};
 for(unsigned i=0;i<59;++i)actualTemplate.at(i)=pc::Word(dsp_lab::sign_extend(dsp_lab::read_unsigned_word(raw.data(),raw.size(),i,wf),24));
 const auto put=[&](EMemArea area,unsigned address,std::int64_t w){memory.set(area,address,unsigned(w)&0xffffffu);};
 const auto get=[&](EMemArea area,unsigned address){return pc::Word(dsp_lab::sign_extend(memory.get(area,address),24));};
 const auto wr=[&](EReg reg,unsigned w){if(!dsp.writeReg(reg,TReg24(w)))throw std::runtime_error("Invalid24-bitregistersetup");};
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);dsp.writeReg(Reg_SC,TReg5(0));for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
 const auto run=[&](unsigned entry){put(MemArea_P,0x20000,0x0bf080);put(MemArea_P,0x20001,entry);dsp.setPC(0x20000);unsigned steps=0;
   while(dsp.getPC().var!=0x20002&&steps++<8192)dsp.execInterpreter();return dsp.getPC().var==0x20002;};
 const auto equal=[&](pc::Word actual,pc::Word expected,const char* name,unsigned test,unsigned field){
   if(actual==expected)return true;std::cerr<<name<<" case="<<test<<" field="<<field<<" actual="<<actual<<" expected="<<expected<<'\n';return false;};
 for(unsigned i=0;i<33;++i){put(MemArea_Y,0x4694c+i,resource->envelope.attack[i]);put(MemArea_Y,0x46d05+i,resource->envelope.sustain[i]);}
 for(unsigned i=0;i<37;++i)put(MemArea_Y,0x4696d+i,resource->envelope.decay[i]);
 pc::PartSnapshot originalPart;originalPart.originalR1=0x74040;
 for(unsigned i=0;i<pc::PartSnapshot::count;++i){originalPart.x[i]=get(MemArea_X,0xc00+i);originalPart.y[i]=get(MemArea_Y,0xc00+i);}
 virion::ti2::lfo_words::Resources lfo;
 for(unsigned i=0;i<129;++i)lfo.sine[i]=get(MemArea_Y,0x40082+i);
 for(unsigned i=0;i<110;++i)lfo.exponential[i]=get(MemArea_Y,0x4696d+i);
 virion::ti2::FilterTables filters;virion::ti2::filter_owner::Profiles profiles;
 for(unsigned i=0;i<288;++i)filters.feedback[i]=get(MemArea_Y,0x46b58+i);
 for(unsigned i=0;i<32;++i)filters.frequency[i]=get(MemArea_Y,0x46c78+i);
 for(unsigned row=0;row<4;++row)for(unsigned i=0;i<9;++i)filters.gain[row][i]=get(MemArea_Y,0x46af4+9*row+i);
 for(unsigned row=0;row<3;++row)for(unsigned i=0;i<3;++i){profiles.rows[row].x[i]=get(MemArea_X,0xb3a+3*row+i);profiles.rows[row].y[i]=get(MemArea_Y,0xb3a+3*row+i);}
 std::mt19937 rng(430043);const auto word=[&](){return pc::Word(rng()&0xffffffu)-8388608;};
 unsigned compared=0;
 constexpr unsigned part=0x74040,target=part+0x169;
 for(unsigned test=0;test<65536;++test){
   auto resources=*resource;
   for(auto& bank:resources.ordinary)for(auto& d:bank)d={word(),word()};
   for(auto& d:resources.shared)d={word(),word()};
   pc::EnvelopeOwner owner;const auto slope94=word(),release94=word();if(!owner.initialize(resources,part,slope94,release94))return 2;
   pc::Globals globals;globals.rate484B5=test<5120?(test<2560?0x3e8000:0x4406f7):(test%3==0?0x3e8000:test%3==1?0x4406f7:pc::Word(rng()&0x7fffff));
   globals.notification481AA=word();globals.revision55FE4=word();globals.shared=resources.shared;
   for(unsigned b=0;b<4;++b)for(unsigned i=0;i<6;++i){put(MemArea_X,part-0x40+6*b+i,resources.ordinary[b][i].coefficient);put(MemArea_Y,target-0x40+6*b+i,resources.ordinary[b][i].target);}
   for(unsigned i=0;i<8;++i){put(MemArea_X,0xb12+i,globals.shared[i].coefficient);put(MemArea_Y,0xb12+i,globals.shared[i].target);}
   put(MemArea_X,part+0x94,slope94);put(MemArea_Y,target+0x94,release94);
   put(MemArea_X,0x484b5,globals.rate484B5);put(MemArea_X,0x481aa,globals.notification481AA);put(MemArea_X,0x55fe4,globals.revision55FE4);put(MemArea_Y,0x481a6,0);
   pc::Voices voices;std::array<virion::ti2::source_owner::State,55> states{};
   for(unsigned v=0;v<55;++v){voices.state[v]=&states[v];voices.part[v]=(rng()%3)?part:part+0x1000;
     put(MemArea_X,0x50+v*0x32+0x2c,voices.part[v]);
     for(unsigned b=0;b<4;++b){auto& stage=states[v].envelopes[b].envelope.stage;
       stage=std::array<unsigned,8>{{part - 0x3e + 6*b,0xb16,0xb19,0xb15,0xb1a,part-0x3f,0xb17,0}}[rng()%8];
       put(MemArea_X,0x50+v*0x32+3*b+1,stage);}
   }
   const auto& r=pc::receivers[test%20];
   const pc::Word q=test<5120?pc::Word((test/20)%128)*65536:test%7==0?0x400000:test%7==1?0x7fffff:pc::Word(rng()&0x7fffff);
   reset();wr(Reg_R1,part);wr(Reg_R4,target);dsp.writeReg(Reg_A,TReg56(std::uint64_t(q)<<24));wr(Reg_Y0,unsigned(q));
   if(!run(r.callback)||owner.receive(r.ordinal,q,*metadata,globals,voices)!=pc::Status::applied){std::cerr<<"execution "<<test<<'\n';return 1;}
   for(unsigned b=0;b<4;++b)for(unsigned i=0;i<6;++i){const auto& d=owner.ordinary()[b][i];
     if(!equal(get(MemArea_X,part-0x40+6*b+i),d.coefficient,"coefficient",test,b*6+i)||!equal(get(MemArea_Y,target-0x40+6*b+i),d.target,"target",test,b*6+i))return 1;compared+=2;}
   for(unsigned i=0;i<8;++i){const auto& d=globals.shared[i];if(!equal(get(MemArea_X,0xb12+i),d.coefficient,"sharedX",test,i)||!equal(get(MemArea_Y,0xb12+i),d.target,"sharedY",test,i))return 1;compared+=2;}
   for(const auto& p:std::array<std::pair<unsigned,pc::Word>,5>{{{0x481aa,globals.notification481AA},{0x55fe4,globals.revision55FE4},{part+0x94,owner.filterSlope94()},{target+0x94,owner.filterRelease94()},{0x484b5,globals.rate484B5}}}){
     if(!equal(get(MemArea_X,p.first),p.second,"global/metadata",test,p.first))return 1;++compared;}
   for(unsigned v=0;v<55;++v)for(unsigned b=0;b<4;++b){if(!equal(get(MemArea_X,0x50+v*0x32+3*b+1),pc::Word(states[v].envelopes[b].envelope.stage),"sustain-pointer",test,v*4+b))return 1;++compared;}
 }
 // Actual original external expanded initialization and Harvard aliases.
 for(unsigned test=0;test<256;++test){
   auto initial=actualTemplate;if(test)for(auto& w:initial.cells)w=word();pc::ExpandedPool pool;if(!pool.initialize(initial))return 2;
   for(unsigned i=0;i<59;++i)put(MemArea_X,0x45c80+i,initial.at(i));reset();if(!run(0x52f53))return 2;
   for(unsigned v=0;v<55;++v){if(memory.get(MemArea_X,0x50+v*0x32+0x2b)!=pc::ExpandedPool::address(v))return 1;++compared;
     for(unsigned i=0;i<59;++i)for(auto area:{MemArea_X,MemArea_Y}){if(!equal(get(area,pc::ExpandedPool::address(v)+i),pool.slot(v).at(i),"expanded-alias",test,v*59+i))return 1;++compared;}}
   put(MemArea_Y,0x45c92,123456);if(get(MemArea_X,0x45c92)!=123456)return 1;++compared;
 }
 for(unsigned test=0;test<4096;++test){
   std::array<pc::Word,100> external{};for(unsigned i=0;i<100;++i){external[i]=word();put(MemArea_X,0x76000+i,external[i]);}
   reset();wr(Reg_R0,0x76000);if(!run(0x56046))return 2;
   auto working=pc::unpackPhysical(external);if(!working)return 2;
   for(unsigned i=0;i<50;++i){if(get(MemArea_X,0xb59+i)!=working->x[i]||get(MemArea_Y,0xb59+i)!=working->y[i])return 1;compared+=2;}
   for(unsigned i=0;i<50;++i){working->x[i]=word();working->y[i]=word();put(MemArea_X,0xb59+i,working->x[i]);put(MemArea_Y,0xb59+i,working->y[i]);}
   const auto packed=pc::packPhysical(*working);put(MemArea_X,2,0xb59);reset();if(!run(0x56052))return 2;
   for(unsigned i=0;i<100;++i){if(get(MemArea_X,0x76000+i)!=(*packed)[i])return 1;++compared;}
 }
 // Continued actual raw receivers -> source service -> projected part/expanded
 // context -> both original coefficient producers. The canonical expanded alias
 // and disjoint part-Y fields deliberately carry different values.
 unsigned chainVisits=0;
 for(unsigned scenario=0;scenario<256;++scenario){
   auto snapshot=originalPart;auto expanded=actualTemplate;
   for(unsigned i=0;i<3;++i){const int base=std::array<int,3>{{-0x27,-0x1f,-0x17}}[i];
     snapshot.x[unsigned(base+0x40)]=0x1000+int(i*0x100+scenario*31);snapshot.x[unsigned(base+1+0x40)]=std::array<int,3>{{0x334,0x4f525,0x4f51a}}[(i+scenario)%3];
     snapshot.y[unsigned(base+0x40)]=std::array<int,5>{{0,0x200000,0x400000,0x600000,0x7fffff}}[(scenario+i)%5];snapshot.y[unsigned(base+1+0x40)]=scenario&1?0x20000:0;
     snapshot.y[unsigned(base+2+0x40)]=pc::Word(scenario*6547+i*14000)-0x100000;snapshot.y[unsigned(base+3+0x40)]=0;}
   snapshot.x[0x40-0x28]=0x1000;snapshot.y[0x40+0x32]=0;
   snapshot.x[0x40+0xb2]=0;snapshot.y[0x40+0xb2]=0;snapshot.x[0x40+0xca]=0;snapshot.x[0x40+0xcb]=0;
   for(const auto& item:std::array<std::pair<int,int>,14>{{{-0xa,0x40000},{0x14,0x200000},{0x15,0x100000},{0x18,0x100000},{0x1a,0x10000},{0x1b,0x100000},{0x1c,0x1000},{0x1d,0x1000},{0x1e,0},{0x26,0x7fffff},{0x1f,0xa58},{0x20,0xa92},{0x21,0xa6b},{0x22,0xaf1}}})snapshot.x[unsigned(item.first+0x40)]=item.second;
   for(const auto& item:std::array<std::pair<unsigned,int>,9>{{{0x14,0x20000},{0x15,0x30000},{0x18,0x200000},{0x1a,0x2000},{0x1b,0x110000},{0x1c,0x1800},{0x1f,0x46af4},{0x20,0xb3a},{0x21,0x46afd}}})snapshot.y[0x40+item.first]=item.second;
   expanded.at(0x11)=0x400000;expanded.at(0x12)=0x10000;expanded.at(0x13)=0x500000;expanded.at(0x14)=0x20000;
   for(unsigned i=0;i<pc::PartSnapshot::count;++i){put(MemArea_X,part-0x40+i,snapshot.x[i]);put(MemArea_Y,target-0x40+i,snapshot.y[i]);}
   for(unsigned i=0;i<59;++i)put(MemArea_X,0x45c80+i,expanded.at(i));
   pc::EnvelopeOwner owner;if(!owner.initialize(*resource,part,snapshot.readX(0x94),snapshot.readY(0x94)))return 2;
   pc::Globals globals;globals.rate484B5=scenario&1?0x4406f7:0x3e8000;globals.shared=resource->shared;
   put(MemArea_X,0x484b5,globals.rate484B5);put(MemArea_X,0x481aa,0);put(MemArea_X,0x55fe4,0);put(MemArea_Y,0x481a6,0);
   for(unsigned i=0;i<8;++i){put(MemArea_X,0xb12+i,globals.shared[i].coefficient);put(MemArea_Y,0xb12+i,globals.shared[i].target);}
   virion::ti2::source_owner::State state;
   pc::Voices voices;voices.part.fill(0xfc0000);voices.part[0]=part;voices.state[0]=&state;
   for(unsigned v=0;v<55;++v)put(MemArea_X,0x50+v*0x32+0x2c,voices.part[v]);
   const auto apply=[&](const pc::Receiver& r,pc::Word q){reset();wr(Reg_R1,part);wr(Reg_R4,target);dsp.writeReg(Reg_A,TReg56(std::uint64_t(q)<<24));wr(Reg_Y0,unsigned(q));
     return run(r.callback)&&owner.receive(r.ordinal,q,*metadata,globals,voices)==pc::Status::applied;};
   for(const auto& r:pc::receivers){const pc::Word q=r.stage==0?0x10000:r.stage==2?0x500000:r.stage==3?0x400000:0x300000;if(!apply(r,q))return 1;}
   if(!pc::publishEnvelopes(owner,snapshot))return 2;
   auto source=pc::sourcePart(snapshot,globals.shared);if(!source||!virion::ti2::source_owner::initializeEnvelopes(state,*source,0x10000))return 2;
   for(unsigned i=0;i<3;++i){state.lfos[i].rateBasis=0x400000;state.lfos[i].phase=pc::Word(scenario*12345+i*15000);}
   state.lfos[2].unusedY0=scenario%3?-0x1000:0;
   const auto putState=[&](){for(unsigned b=0;b<4;++b){const auto& e=state.envelopes[b];const unsigned at=0x50+3*b;
       put(MemArea_X,at,e.envelope.level48>>24);put(MemArea_Y,at,e.envelope.level48);put(MemArea_X,at+1,e.envelope.stage);put(MemArea_Y,at+1,e.marker);put(MemArea_X,at+2,e.timer48>>24);put(MemArea_Y,at+2,e.timer48);}
     for(unsigned b=0;b<3;++b){const auto& l=state.lfos[b];const unsigned at=0x5c+3*b;
       put(MemArea_X,at,l.rateBasis);put(MemArea_Y,at,l.unusedY0);put(MemArea_X,at+1,l.phase);put(MemArea_Y,at+1,l.phaseHistory);put(MemArea_X,at+2,l.waveHistory);put(MemArea_Y,at+2,l.randomHistory);}};
   putState();put(MemArea_X,0,part);put(MemArea_Y,0,target);put(MemArea_X,2,0x50);put(MemArea_Y,2,0x45c80);put(MemArea_Y,0x4856b,2);
   for(unsigned tick=0;tick<8;++tick){
     if(tick==3){const unsigned bank=scenario%4;state.envelopes[bank].envelope.stage=part - 0x3e + 6*bank;put(MemArea_X,0x51+3*bank,state.envelopes[bank].envelope.stage);
       const unsigned ordinal=std::array<unsigned,4>{{61,56,338,343}}[bank];if(!apply(*pc::receiver(ordinal),0x600001))return 1;
       if(!pc::publishEnvelopes(owner,snapshot))return 2;source=pc::sourcePart(snapshot,globals.shared);}
     if(tick==6){virion::ti2::voice_work::Saved saved;saved.at(0x1f84)=1;if(!virion::ti2::source_owner::release(state,*source,saved))return 2;
       for(unsigned b=0;b<4;++b)put(MemArea_X,0x51+3*b,state.envelopes[b].envelope.stage);}
     const auto produced=virion::ti2::source_owner::service(state,*source,2,lfo);if(!produced)return 2;
     reset();if(!run(0x5648d))return 2;
     for(unsigned i=0;i<7;++i){if(!equal(get(MemArea_Y,7+i),produced->words[i],"continued-source",scenario*8+tick,i))return 1;++compared;}
     pc::FilterVisitWords visit;visit.sources=*produced;visit.physicalX2F=0x600000;
     const auto inputs=pc::filterInputs(snapshot,expanded,visit);if(!inputs)return 2;
     put(MemArea_X,0x7f,visit.physicalX2F);put(MemArea_X,0x484b7,0);put(MemArea_X,0x48163,0);put(MemArea_Y,0xe,0);
     auto first=virion::ti2::filter_owner::produce(filters,profiles,*inputs,false);if(first.status!=virion::ti2::filter_owner::Status::applied)return 2;
     const auto coefficientRun=[&](unsigned entry){reset();wr(Reg_R0,0x50);wr(Reg_R1,part);wr(Reg_R4,target);dsp.setPC(entry);unsigned steps=0;while(dsp.getPC().var!=0xa2d&&steps++<4096)dsp.execInterpreter();return dsp.getPC().var==0xa2d;};
     if(!coefficientRun(0x938))return 2;
     const auto coefficients=[&](const virion::ti2::filter_owner::Output& o,bool second){const std::array<int,5> c{{o.coefficients.b0,o.coefficients.b1,o.coefficients.b2,o.coefficients.f1,o.coefficients.f2}};
       for(unsigned i=0;i<5;++i)for(auto area:{MemArea_X,MemArea_Y}){if(!equal(get(area,0xb30+i),c[i],"continued-coefficients",scenario*8+tick,i))return false;++compared;}
       const bool ok=equal(get(MemArea_Y,second?0x46aca:0x46ac9),o.cutoff,"continued-cutoff",scenario*8+tick,second)&&equal(get(MemArea_Y,second?0x46acc:0x46acb),o.resonance,"continued-resonance",scenario*8+tick,second);compared+=2;return ok;};
     if(!coefficients(first.output,false))return 1;
     const auto second=virion::ti2::filter_owner::produce(filters,profiles,*inputs,true,&first.output);if(second.status!=virion::ti2::filter_owner::Status::applied||!coefficientRun(0x98d)||!coefficients(second.output,true))return 1;
     ++chainVisits;
   }
 }
 std::cout<<"PASS 65536 raw envelope receivers, 256 expanded55 alias/template initializations, 4096 physical pack/unpack pairs; "<<chainVisits<<" continued raw/source/F1/F2 visits; "<<compared<<" compared words maxerror0\n";
}
