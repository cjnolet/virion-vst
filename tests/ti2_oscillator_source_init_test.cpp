#include "virion/ti2_oscillator_source_init.hpp"
#include "allocation_probe.hpp"
#include <cassert>
#include <sstream>
namespace oi=virion::ti2::oscillator_init;
namespace qo=virion::ti2::quality_owner;
int main() {
 oi::Tables tables;tables.present.fill(true);tables.values.fill(1000);
 qo::Physical q,pq;oi::Physical p,pp;oi::Expanded e,pe;
 oi::Voice voice{&q,&p,&e},peer{&pq,&pp,&pe};oi::Inputs in;
 in.registerY1=60*65536;in.triggerX49238=65536;in.partXF=64*65536;
 in.partYC=123;in.globalX48159=0x100000;in.globalX4815D=0x100000;in.globalX48161=1;
 oi::PartState part;oi::Global global;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(oi::initializeSourceCells(voice,part,global,in,tables)==oi::Status::applied);
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 assert(e.at(0x0)==0x400000&&e.at(0x2)==0&&e.at(0x3)==0&&e.at(0x5)==0);
 assert(p.x1A==0x7fffff&&p.y20==0&&p.x17==0x400000&&p.x1D==0x400000);
 assert(q.x15==0&&q.y15==0&&q.x16==0&&q.y16==0&&q.x23==0&&p.y23==123);
 assert((unsigned(q.x26)&0x400000u)!=0&&part.yMinusB==p.x27);
 p.x1A=111;p.y20=222;e.at(0x5)=333;e.at(0x0)=444;
 in.partXF=0;in.sharedY30=65536;
 pp.x1A=555;pp.y20=666;pe.at(0x5)=777;
 assert(oi::initializeSourceCells(voice,part,global,in,tables,peer)==oi::Status::applied);
 assert(p.x1A==111&&p.y20==222&&e.at(0x5)==333&&e.at(0x0)==444);
 assert(pp.x1A==555&&pp.y20==666&&pe.at(0x5)==777&&pp.x27==p.x27&&pq.x26==q.x26);
 const auto old=q.x26;const auto oldPart=part.yMinusB;oi::Tables missing;
 assert(oi::initializeSourceCells(voice,part,global,in,missing,peer)==oi::Status::missingResource);
 assert(q.x26==old&&part.yMinusB==oldPart);
 assert(oi::initializeSourceCells(voice,part,global,in,tables)==oi::Status::missingSharedOwner);
 in.sharedY30=-65536;in.triggerX49238=-65536;
 assert(oi::initializePitch(voice,part,in,missing)==oi::Status::applied&&q.x26==old);
 in.partX111=0x20000;
 assert(oi::initializePitch(voice,part,in,missing)==oi::Status::applied&&p.y2C==0x40000);
 oi::Expanded noise;noise.at(0xc)=123;noise.at(0xd)=456;oi::Global gate{2};in.partXF=0;
 assert(oi::initializeNoise(noise,gate,in,missing)==oi::Status::applied&&noise.at(0xc)==0&&noise.at(0xd)==456&&gate.y46AC1==2);
 std::array<oi::Word,4> random{{1,2,3,4}};oi::Word output=0;virion::ti2::phase_history::Cache cache;
 assert(oi::preparePhase(voice,cache,17,random,output));
 assert(p.x1A==3&&p.y20==5&&e.at(0x5)==7&&random[0]==7&&random[1]==2&&random[2]==3&&random[3]==4&&output==7);
 cache.records[0]={5,17,{91,92,93}};
 assert(oi::preparePhase(voice,cache,17,random,output)&&p.x1A==91&&p.y20==92&&e.at(0x5)==93&&random[0]==7);
 std::array<oi::Word,512> source{};noise.at(0xc)=1000;noise.at(0xd)=-0x400000;gate.y46AC2=0;source[0]=-1;
 allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
 assert(oi::processExcitation(noise,gate,source,64)==oi::Status::applied);
 allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
 assert(gate.y46AC2==-1000&&source[0]==-1001&&noise.at(0xc)==0&&noise.at(0xd)==0);
 const auto retained=source;assert(oi::processExcitation(noise,gate,source,32)==oi::Status::invalidInput&&source==retained);
 oi::beginExcitationEpoch(gate);assert(gate.y46AC1==0&&gate.y46AC2==0);
 assert(oi::setup53104(0xc)&&!oi::setup53104(0));
 std::istringstream invalid("VirionOscillatorInit 1 2 289024 1 289024 2");
 assert(!oi::loadTables(invalid,tables)&&tables.values[0]==1000);
 std::istringstream trailing("VirionOscillatorInit 1 0 extra");assert(!oi::loadTables(trailing,tables));
}
