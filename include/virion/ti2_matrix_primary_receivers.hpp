#pragma once
#include "ti2_matrix_word_source.hpp"
#include "ti2_primary_control_receivers.hpp"

namespace virion::ti2::matrix_primary {
using Word=std::int32_t;
namespace pc=part_control;
// Canonical physical X/Y rows used by the dispatched primary receivers.
// All state is owned by value; matrix transaction copies never retain pointers
// into an earlier policy. A caller must use these same rows for later source
// frontend/service visits, rather than maintaining a second physical history.
struct Physical {
    std::array<pc::PhysicalWorkingCopy,55> rows{};
    unsigned count=0;
    Word interpolationY4847A=0;
    bool valid()const noexcept {
        if(count<1||count>55||!pc::word(interpolationY4847A))return false;
        for(const auto& row:rows)for(unsigned j=0;j<50;++j)
            if(!pc::word(row.x[j])||!pc::word(row.y[j]))return false;
        return true;
    }
};
class Receiver final {
public:
    bool initialize(const primary_receivers::Resources& resources,
                    const ti2_control_receivers::Metadata& metadata,
                    const Physical& original)noexcept {
        if(!metadata.valid()||!original.valid())return false;
        primary_receivers::Owner owner;if(!owner.initialize(resources))return false;
        owner_=owner;metadata_=metadata;physical_=original;initialized_=true;return true;
    }
    bool initialized()const noexcept{return initialized_;}
    const Physical& physical()const noexcept{return physical_;}
    bool operator()(const matrix_words::Publication& publication,pc::PartSnapshot& part,
                    pc::Expanded&,matrix_words::Globals& globals,
                    matrix_words::SourceWords&)noexcept {
        if(!initialized_||!globals.valid())return false;
        const auto ordinal=ti2_control_receivers::Metadata::ordinal(publication.descriptor);
        if(!ordinal||!primary_receivers::receiver(*ordinal))return false;
        const auto binding=metadata_.binding(*ordinal);
        if(!binding||binding->descriptor!=publication.descriptor)return false;
        primary_receivers::Globals g{physical_.interpolationY4847A,globals.revision55FE4,physical_.count};
        primary_receivers::Voices views;
        for(unsigned i=0;i<55;++i) {
            views.physical[i]=&physical_.rows[i];
            views.part[i]=std::uint32_t(physical_.rows[i].x[0x2c])&0xffffffu;
        }
        if(owner_.receive(*ordinal,publication.coordinate,metadata_,part,g,views,publication.accumulatorWord)!=primary_receivers::Status::applied)return false;
        physical_.interpolationY4847A=g.interpolationY4847A;globals.revision55FE4=g.revision55FE4;
        return true;
    }
private:
    bool initialized_=false;
    primary_receivers::Owner owner_{};
    ti2_control_receivers::Metadata metadata_{};
    Physical physical_{};
};
} // namespace virion::ti2::matrix_primary
