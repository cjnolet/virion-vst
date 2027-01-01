#include "virion/ti2_room_reverb.hpp"
#include "virion/ti2_classic_reverb.hpp"
#include <fstream>
#include <iostream>
#include <memory>
#include <random>
namespace room=virion::ti2::room;namespace original=virion::ti2::classic_reverb;
int main(int argc,char**argv){
 if(argc==1){std::cout<<"Actual-resource Feedback 2 graph requires effects/filter arguments\n";return 0;}
 if(argc!=3)return 2;virion::ti2::EffectPresets resource;virion::ti2::FilterTables filters;std::ifstream input(argv[1]),filter(argv[2]);if(!virion::ti2::loadEffectPresets(input,resource)||!virion::ti2::loadFilterTables(filter,filters))return 2;
 original::Resources profiles;for(unsigned p=0;p<4;++p)for(unsigned j=0;j<43;++j)profiles.geometry[p][j]=resource.reverb[p].geometry[j];
 std::mt19937 random(510041u);
 room::Runtime controls;controls.setPresets(resource);controls.setFilterTables(filters);
 unsigned accepted=0,rejected=0;std::uint64_t samples=0;
 for(unsigned p=0;p<4;++p)for(unsigned rawTime=0;rawTime<128;++rawTime)for(unsigned rawColor:{0u,64u,127u})for(unsigned feedback:{0u,127u}){
  const auto time=controls.target(p,rawTime,false,1.,120.);if(!time)return 2;
  if(!room::RoomCore::supportsDeferredIngress(resource.reverb[p].geometry,resource.roomSeed,*time)){++rejected;continue;}++accepted;
  auto actual=std::make_unique<room::RoomStream>();const unsigned decay=96,damping=32;
  const auto coef=room::RoomControls::design(resource.reverb[p].decayCurve,resource.roomDampingMap,resource.roomSeed,decay,damping);const auto color=room::roomColor(resource.roomColorCurve,rawColor,filters.voiceSaturationRateCompensation[1]);
  actual->initialize(resource.reverb[p].geometry,coef,color);actual->time=actual->targetTime=*time;actual->feedbackInside=true;actual->feedbackWord=int(feedback<<16);actual->controlRate=filters.voiceSaturationRateCompensation[0];auto legacy=std::make_unique<room::RoomStream>(*actual);
  auto ring=std::make_unique<original::Ring>();original::State state;state.common.currentY66=*time;state.profile=p;state.phaseY73=actual->core.geometry[35];state.tapX76=unsigned(actual->core.p3);state.tapY76=unsigned(actual->core.p4);state.tapX77=unsigned(actual->core.p5);state.tapY77=unsigned(actual->core.p2);state.tapY75=unsigned(actual->inputHead);for(unsigned i=0;i<ring->count;++i){const auto w=int(random()&0x1fffffu)-0x100000;ring->words[i]=actual->core.words[i]=legacy->core.words[i]=w;}
  state.common.modeX64=-3;state.common.stampY6F=1;state.common.feedbackY6A=actual->feedbackWord;state.common.filter={color[0],color[1],color[2]};
  const auto curve=room::RoomControls::lookup(resource.reverb[p].decayCurve,room::RoomControls::expanded(std::int64_t(decay)*65536),20);state.decayX70=room::RoomCore::h(room::RoomCore::mul(curve,curve));const auto normalized=room::RoomControls::lookup(resource.roomDampingMap,room::RoomControls::expanded(8388608-std::int64_t(damping)*65536),21);const auto shaped=room::RoomControls::lookup(resource.reverb[p].decayCurve,normalized,20);state.dampingX72=room::RoomCore::h(room::RoomCore::mul(shaped,0x7f0000)+room::RoomCore::data(0x40000));original::Context context;context.coefficients=resource.roomSeed;
  int newAudio=-1,oldAudio=-1,newMemory=-1,oldMemory=-1;
  for(unsigned block=0;block<256;++block){
   std::array<int,32> mono{},left{},right{};for(auto& w:mono)w=block<128?int(random()&0x1fffffu)-0x100000:0;
   if(!original::predelay(*ring,state,1024,mono,0x80000,nullptr)||!original::network(*ring,state,context,profiles,left,right)){std::cerr<<"invalid original\n";return 2;}
   for(unsigned j=0;j<32;++j){const auto n=actual->step(mono[j]);const auto l=legacy->step(0);legacy->finishIngress(mono[j]);if(n[0]!=left[j]||n[1]!=right[j]){if(newAudio<0)newAudio=int(block*32+j);}if(l[0]!=left[j]||l[1]!=right[j]){if(oldAudio<0)oldAudio=int(block*32+j);}}
   if(newMemory<0&&actual->core.words!=ring->words)newMemory=int(block);if(oldMemory<0&&legacy->core.words!=ring->words)oldMemory=int(block);
  }
  samples+=8192;
  if(newAudio>=0 || oldAudio>=0 || newMemory>=0 || oldMemory>=0){std::cerr<<"FAIL profile="<<p<<" time="<<rawTime<<" color="<<rawColor<<" feedback="<<feedback<<" direct="<<newAudio<<" deferred="<<oldAudio<<" memory="<<newMemory<<","<<oldMemory<<"\n";return 1;}
 }
 if(!accepted || !rejected){std::cerr<<"FAIL vacuous admission fixture\n";return 1;}
 std::cout<<"PASS accepted="<<accepted<<" declined="<<rejected<<" exact samples="<<samples<<"\n";
}
