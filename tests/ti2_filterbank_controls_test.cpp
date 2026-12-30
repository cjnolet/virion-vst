#include "virion/ti2_filterbank_controls.hpp"
#include <cstdlib>
#include <iostream>
#include <limits>

namespace {
void check(bool value,const char* message) {
    if(!value){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
}

int main() {
    using namespace virion::ti2_filterbank;
    for(unsigned value=0;value<128;++value) {
        const auto words=storedControls({value%12,value,value,value,value,value,value});
        check(bool(words),"every seven-bit coordinate is accepted");
        const auto ordinary=std::int32_t(value*65536u);
        const auto endpoint=value==127?0x7fffff:ordinary;
        check(words->type==std::int32_t((value%12)*65536u),"type uses the unchanged receiver word");
        check(words->frequency==ordinary && words->resonance==ordinary && words->slope==ordinary,
              "frequency/resonance/slope retain unexpanded coordinates");
        check(words->mix==endpoint && words->shapeLeft==endpoint && words->shapeRight==endpoint,
              "mix and both shapes use the original endpoint expansion");
    }
    check(storedControls({0,127,127,127,127,127,127})->mix!=
          storedControls({0,127,127,127,127,127,127})->frequency,"the two endpoint laws remain distinct");
    check(expandedReceiverWord(0x7dffff)==0x7dffff && expandedReceiverWord(0x7e0000)==0x7e0000 &&
          expandedReceiverWord(0x7e8000)==0x7f0000 && expandedReceiverWord(0x7effff)==0x7ffffe &&
          expandedReceiverWord(0x7f0000)==0x7fffff && expandedReceiverWord(-0x800000)==-0x800000,
          "fractional receiver coordinates preserve the piecewise126-to127 law and signed bounds");
    check(!expandedReceiverWord(-0x800001) && !expandedReceiverWord(0x800000),"receiver rejects non-signed24 input");
    for(unsigned axis=0;axis<7;++axis)for(unsigned invalid:{128u,std::numeric_limits<unsigned>::max()}) {
        RawControls raw{};
        switch(axis) {
        case 0:raw.type=invalid;break;case 1:raw.mix=invalid;break;
        case 2:raw.frequency=invalid;break;case 3:raw.resonance=invalid;break;
        case 4:raw.shapeLeft=invalid;break;case 5:raw.shapeRight=invalid;break;
        default:raw.slope=invalid;break;
        }
        check(!storedControls(raw),"invalid receiver coordinates cannot silently clamp");
    }
    for(unsigned type=0;type<=13;++type) {
        check(isSeriesType(type)==(type>=5&&type<=11),"only the seven original insert types bypass Mix");
        check(usesMix(type)==(type>=1&&type<=4),"only the four parallel types use Mix");
    }
    std::cout<<"PASS: Filter Bank receiver word domains, independent endpoints and topology classification\n";
}
