#include "virion/ti2_character_profiles.hpp"
#include <cstdlib>
#include <iostream>

int main() {
    using namespace virion::ti2::character;
    unsigned accepted=0;
    for(unsigned raw=0;raw<128;++raw) {
        const auto result=fixedTopology(raw);
        const bool wanted=raw==1 || raw==2 || raw==4 || raw==5 || raw==6;
        if(bool(result)!=wanted)return 1;
        if(!result)continue;
        ++accepted;
        if(result->selector!=raw || result->sections!=(raw<3?2u:3u) ||
           result->postGain!=(raw==6) || result->chain[0]!=Section::scaledBiquad)return 2;
        if(raw==1 && result->chain[1]!=Section::biquad)return 3;
        if(raw==2 && result->chain[1]!=Section::firstOrder)return 4;
        if(raw==5 && result->chain[2]!=Section::firstOrder)return 5;
        if((raw==4 || raw==6) && (result->chain[1]!=Section::scaledBiquad ||
                                result->chain[2]!=Section::scaledBiquad))return 6;
    }
    if(accepted!=5)return 7;
    std::cout<<"PASS: fixed Character topology contracts and unsupported-selector rejection\n";
}
