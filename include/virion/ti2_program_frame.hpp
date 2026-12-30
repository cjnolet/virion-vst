#pragma once
#include "ti2_program_context.hpp"
namespace virion::ti2::program_frame {
using Word=program_context::Word;using Space=program_context::Space;using Journal=program_context::Journal;using Status=program_context::Status;
// P54342/P5430B copy detached program storage exactly; selecting an identity
// through P113 alone never swaps these banks. Caller serializes publication.
template<class Read> struct Frame {
    program_context::Access<Read> a;
    bool copy(unsigned from,unsigned to,unsigned count)noexcept{
        if(count>8192||from>0xc0000||to>0xc0000||count>0xc0000-from||count>0xc0000-to){a.status=Status::invalidAddress;return false;}
        for(unsigned i=0;i<count;++i){const auto value=a.get(from+i);if(!value||!a.put(to+i,*value))return false;}return true;
    }
    bool parameterCopy(bool toDetached)noexcept{
        const auto source=a.get(0x1f5c),detached=a.get(0x1f5d),count=a.get(0x1f5e);if(!source||!detached||!count)return false;
        if(*count<0){a.status=Status::invalidAddress;return false;}return copy(program_context::bits(toDetached?*source:*detached),program_context::bits(toDetached?*detached:*source),unsigned(*count));
    }
    bool flush(unsigned& r1)noexcept{
        const auto loaded=a.get(0x54133);if(!loaded)return false;r1=program_context::bits(*loaded);if(!r1)return true;
        if(!copy(0x1f38,r1,0x3f)||!parameterCopy(true))return false;r1=0x1f38;return true;
    }
};
// Exact P54342 including its null-loaded return R1=0 and read ordering.
template<class Read> Status flush(const Read& read,Journal& writes,unsigned& actualR1)noexcept{
    auto pending=writes;Frame<Read> frame{{read,pending}};unsigned next=actualR1;if(!frame.flush(next))return frame.a.status;writes=pending;actualR1=next;return Status::applied;
}
// Exact P5430B: target1F38 or target==loaded returns without copying. For a
// genuinely changed target, old frame/parameters land before the new loads.
template<class Read> Status load(unsigned target,const Read& read,Journal& writes,unsigned& actualR1)noexcept{
    if(target>0xbffff)return Status::invalidAddress;if(target==0x1f38){actualR1=target;return Status::applied;}
    auto pending=writes;Frame<Read> frame{{read,pending}};if(!frame.a.put(0x54132,Word(target)))return frame.a.status;
    const auto loaded=frame.a.get(0x54133);if(!loaded)return frame.a.status;if(target==program_context::bits(*loaded)){writes=pending;actualR1=target;return Status::applied;}
    unsigned ignored=0;if(!frame.flush(ignored))return frame.a.status;const auto selected=frame.a.get(0x54132);if(!selected)return frame.a.status;
    if(!frame.a.put(0x54133,*selected)||!frame.copy(program_context::bits(*selected),0x1f38,0x3f)||!frame.parameterCopy(false))return frame.a.status;
    writes=pending;actualR1=0x1f38;return Status::applied;
}
} // namespace virion::ti2::program_frame
