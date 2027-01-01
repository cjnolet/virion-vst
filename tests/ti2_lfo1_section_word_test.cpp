#include <virion/ti2_lfo_word_source.hpp>
#include <virion/ti2_matrix_target.hpp>
#include <virion/ti2_lfo1_section_source.hpp>
#include <array>
#include <cmath>
#include <iostream>
#include <limits>
#include <stdexcept>
namespace v=virion::ti2;
void check(bool c,const char* m){if(!c)throw std::runtime_error(m);}
int main(){try{
 const std::array<int,21> noises{{-8388608,-8388607,-8388097,-8388096,-513,-512,-511,-3,-2,-1,0,1,2,3,511,512,513,8388095,8388096,8388606,8388607}};
 const std::array<int,8> fractionalDepths{{-8388608,-7000011,-65537,-1,1,65537,7000011,8388607}};
 const std::array<int,6> bases{{0,1,32767,64*65536+333,126*65536+37,127*65536}};
 unsigned sources=0,products=0,publications=0,persistent=0,normalization=0;
 const auto canonical=[](int noise){v::lfo_words::State s;s.randomHistory=noise;v::lfo_words::Descriptor d;d.waveform=0x4f549;v::lfo_words::SourceContext context{noise};auto r=v::lfo_words::dispatchWith<v::lfo_words::Resources>(s,d,0,0,0,nullptr,&context);check(bool(r),"canonical S&H rejection");return int(dsp_lab::sign_extend(std::uint32_t(r->bipolar)&0xfffe00u,24));};
 for(int noise:noises){const int source=canonical(noise);check(source==v::lfo1SampleHoldMatrixSourceWord(noise),"source mismatch");++sources;
  for(int raw=0;raw<128;++raw){const int depth=v::matrixDepthWord(raw-64);const double offset=v::lfo1SampleHoldSectionOffsetAtWords(noise,depth);check(offset==double(std::int64_t(source)*depth)/70368744177664.,"full product mismatch");++products;
   for(int base:bases){v::MatrixTarget target(base);const auto actual=target.replaceSource(0,source,depth);const auto expected=std::int32_t(std::clamp(std::floor(double(base)+offset*8388608.),0.,8388607.));check(actual==expected,"Q16 publication mismatch");++publications;}
  }
  for(int depth:fractionalDepths){check(v::lfo1SampleHoldSectionOffsetAtWords(noise,depth)==double(std::int64_t(source)*depth)/70368744177664.,"fractional product mismatch");++products;}
 }
 // Persistent/attach histories are compared at the canonical source boundary;
 // no assertion substitutes floating accumulation for retained rounding.
 for(int base:bases){v::MatrixTarget a(base),b(base);int previous=0,depth=0;for(unsigned i=0;i<noises.size();++i){const int x=v::lfo1SampleHoldMatrixSourceWord(noises[i]),y=canonical(noises[i]);const int nextDepth=fractionalDepths[i%fractionalDepths.size()];check(a.replaceSource(previous,x,depth)==b.replaceSource(previous,y,depth),"persistent source publication");check(a.retained()==b.retained(),"persistent source state");check(a.replaceAmount(x,depth,nextDepth)==b.replaceAmount(y,depth,nextDepth),"persistent amount publication");check(a.retained()==b.retained(),"persistent amount state");previous=x;depth=nextDepth;++persistent;}
  for(int noise:noises){v::MatrixTarget c(base),d(base);const int depthWord=v::matrixDepthWord(63);check(c.attach(v::lfo1SampleHoldMatrixSourceWord(noise),depthWord)==d.attach(canonical(noise),depthWord),"attach publication");check(c.retained()==d.retained(),"attach history rounding");++persistent;}
 }
 for(int noise:noises){const double n=double(noise)/8388608.;check(v::assignedLfoNormalizedQ23Word(n)==noise,"normalized exact word");++normalization;for(int depth:fractionalDepths){check(v::lfo1SampleHoldSectionOffset(n,double(depth)/8388608.)==v::lfo1SampleHoldSectionOffsetAtWords(noise,depth),"normalized offset");++normalization;}}
 for(double invalid:{std::numeric_limits<double>::infinity(),-std::numeric_limits<double>::infinity(),std::numeric_limits<double>::quiet_NaN()})check(v::assignedLfoNormalizedQ23Word(invalid)==0,"nonfinite boundary");
 check(v::assignedLfoNormalizedQ23Word(2.)==8388607&&v::assignedLfoNormalizedQ23Word(-2.)==-8388608,"bounded word");
 std::cout<<"sources="<<sources<<" products="<<products<<" publications="<<publications<<" persistent_and_attach="<<persistent<<" normalization="<<normalization<<" nonfinite=3 bounded=2 original_calls=0 audio_calls=0\n";
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}}
