#include "virion/ti2_amp_envelope_owner.hpp"
#include <cassert>
#include <sstream>
#include <iostream>
namespace amp=virion::ti2::amp_envelope;
int main() {
    constexpr std::int64_t unit=std::int64_t{1}<<24;
    amp::State s{{17*unit+23,0xb14},-0x100000,71*unit+9};
    amp::initialize(s,0x71040,-1);assert(s.envelope.stage==0xb14&&s.marker==-0x100000);
    amp::initialize(s,0x71040,0);assert(s.envelope.stage==0x71000&&s.envelope.level48==17*unit+23&&s.marker==0);
    amp::initialize(s,0x71040,1);assert(s.envelope.level48==0x1000*unit+23&&s.timer48==71*unit+9);
    amp::Descriptors bank;bank.partR1=0x71040;
    bank.ordinary[0]={10,0x1000+40};bank.ordinary[1]={-1,0};
    assert(*amp::service(s,bank,2)==0x1000+40&&s.envelope.stage==0x71001);
    // A completed attack does not also execute decay on the same owner visit.
    assert(s.envelope.level48==(0x1000+40)*unit);
    s.envelope.stage=0x71000;s.marker=0;
    bank.ordinary[0]={4,-0x100000};
    amp::service(s,bank,2);assert(s.timer48==4*unit&&s.marker==-0x100000);
    amp::service(s,bank,2);assert(s.timer48==0&&s.envelope.stage==0x71000);
    amp::service(s,bank,2);assert(s.timer48==-4*unit&&s.marker==0&&s.envelope.stage==0x71001);
    amp::release(s,0x71040,false);assert(s.envelope.stage==0x71001);
    amp::release(s,0x71040,true);assert(s.envelope.stage==0x71004);
    s.envelope.stage=0xb14;s.envelope.level48=100*unit;
    assert(amp::visit(s,{-3,0},2)==88); // internal linear falling stage
    s.envelope.stage=0xb15;
    amp::visit(s,{-0x100000,-0x100000},2);assert(s.marker==0&&s.envelope.stage==0xb15); // terminal hold
    s.envelope.stage=0xb19;amp::visit(s,{1,-65536},2);assert(s.envelope.stage==0xb18);
    s.envelope.stage=0x12345;assert(!amp::service(s,bank,2));assert(!amp::service(s,bank,8));
    std::istringstream bad("VirionAmpDescriptors 1 0 0");assert(!amp::loadDescriptors(bad,bank,0x71040));
    std::cout<<"PASS AMP initialize/retrigger, one-visit cadence, delay-zero hold, release pointer, linear internal stage, jump/terminal and unknown-descriptor rejection\n";
}
