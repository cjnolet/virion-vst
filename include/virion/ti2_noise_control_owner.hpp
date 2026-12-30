#pragma once
#include "ti2_noise_color.hpp"
#include "ti2_part_control_owner.hpp"

namespace virion::ti2::noise_control {
using Word=std::int32_t;
struct Globals {Word interpolationY4847A=0;};
enum class Status {applied,uninitialized,unsupportedReceiver,missingMetadata,receiverMismatch,invalidInput};
class Owner final {
public:
    bool initialize(const noise_color::Resources& resources)noexcept {
        if(!resources.valid())return false;resources_=resources;ready_=true;return true;
    }
    Status receive(unsigned ordinal,Word raw,const ti2_control_receivers::Metadata& metadata,
                   part_control::PartSnapshot& part,Globals& globals)const noexcept {
        if(ordinal!=37&&ordinal!=39)return Status::unsupportedReceiver;
        if(!ready_)return Status::uninitialized;
        if(!metadata.valid())return Status::missingMetadata;
        const auto b=metadata.binding(ordinal);
        if(!b||b->callback!=(ordinal==37?0x4fe8du:0x4fe92u))return Status::receiverMismatch;
        if(raw<0||raw>0x7fffff||!part.valid()||!noise_color::word(globals.interpolationY4847A))return Status::invalidInput;
        if(ordinal==37) {
            const auto value=noise_color::amount(resources_,raw);if(!value)return Status::invalidInput;
            part.x[0x53]=*value;
            globals.interpolationY4847A=Word(dsp_lab::sign_extend((part.originalR1+(part.originalR1>=0x4000?0x169:0))&0xffffffu,24));
        } else part.y[0x53]=raw;
        return Status::applied;
    }
private:
    noise_color::Resources resources_{};bool ready_=false;
};
} // namespace virion::ti2::noise_control
