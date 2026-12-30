#include "virion/ti2_source_binding_resources.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <random>
#include <vector>
using namespace dsp56k;
namespace b=virion::ti2::source_bindings;
int main(int argc,char**argv){
 if(argc!=3)return 2;
 std::ifstream resourceFile(argv[2],std::ios::binary);std::vector<unsigned char> resourceBytes{std::istreambuf_iterator<char>(resourceFile),{}};const auto resources=b::Resources::parse(resourceBytes.data(),resourceBytes.size());if(!resources)return 2;
 DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 const auto put=[&](unsigned at,unsigned w){memory.set(MemArea_X,at,w&0xffffffu);};const auto get=[&](unsigned at){return b::stored(memory.get(MemArea_X,at));};
 const auto wr=[&](EReg r,unsigned v){dsp.writeReg(r,TReg24(v));};const auto reg=[&](EReg r){TReg24 v;dsp.readReg(r,v);return unsigned(v.var);};
 const auto run=[&](unsigned entry,b::Registers& r){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);wr(Reg_R1,r.r1);wr(Reg_R2,r.r2);wr(Reg_R3,r.r3);wr(Reg_R4,r.r4);memory.set(MemArea_Y,0x16,1);memory.set(MemArea_P,0x1ef0,0xbf080);memory.set(MemArea_P,0x1ef1,entry);dsp.setPC(0x1ef0);unsigned steps=0;while(unsigned(dsp.getPC().var)!=0x1ef2&&steps++<1000000)dsp.execInterpreter();if(unsigned(dsp.getPC().var)!=0x1ef2)throw std::runtime_error("timeout");r={reg(Reg_R1),reg(Reg_R2),reg(Reg_R3),reg(Reg_R4)};};
 std::mt19937 rng(850085);std::uint64_t checked=0;const auto check=[&](const char* what,unsigned n,b::Word a,b::Word v){++checked;if(a!=v){std::cerr<<"FAIL "<<what<<" n="<<n<<" actual="<<a<<" expected="<<v<<'\n';throw std::runtime_error(what);}};
 constexpr unsigned base=0x57000,end=0x78000;std::vector<b::Word> native(end-base);b::Journal journal;const auto readable=[&](unsigned at)->std::optional<b::Word>{if(at<base||at>=end)return {};return native[at-base];};const auto writable=[&](unsigned at){return at>=base&&at<end;};
 for(unsigned n=0;n<4096;++n){
  const unsigned frame=0x70000+(n%3)*256,ports=0x71000,args=n%5==1?ports:n%5==2?frame+3:0x72000,record=0x73000;
  const unsigned count=n%17==0?0:n%3?13:1+rng()%64;
  for(unsigned at=0x70000;at<0x74000;++at)put(at,rng());put(b::pointer57DA3,frame);
  std::array<unsigned,64> keys{};
  for(unsigned i=0;i<count;++i){keys[i]=n%7==0||i%5==0?0:0x1200+(rng()%13);put(ports+i,(0x900000u+0x80000*(i%7))|keys[i]);if(args!=ports)put(args+i,n%3?((rng()&0x7ffffu)|(std::array<unsigned,8>{{0,0x900000,0x950000,0x980000,0xa00000,0xa80000,0xb00000,0xff0000}}[i%8])):rng());}
  for(unsigned at=base;at<end;++at)native[at-base]=get(at);journal.clear();b::Registers actual{count,ports,record,args},expected=actual;
  const auto pushed=b::push(readable,writable,journal,actual,1);if(pushed!=b::Status::applied){std::cerr<<"push status "<<unsigned(pushed)<<'\n';return 1;}run(0x57da5,expected);
  check("push-r1",n,actual.r1,expected.r1);check("push-r2",n,actual.r2,expected.r2);check("push-r3",n,actual.r3,expected.r3);check("push-r4",n,actual.r4,expected.r4);
  b::Access<decltype(readable),decltype(writable)> visible(readable,writable,journal);for(unsigned at=frame;at<frame+4+2*count;++at)check("push-frame",n,*visible.read(at),get(at));check("push-pointer",n,*visible.read(b::pointer57DA3),get(b::pointer57DA3));
  const unsigned words=16+rng()%65;for(unsigned i=0;i<words;++i){const unsigned key=count?keys[rng()%count]:0;const auto value=i%3?b::stored((0x800000u+((i%16)<<19))|key):b::stored(rng()&0x7fffffu);put(record+i,b::bits(value));if(!journal.stage(record+i,value))return 2;}
  actual.r3=expected.r3=record+words;const auto finished=b::finish(readable,writable,journal,actual);if(finished!=b::Status::applied){std::cerr<<"finish status "<<unsigned(finished)<<'\n';return 1;}run(0x57dc4,expected);
  check("finish-r1",n,actual.r1,expected.r1);check("finish-r2",n,actual.r2,expected.r2);check("finish-r3",n,actual.r3,expected.r3);check("finish-r4",n,actual.r4,expected.r4);b::Access<decltype(readable),decltype(writable)> final(readable,writable,journal);
  for(unsigned at=0x70000;at<0x74000;++at)check("memory",n,*final.read(at),get(at));check("pointer",n,*final.read(b::pointer57DA3),get(b::pointer57DA3));
 }

 for(unsigned n=0;n<2048;++n){
  const unsigned frame=0x70000,record=0x73000,count=13;for(unsigned at=0x70000;at<0x74000;++at)put(at,rng());put(b::pointer57DA3,frame);
  for(unsigned i=0;i<count;++i){put(0x71000+i,0x950000|unsigned(i+1));put(0x72000+i,i%3?0xa81200+i:rng()&0xffffffu);put(0x71100+i,0x980000|unsigned(0x100+i));put(0x72100+i,0xa00000|unsigned(i+1));}
  for(unsigned at=base;at<end;++at)native[at-base]=get(at);journal.clear();b::Registers actual{count,0x71000,record,0x72000},expected=actual;
  const auto push=[&](){if(b::push(readable,writable,journal,actual,1)!=b::Status::applied)throw std::runtime_error("nested push");run(0x57da5,expected);};
  push();actual.r1=expected.r1=count;actual.r2=expected.r2=0x71100;actual.r4=expected.r4=0x72100;push();
  for(unsigned i=0;i<64;++i){auto value=b::stored((0x800000u+((i%16)<<19))|(0x100+(i%count)));if(i%11==0)value=0x1f03;put(record+i,b::bits(value));if(!journal.stage(record+i,value))return 2;}
  actual.r3=expected.r3=record+64;
  for(unsigned depth=0;depth<2;++depth){if(b::finish(readable,writable,journal,actual)!=b::Status::applied)return 1;run(0x57dc4,expected);b::Access<decltype(readable),decltype(writable)> final(readable,writable,journal);for(unsigned at=0x70000;at<0x74000;++at)check("nested-memory",n,*final.read(at),get(at));check("nested-pointer",n,*final.read(b::pointer57DA3),get(b::pointer57DA3));check("nested-r4",n,actual.r4,expected.r4);}
 }
 for(unsigned n=0;n<1024;++n){
  constexpr unsigned frame=0x70000,count=13,start=frame+3,stop=start+2*count;
  for(unsigned at=0x70000;at<0x70100;++at)put(at,rng());put(frame,0x74000);put(frame+1,start);put(frame+2,count);put(stop,frame);put(b::pointer57DA3,stop+1);
  for(unsigned i=0;i<count;++i){put(start+2*i,i%2?i:0x900000|i);put(start+2*i+1,0xa00000|(i+1));}
  for(unsigned at=base;at<end;++at)native[at-base]=get(at);journal.clear();b::Registers actual{0,0,stop,0},expected=actual;
  if(b::finish(readable,writable,journal,actual)!=b::Status::applied)return 1;run(0x57dc4,expected);b::Access<decltype(readable),decltype(writable)> final(readable,writable,journal);
  for(unsigned at=frame;at<frame+256;++at)check("frame-record-alias",n,*final.read(at),get(at));check("frame-record-pointer",n,*final.read(b::pointer57DA3),get(b::pointer57DA3));
 }

 for(unsigned model=0;model<8;++model)for(unsigned n=0;n<512;++n){
  const auto* source=resources->source(model);if(!source)return 2;constexpr unsigned frame=0x70000,record=0x73000;
  for(unsigned at=0x70000;at<0x74000;++at)put(at,rng());put(b::pointer57DA3,frame);for(unsigned at=base;at<end;++at)native[at-base]=get(at);journal.clear();b::Registers actual{0,0,record,0x72000},expected=actual;
  if(b::beginSource(*resources,model,readable,writable,journal,actual,1)!=b::Status::applied)return 1;run(source->wrapper,expected);b::Access<decltype(readable),decltype(writable)> view(readable,writable,journal);
  for(unsigned at=frame;at<frame+30;++at)check("source-frame",n,*view.read(at),get(at));check("source-r2",n,actual.r2,expected.r2);check("source-r4",n,actual.r4,expected.r4);
  for(unsigned i=0;i<13;++i){const auto value=source->ports[i];put(record+i,b::bits(value));if(!journal.stage(record+i,value))return 2;}
  put(record+13,0x1f03);if(!journal.stage(record+13,0x1f03))return 2;actual.r3=expected.r3=record+14;
  if(b::finish(readable,writable,journal,actual)!=b::Status::applied)return 1;run(0x57dc4,expected);b::Access<decltype(readable),decltype(writable)> final(readable,writable,journal);
  for(unsigned at=record;at<record+14;++at)check("source-record",n,*final.read(at),get(at));check("positive-fill",n,*final.read(record+13),0x1f03);check("source-pointer",n,*final.read(b::pointer57DA3),get(b::pointer57DA3));
 }

 for(unsigned n=0;n<4096;++n){
  constexpr unsigned frame=0x70000,record=0x73000;for(unsigned at=0x70000;at<0x74000;++at)put(at,rng());put(b::pointer57DA3,frame);
  const unsigned control=n<128?n:n<256?(n-128)*65536:rng()&0x7fffff;put(0x72000,n>256&&n%5==0?(rng()&0xffffffu):control);put(0x72001,n%5?1:0);put(0x72100,0x72000);put(0x72101,0x72001);put(0x72102,0x567c9);
  for(unsigned at=base;at<end;++at)native[at-base]=get(at);journal.clear();b::Registers actual{0,0,record,0x72100},expected=actual;b::Selection selection;
  if(b::dispatchSource(*resources,readable,writable,journal,actual,1,selection)!=b::Status::applied)return 1;run(0x57dfb,expected);b::Access<decltype(readable),decltype(writable)> view(readable,writable,journal);
  for(unsigned at=frame;at<frame+30;++at)check("dispatch-frame",n,*view.read(at),get(at));check("dispatch-r2",n,actual.r2,expected.r2);check("dispatch-r4",n,actual.r4,expected.r4);check("dispatch-model",n,selection.model,n%5?std::min(control>=0x10000u?control>>16:control,7u):0u);
 }
 std::cout<<"PASS source binding push/finalize original cases=15360 checks="<<checked<<" maxError=0\n";
}
