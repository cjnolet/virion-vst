#pragma once
#include "ti2_postmix.hpp"
#include <istream>
#include <string>
namespace virion::ti2::postmix {
inline bool loadResources(std::istream& stream,Resources& output) {
    std::string magic;unsigned version=0;Resources next;
    if(!(stream>>magic>>version>>next.descriptorCount)||magic!="VIRION_TI2_POSTMIX"||version!=2||next.descriptorCount>32)return false;
    for(unsigned i=0;i<next.descriptorCount;++i) {
        auto& d=next.descriptor[i];
        if(!(stream>>d.address>>d.callback>>d.coefficientAddress>>d.lane))return false;
    }
    for(auto& r:next.route)if(!(stream>>r.encoded>>r.left>>r.right))return false;
    for(auto& w:next.master)if(!(stream>>w)||!word(w))return false;
    if(next.master[0]!=0||next.master[32]!=8388607||!validResources(next))return false;
    stream>>std::ws;if(!stream.eof())return false;
    output=next;return true;
}
}
