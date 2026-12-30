#include "virion/ti2_filterbank_comb_memory.hpp"
#include "dsp56kEmu/dsp.h"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <vector>
using namespace dsp56k;namespace r=virion::ti2_filterbank::comb;namespace c=r::canonical;
struct Node{unsigned descriptor;std::vector<unsigned> arguments;};
int main(int argc,char**argv){try{
 if(argc!=4)return 2;DefaultMemoryValidator validator;Peripherals56362 px;Peripherals56367 py;Memory memory(validator,0x100000,0x100000,0x20000);DSP dsp(memory,&px,&py);
 {std::ifstream f(argv[1]);unsigned area,at,w;while(f>>std::hex>>area>>at>>w)memory.set(EMemArea(area),at,w);if(!f.eof())return 2;}
 std::ifstream f(argv[2],std::ios::binary);std::vector<std::uint8_t> bytes((std::istreambuf_iterator<char>(f)),{});const auto resources=r::Resources::parse(bytes.data(),bytes.size());if(!resources)return 2;
 std::ifstream plan(argv[3]);std::vector<Node> nodes;std::string line;while(std::getline(plan,line)){std::istringstream row(line);Node n{};row>>std::hex>>n.descriptor;unsigned a;while(row>>std::hex>>a)n.arguments.push_back(a);nodes.push_back(n);}if(nodes.size()!=c::nodes)return 2;
 const auto put=[&](EMemArea a,unsigned at,int w){memory.set(a,at,unsigned(w)&0xffffffu);};const auto get=[&](EMemArea a,unsigned at){const auto w=memory.get(a,at);return w&0x800000u?int(w)-0x1000000:int(w);};
 const auto wr=[&](EReg reg,unsigned w){dsp.writeReg(reg,TReg24(w));};const auto reg=[&](EReg rr){TReg24 v;dsp.readReg(rr,v);return unsigned(v.var);};
 const auto reset=[&](){wr(Reg_SR,0);wr(Reg_SP,0);wr(Reg_SC,0);for(unsigned i=0;i<8;++i)wr(EReg(Reg_M0+i),0xffffff);};
 std::mt19937 rng(800251u);const auto word=[&](){return int(rng()&0xffffffu)-8388608;};
 constexpr unsigned heapBase=0x6f8bd,heapEnd=0xc0000;std::vector<int> heap(heapEnd-heapBase);auto graph=std::make_unique<c::Graph>(),next=std::make_unique<c::Graph>();
 std::uint64_t checks=0;unsigned visits=0;const auto check=[&](const char* kind,unsigned scenario,unsigned visit,unsigned at,int original,int native){if(original!=native){std::cerr<<kind<<" scenario="<<scenario<<" visit="<<visit<<" at="<<std::hex<<at<<std::dec<<" original="<<original<<" native="<<native<<'\n';throw std::runtime_error("word mismatch");}++checks;};
 for(unsigned scenario=0;scenario<12;++scenario){
  c::Snapshot snapshot;unsigned cursor=scenario%4==3?0x74000:0x68000;
  std::array<unsigned,7> bufferBases{{0x7200,0x7400,0x7600,0x7800,0x7a00,0x7c00,0x7e00}};
  if(scenario%4==1){bufferBases[2]=bufferBases[0];bufferBases[3]=bufferBases[1];}
  if(scenario%4==2){bufferBases[0]=0x80010;bufferBases[1]=0x90010;bufferBases[6]=0x80020;}
  if(scenario>=8){bufferBases[4]=0x80030;bufferBases[5]=0x80050;}
  constexpr std::array<unsigned,7> oldBases{{0x72000,0x72200,0x73000,0x73200,0x74000,0x74200,0x74400}};
  constexpr std::array<unsigned,7> keys{{0x578d6,0x578d7,0x578d8,0x578d9,0x57929,0x57932,0x5790a}};
  for(unsigned i=0;i<7;++i){auto& b=snapshot.buffers[i];b.key=keys[i];b.base=bufferBases[i];b.prefix=0;b.count=136;for(unsigned j=0;j<b.count;++j)put(MemArea_X,b.base+j,word());}
  for(unsigned i=heapBase;i<heapEnd;++i)put(MemArea_X,i,word());
  for(unsigned i=0;i<c::nodes;++i){const auto& node=nodes[i];auto& record=snapshot.records[i];record.base=cursor;
   for(unsigned j=0;j<node.arguments.size();++j){auto arg=node.arguments[j];for(unsigned k=0;k<7;++k)if(arg==oldBases[k])arg=bufferBases[k];put(MemArea_X,0x70000+j,int(arg));}
   reset();wr(Reg_R3,cursor);wr(Reg_R4,0x70000);put(MemArea_Y,0x17,0x7fffff);put(MemArea_P,0x1ef0,0xbf080);put(MemArea_P,0x1ef1,int(memory.get(MemArea_P,node.descriptor+1)));dsp.setPC(0x1ef0);unsigned steps=0;
   while(dsp.getPC().var!=0x1ef2&&steps++<1000)dsp.execInterpreter();if(dsp.getPC().var!=0x1ef2)throw std::runtime_error("constructor timeout");
   record.count=reg(Reg_R3)-cursor;if(record.count!=c::recordSizes[i])throw std::runtime_error("record size");cursor=reg(Reg_R3)+1;
  }
  for(unsigned i=0;i<c::nodes;++i){auto& record=snapshot.records[i];record.continuation=i+1<c::nodes?int(memory.get(MemArea_P,nodes[i+1].descriptor)):0x71000;put(MemArea_X,record.base+record.count,record.continuation);}
  for(unsigned ch=0;ch<2;++ch){const unsigned descriptor=0x78000+ch*16,first=0x80000+ch*0x10000,count=scenario%3?8192:32766;
   for(unsigned j=0;j<8;++j)put(MemArea_X,descriptor+j,0);put(MemArea_X,descriptor,int(first+31));put(MemArea_X,descriptor+1,int(count-1));put(MemArea_X,descriptor+2,int(first));put(MemArea_X,descriptor+3,int(count));
   if(scenario%3==0){put(MemArea_X,descriptor+4,int(first+0x8000+17));put(MemArea_X,descriptor+5,4095);put(MemArea_X,descriptor+6,int(first+0x8000));put(MemArea_X,descriptor+7,4096);}
   put(MemArea_X,snapshot.records[9+ch].base,int(descriptor));}
  for(auto& record:snapshot.records)for(unsigned j=0;j<record.count;++j)record.words[j]=get(MemArea_X,record.base+j);
  for(auto& buffer:snapshot.buffers)for(unsigned j=0;j<buffer.count;++j)buffer.words[j]=get(MemArea_X,buffer.base+j);
  for(unsigned i=heapBase;i<heapEnd;++i)heap[i-heapBase]=get(MemArea_X,i);
  if(!graph->restore(snapshot))throw std::runtime_error("canonical restore");
  for(unsigned visit=0;visit<256;++visit){
   const unsigned shift=1+visit%7,frames=1u<<shift;
   const std::array<int,7> raw{{4*65536,int(rng()&0x7fffffu),int(rng()&0x7fffffu),int(rng()&0x7fffffu),0,0,int(rng()&0x7fffffu)}};
   for(unsigned i=0;i<7;++i)put(MemArea_X,0x56698+i,raw[i]);
   c::Audio input{},output{};for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i){input[ch][i]=word();put(MemArea_X,bufferBases[ch]+i,input[ch][i]);}
   put(MemArea_Y,0x43,resources->rateWords[(visit/16)%2]);put(MemArea_Y,0x45,1849688);put(MemArea_Y,0x16,1);put(MemArea_Y,0x17,0x7fffff);put(MemArea_Y,0x27,0);put(MemArea_Y,0x2d,int(shift));put(MemArea_Y,0x2e,int(frames));put(MemArea_Y,0x2f,int(shift));put(MemArea_Y,0x49,int(std::min(shift,3u)));
   for(unsigned i=0;i<7;++i)put(MemArea_Y,0x20+i,get(MemArea_Y,0x4f000+shift*8+i));
   c::Context context;context.memory={heap.data(),heapBase,heap.size()};context.actualY=context.actualGeometry=true;
   for(unsigned i=0;i<80;++i)context.y[i]=get(MemArea_Y,i);for(unsigned e=0;e<8;++e)for(unsigned i=0;i<7;++i)context.geometry[e][i]=get(MemArea_Y,0x4f000+e*8+i);
   const auto live=[&](unsigned at){for(unsigned i=0;i<context.liveXCount;++i)if(context.liveX[i].address==at)return;context.liveX[context.liveXCount++]={at,get(MemArea_X,at)};};
   live(0xe);live(0x1f48);for(unsigned i=0;i<7;++i)live(0x56698+i);
   for(const auto& node:nodes)for(auto arg:node.arguments)if(arg>=0x60000&&arg<0x61000)live(arg);
   const auto status=graph->process(*next,*resources,context,input,output);if(status!=c::Status::applied){std::cerr<<"canonical status="<<unsigned(status)<<" scenario="<<scenario<<" visit="<<visit<<'\n';throw std::runtime_error("canonical rejected");}
   reset();wr(Reg_R3,snapshot.records[0].base);dsp.setPC(memory.get(MemArea_P,nodes[0].descriptor));unsigned steps=0;while(dsp.getPC().var!=0x71000&&steps++<2000000)dsp.execInterpreter();if(dsp.getPC().var!=0x71000)throw std::runtime_error("graph timeout");
   for(unsigned i=0;i<80;++i)check("Y",scenario,visit,i,get(MemArea_Y,i),context.y[i]);
   for(unsigned i=0;i<context.liveXCount;++i){const auto& v=context.liveX[i];check("liveX",scenario,visit,v.address,get(MemArea_X,v.address),v.value);}
   for(unsigned ch=0;ch<2;++ch)for(unsigned i=0;i<frames;++i)check("output",scenario,visit,bufferBases[ch+2]+i,get(MemArea_X,bufferBases[ch+2]+i),output[ch][i]);
   next->commit();graph.swap(next);
   for(unsigned i=heapBase;i<heapEnd;++i)check("heap",scenario,visit,i,get(MemArea_X,i),heap[i-heapBase]);
   for(const auto& record:graph->snapshot().records){for(unsigned i=0;i<record.count;++i)check("record",scenario,visit,record.base+i,get(MemArea_X,record.base+i),record.words[i]);check("link",scenario,visit,record.base+record.count,get(MemArea_X,record.base+record.count),record.continuation);}
   for(const auto& buffer:graph->snapshot().buffers)for(unsigned i=0;i<buffer.count;++i)check("buffer",scenario,visit,buffer.base+i,get(MemArea_X,buffer.base+i),buffer.words[i]);
   ++visits;
  }
 }
 std::cout<<"PASS canonical_comb_visits="<<visits<<" words="<<checks<<" max_error=0\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
