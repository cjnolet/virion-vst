#include "virion/ti2_performance_controllers.hpp"
#include <cassert>
#include <iostream>
#include <type_traits>
int main() {
    using namespace virion::ti2;
    static_assert(std::is_trivially_copyable_v<PerformanceMatrixWords>);
    assert(!matrixControllerSourceWord(-1));assert(!matrixControllerSourceWord(0x7f0001));
    assert(*matrixControllerSourceWord(0x7e0000)==0x7e0000);
    assert(*matrixControllerSourceWord(0x7e8000)==0x7f0000);
    assert(*matrixControllerSourceWord(0x7f0000)==0x7fffff);
    PerformanceMatrixWords bank({});
    for(unsigned value=0;value<128;++value)for(unsigned i=0;i<16;++i) {
        assert(bank.receiveMidi(performanceMatrixControllers[i],value));
        assert(bank.source(i+3)==matrixControllerSourceWord(std::int32_t(value*65536)));
    }
    auto copy=bank;assert(copy.receiveMidi(8,1));
    assert(*bank.source(8)==0x7fffff);assert(*copy.source(8)==65536);
    assert(!bank.receiveMidi(8,128));assert(!bank.receiveMidi(7,64));
    assert(!bank.source(2));assert(!bank.source(19));
    PerformanceMatrixSlots slots({});
    assert(!slots.slot(0));
    assert(slots.bindControllerSource(0,8));assert(slots.bindControllerSource(1,8));
    assert(slots.bindControllerSource(2,10));assert(slots.receiveMidi(8,64));
    assert(slots.slot(0)->word==0x400000 && slots.slot(1)->word==0x400000 && slots.slot(2)->word==0);
    assert(slots.bindControllerSource(1,8));assert(slots.slot(1)->word==0);
    auto slotCopy=slots;assert(slotCopy.receiveMidi(11,127));
    assert(slotCopy.slot(2)->word==0x7fffff && slots.slot(2)->word==0);
    assert(!slots.bindControllerSource(6,8));assert(!slots.bindControllerSource(0,19));
    assert(!slots.receiveMidi(11,128));assert(!slots.slot(6));
    for(unsigned controller:{7u,11u})for(bool bulk:{false,true})
    for(bool part:{false,true})for(bool enabled:{false,true})for(unsigned raw=0;raw<128;++raw) {
        const auto result=performanceVolumeReceive(controller,std::int32_t(raw*65536),{bulk,part,enabled});
        assert(result.valid);
        assert(result.markPart==!(controller==7 && bulk));
        assert(result.write==(result.markPart && part && enabled));
        assert(result.recomputePartVolume==result.write);
        if(result.write)assert(result.word==std::int32_t(controller==11 && bulk?0x7f0000:raw*65536));
    }
    assert(!performanceVolumeReceive(8,0,{false,true,true}).valid);
    assert(!performanceVolumeReceive(11,-1,{false,true,true}).valid);
    for(bool bulk:{false,true}) {
        auto r=performanceSimpleReceive(12345,bulk);
        assert(r.valid && r.markPart==!bulk && r.write==!bulk && !r.recomputePartVolume && r.word==12345);
    }
    auto controls=performancePartVolume(1,2,3,4,true);
    assert(controls.channelVolumeQ16==1 && controls.field29Q16==2 && controls.patchVolumeQ16==3 && controls.field2aQ16==4 && controls.modeBit22);
    std::cout<<"PASS: performance controller words, receiver gates, state copies and part-volume ownership\n";
}
