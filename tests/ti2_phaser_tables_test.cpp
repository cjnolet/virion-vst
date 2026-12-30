#include "virion/ti2_phaser_tables.hpp"
#include "allocation_probe.hpp"
#include <dsp_lab/rt_resource.hpp>
#include <cassert>
#include <algorithm>
#include <iostream>
#include <memory>
#include <random>
#include <vector>
namespace p = virion::ti2_phaser_words;
using I = std::int64_t;
// All resource values here are synthetic, independent of original resources.
static void store(std::vector<std::uint8_t>& b, std::size_t offset, I n, unsigned bytes) {
    for (unsigned j=0;j<bytes;++j) b[offset+j]=static_cast<std::uint8_t>(std::uint64_t(n)>>(8*j));
}
static I floorq(I n,I d) { return n/d-(n%d<0); }
static std::int32_t t(I n) { return static_cast<std::int32_t>(std::max(-8388608LL,std::min(8388607LL,static_cast<long long>(floorq(n,I{1}<<24))))); }
static std::vector<std::uint8_t> resource(std::array<std::int32_t,654>& words) {
    std::mt19937 gen(426);
    for (auto& n:words) n=static_cast<int>(gen()%16777216)-8388608;
    for (unsigned i=0;i<128;++i) {
        words[257+i]=1+static_cast<int>(gen()%8388607);
        words[385+i]=static_cast<int>(gen()%8388608);
        words[513+i]=static_cast<int>(gen()%8388608);
    }
    std::vector<std::uint8_t> b(p::Tables::byteSize);
    for (unsigned i=0;i<8;++i) store(b,i*4,p::Tables::header[i],4);
    for (unsigned i=0;i<654;++i) store(b,32+i*3,words[i],3);
    return b;
}
static std::array<std::int32_t,5> raw(const p::Coefficients& c) { return {c.b0,c.b1,c.b2,c.f1,c.f2}; }
static std::array<std::int32_t,5> oracle(const std::array<std::int32_t,654>& w,I effective,int spread) {
    const int f=t(std::max(I{0},effective+I(w[256])*(I{1}<<24)));
    const int coordinate=512+int(floorq(I(f)*7424,I{1}<<23));
    const int i=coordinate/256,u=coordinate%256*32768;
    const int sp=int(floorq(I(spread)*2048,I{1}<<23)),j=sp/256,v=sp%256*32768;
    const auto interp=[](int a,int b,int frac){return I(a)*(I{1}<<24)+2*(I(b)-a)*frac;};
    const I a=interp(w[j*32+i],w[j*32+i+1],u),b=interp(w[(j+1)*32+i],w[(j+1)*32+i+1],u);
    const I pp=a+2*I(t(b-a))*v;
    const int k=t(interp(w[224+i],w[225+i],u));
    const I h=2*I(k)*t((I{1}<<46)+pp);
    return {t(pp),t(-h),0x400000,t(h),t(-pp)};
}
int main() {
    std::array<std::int32_t,654> words{};
    auto bytes=resource(words);
    const auto tables=p::Tables::parse(bytes.data(),bytes.size()); assert(tables);
    for (unsigned i=0;i<10;++i) assert(tables->waveformWord(i)==words[644+i]);
    assert(!tables->waveformWord(10));
    assert(tables->clockOffset()==words[256]);
    const auto hp=tables->highpassCoefficients();
    assert(hp.b0==words[641] && hp.b1==words[642] && hp.feedback==words[643]);
    assert(!p::Tables::parse(nullptr,bytes.size()));
    for (std::size_t n=0;n<bytes.size();++n) assert(!p::Tables::parse(bytes.data(),n));
    auto bad=bytes; bad.push_back(0); assert(!p::Tables::parse(bad.data(),bad.size()));
    for (unsigned i=0;i<8;++i) {
        bad=bytes;bad[i*4]^=1;assert(!p::Tables::parse(bad.data(),bad.size()));
    }
    for (unsigned i=257;i<641;++i) {
        bad=bytes;store(bad,32+i*3,-1,3);assert(!p::Tables::parse(bad.data(),bad.size()));
    }
    bad=bytes;store(bad,32+257*3,0,3);assert(!p::Tables::parse(bad.data(),bad.size()));
    // An invalid parse cannot mutate an already published const value.
    dsp_lab::rt::SpscResource<const p::Tables> published;
    auto owned=std::make_unique<const p::Tables>(*tables);
    assert(published.publish(std::move(owned)));
    auto lease=published.tryAcquire(); assert(lease);
    assert(published.withdraw()); assert(!published.reclaim());
    assert(!p::Tables::parse(bad.data(),bad.size()));
    assert(lease->clockOffset()==words[256]);
    lease.release(); assert(published.reclaim());
    std::mt19937_64 random(426);
    for (unsigned n=0;n<20000;++n) {
        const I e=I(random()% (std::uint64_t{1}<<56))-(I{1}<<55);
        const int sp=int(random()%0x500001);
        p::CoefficientResult r;
        assert(tables->coefficients(e,sp,r));
        assert(raw(r.coefficients)==oracle(words,e,sp));
    }
    for (unsigned r=0;r<128;++r) {
        const auto c=tables->controls({r,r,r,r,r,r,r%6}); assert(c);
        assert(c->frequency==int(r*65536) && c->depthSource==int(r*65536));
        assert(c->depth==t(2*I(r*65536)*(0x7fffff-r*65536)));
        assert(c->spread==int(0x500000-r*40960));
        assert(c->feedback==122880*(int(r)-64) && c->sections==r%6+1);
        assert(c->rateIncrement==words[257+r] && c->dry==words[385+r] && c->wet==words[513+r]);
    }
    for (unsigned field=0;field<7;++field) {
        std::array<unsigned,7> r{};r[field]=128;
        assert(!tables->controls({r[0],r[1],r[2],r[3],r[4],r[5],r[6]}));
    }
    p::CoefficientResult retained;retained.p56=426;
    for (I e:{-(I{1}<<55), (I{1}<<55)-1, I{-1}, I{0}, I{1}}) {
        assert(tables->coefficients(e,0,retained));
        assert(raw(retained.coefficients)==oracle(words,e,0));
    }
    retained.p56=426;
    assert(!tables->coefficients(I{1}<<55,0,retained) && retained.p56==426);
    assert(!tables->coefficients(-(I{1}<<55)-1,0,retained) && retained.p56==426);
    assert(!tables->coefficients(0,-1,retained) && retained.p56==426);
    assert(!tables->coefficients(0,0x500001,retained) && retained.p56==426);
    const auto effective=p::Tables::effectiveCoordinates(-1,100,5);assert(effective);
    assert((*effective)[0]==I(100)*(I{1}<<24)+2*I(0x3fffff)*5);
    assert((*effective)[1]==(I(t((*effective)[0]))+0x20000)*(I{1}<<24));
    assert(!p::Tables::effectiveCoordinates(I{1}<<55,0,0));
    assert(!p::Tables::effectiveCoordinates(0,8388608,0));
    assert(!p::Tables::effectiveCoordinates(0,0,-8388609));
    // Parse, lookup, coefficient design and effective-coordinate mapping allocate
    // nothing, including repeated failures. Publication allocates on worker only.
    allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
    for (unsigned i=0;i<10000;++i) {
        const auto again=p::Tables::parse(bytes.data(),bytes.size());assert(again);
        assert(!p::Tables::parse(bad.data(),bad.size()));
        const auto c=again->controls({i%128,80,20,37,64,96,5});assert(c);
        const auto e=p::Tables::effectiveCoordinates(-I(i)*19,c->frequency,c->depth);assert(e);
        assert(again->coefficients((*e)[0],c->spread,retained));
        assert(again->coefficients((*e)[1],c->spread,retained));
    }
    allocation_probe::trackAllocations=false;assert(allocation_probe::allocations==0);
    std::cout<<"synthetic resource/coefficient/control/immutable publication/allocation checks passed\n";
}
