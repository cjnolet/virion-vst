#include "virion/ti2_filter_routing_words.hpp"
#include <cassert>
#include <iostream>
namespace r=virion::ti2::filter_routing;
int main(){
 const r::Coefficients identity{4194304,0,0,0,0};
 std::array<std::int32_t,4>x{{3,-3,8388607,-8388608}},y{{-7,7,-100,100}};
 r::State s{11,12,13,14};const auto before=s;
 auto expected=x;
 const auto gain=r::floor23(std::int64_t(0x7fffff)*0x5a7efa);
 for(auto&v:expected)v=r::floor23(std::int64_t(v)*gain);
 assert(r::processSecond(r::Route::serial4,0x7fffff,identity,s,x.data(),y.data(),4));
 assert(x==expected&&s.input1==before.input1&&s.input2==before.input2&&s.output1==before.output1&&s.output2==before.output2);
 auto badx=x,bady=y;const auto snapshot=s;
 assert(!r::processSecond(r::Route(4),0,identity,s,x.data(),y.data(),4));
 assert(!r::processSecond(r::Route::split,0,identity,s,x.data(),y.data(),3));
 assert(!r::processSecond(r::Route::serial4,-1,identity,s,x.data(),y.data(),2));
 assert(!r::processSecond(r::Route::split,0,identity,s,x.data(),x.data(),4));
 assert(x==badx&&y==bady&&s.input1==snapshot.input1&&s.output2==snapshot.output2);
 // Ordinary-SR Split rounds Q23 before doubling: odd integer outputs vanish
 // at this unity-half coefficient, unlike a Q22 biquad replacement.
 x={3,-3,5,-5};y={3,-3,5,-5};s={};
 assert(r::processSecond(r::Route::split,4194304,identity,s,x.data(),y.data(),4));
 assert((x==std::array<std::int32_t,4>{{4,-4,4,-4}}));
 assert((y==std::array<std::int32_t,4>{{1,-2,2,-3}}));
 // Positive tap occurs after MACR, before accumulator source saturation.
 x={8388607,8388607,8388607,8388607};y={};s={};
 const r::Coefficients inverted{-8388608,0,0,0,0};
 assert(r::processSecond(r::Route::serial4,4194304,inverted,s,x.data(),y.data(),4));
 assert(x[0]==-8388608&&s.output1==-8388608);
 r::FirstState f;f.y={1,2,3,4,5,6};x={1,2,3,4};y={5,6,7,8};
 assert(r::processFirst(r::Route::serial4,identity,0,f,x.data(),y.data(),4));
 assert((x==std::array<std::int32_t,4>{{5,6,7,8}}));
 assert((f.y==std::array<std::int32_t,6>{{7,8,7,8,5,6}}));
 // Larger qualified graph partitions retain both filter stages across visits.
 for(unsigned selector=0;selector<4;++selector)for(int control:{-4194304,0,4194304,8388607}) {
  const auto route=r::Route(selector);
  std::array<std::int32_t,512> fullX{},fullY{};
  for(unsigned i=0;i<512;++i){fullX[i]=int(i*7919%2000001)-1000000;fullY[i]=int(i*1543%1000001)-500000;}
  auto splitX=fullX,splitY=fullY;
  const r::Coefficients c{2000000,-100000,50000,100000,-50000};
  r::FirstState fullFirst{},splitFirst{};r::State fullSecond{},splitSecond{};
  assert(r::processFirst(route,c,4194304,fullFirst,fullX.data(),fullY.data(),512));
  assert(r::processSecond(route,control,c,fullSecond,fullX.data(),fullY.data(),512));
  for(unsigned offset=0;offset<512;offset+=64) {
   assert(r::processFirst(route,c,4194304,splitFirst,splitX.data()+offset,splitY.data()+offset,64));
   assert(r::processSecond(route,control,c,splitSecond,splitX.data()+offset,splitY.data()+offset,64));
  }
  assert(fullX==splitX&&fullY==splitY&&fullFirst.y==splitFirst.y);
  assert(fullSecond.input1==splitSecond.input1&&fullSecond.input2==splitSecond.input2&&
         fullSecond.output1==splitSecond.output1&&fullSecond.output2==splitSecond.output2);
  const auto savedX=fullX,savedY=fullY;const auto savedState=fullFirst;
  assert(!r::processFirst(route,c,4194304,fullFirst,fullX.data(),fullY.data(),514));
  assert(fullX==savedX&&fullY==savedY&&fullFirst.y==savedState.y);
 }
 std::cout<<"PASS endpoint history, invalid atomicity, Split SR/rounding, accumulator saturation, physical histories\n";
}
