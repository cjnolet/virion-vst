#include "virion/virus_import.hpp"
#include "virion/patch_equal.hpp"
#include <cstdlib>
#include <fstream>
#include <iostream>

namespace {
void check(bool okay,const char* message) {
    if(!okay){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
bool unmapped(const virion::VirusImport& result,unsigned i) {
    return std::find(result.unmappedParameters.begin(),result.unmappedParameters.end(),i)!=result.unmappedParameters.end();
}
virion::VirusSingle fixture(unsigned version) {
    virion::VirusSingle source;
    for(unsigned i=0;i<512;++i)source.parameters[i]=(i*37+19)%128;
    source.parameters[0]=version;source.parameters[1]=6;
    source.device=3;source.bank=5;source.program=7;
    return source;
}
void checkImport(const virion::VirusSingle& source,const virion::VirusSingle& effective) {
    using namespace virion;
    const auto imported=importVirusSingle(source), repeated=importVirusSingle(imported.source);
    check(samePatch(imported.patch,importVirusSingle(effective).patch),"all imported controls equal a single effective-v12 import");
    check(samePatch(imported.patch,repeated.patch) && imported.warnings==repeated.warnings &&
          imported.unmappedParameters==repeated.unmappedParameters,"repeat import is deterministic without double migration");
    check(imported.source.parameters==source.parameters && imported.source.parameterCount==source.parameterCount &&
          imported.source.device==source.device && imported.source.bank==source.bank && imported.source.program==source.program,
          "complete source and addressing retained");
    std::vector<std::uint8_t> before,after;
    check(encodeVirusSingle(source,before)&&encodeVirusSingle(imported.source,after)&&before==after,"export preserves original wire bytes/checksums");
}
}
int main(int argc,char** argv) {
    using namespace virion;
    unsigned boundaries=0;
    for(unsigned version:{9u,10u,11u,12u})for(unsigned distortion:{17u,18u,19u,20u})
        for(unsigned bank:{2u,3u})for(unsigned flag:{0u,1u,2u,127u}) {
            auto source=fixture(version);auto expected=source;
            source.parameters[228]=expected.parameters[228]=distortion;
            source.parameters[275]=expected.parameters[275]=bank;
            source.parameters[255]=expected.parameters[255]=flag;
            auto& p=expected.parameters;
            if(version==9) {
                p[255]=flag<2?flag:0;
                if(distortion<=17)p[329]=127;
                if(distortion<=19)p[330]=64;
                if(bank==2)p[281]=64;
            }
            if(version<=10) {
                p[103]=1;p[104]=127;p[128]=64;p[50]=source.parameters[38];p[143]=source.parameters[129];
                for(unsigned i=0;i<6;++i)p[504+i]=source.parameters[97+i];
            }
            if(version<=11) {
                constexpr std::array<std::uint8_t,10> envelopes{{20,70,0,64,70,20,70,0,64,70}};
                std::copy(envelopes.begin(),envelopes.end(),p.begin()+336);p[0]=12;
            }
            const auto effective=canonicalTIParameterView(source);
            check(effective.parameters==p,"full payload matches each independent threshold oracle");
            check(effective.parameters[1]==6,"byte1 is serialized before firmware scratch reset");
            check(canonicalTIParameterView(effective).parameters==p,"canonical upgrade is idempotent");
            checkImport(source,effective);++boundaries;
        }
    for(unsigned version:{0u,8u,13u,127u}) {
        auto source=fixture(version);
        check(canonicalTIParameterView(source).parameters==source.parameters,"unsupported versions are not extrapolated");
        checkImport(source,source);
    }
    for(unsigned version:{9u,10u,11u})for(unsigned count:{0u,256u,511u,513u}) {
        auto source=fixture(version);source.parameterCount=count;
        check(canonicalTIParameterView(source).parameters==source.parameters,"only exactly512 encodings migrate");
        if(count==256)checkImport(source,source);
    }
    for(unsigned version:{9u,10u}) {
        auto source=fixture(version);const auto result=importVirusSingle(source);
        for(unsigned old:{38u,97u,98u,99u,100u,129u})check(!unmapped(result,old),"consumed aliases retain original diagnostic provenance");
        for(unsigned unused:{50u,101u,102u,143u,504u,505u,506u,507u,508u,509u})
            check(unmapped(result,unused),"overwritten storage and unsupported legacy consumers remain unmapped");
        check(result.patch.tiModulation.unisonLfoPhase==source.parameters[100],"legacy linked phase reaches the native state");
    }
    for(unsigned version:{11u,12u}) {
        auto source=fixture(version);source.parameters[50]=source.parameters[143]=source.parameters[103]=source.parameters[104]=0;
        source.parameters[504]=source.parameters[505]=source.parameters[506]=0;
        const auto result=importVirusSingle(source);
        check(result.patch.ringModLevel==0 && result.patch.arpeggiator.mode==ArpMode::off && result.patch.effects.chorusType==0 &&
              result.patch.effects.chorusSecondaryMix==0 && result.patch.unison==UnisonCount::one &&
              result.patch.ti2UnisonDetuneRaw==0 && result.patch.ti2UnisonSpreadRaw==0,"modern explicit Off/zero beats conflicting legacy bytes");
        check(!unmapped(result,50)&&!unmapped(result,143)&&unmapped(result,38)&&unmapped(result,129),"modern diagnostic provenance remains canonical");
    }
    unsigned liveCases=0;
    if(argc==2) {
        std::ifstream file(argv[1],std::ios::binary);check(bool(file),"read receipt payload pairs");
        while(file.peek()!=std::char_traits<char>::eof()) {
            VirusSingle source,live;
            check(bool(file.read(reinterpret_cast<char*>(source.parameters.data()),512)) &&
                  bool(file.read(reinterpret_cast<char*>(live.parameters.data()),512)),"complete receipt pair");
            const auto effective=canonicalTIParameterView(source);
            check(effective.parameters==live.parameters,"all512 bytes match retained qualified live readback");
            checkImport(source,live);++liveCases;
        }
        check(liveCases>0,"at least one retained readback compared");
    } else check(argc==1,"optional receipt payload-pairs file");
    std::cout<<"PASS: "<<boundaries<<" boundary cases, idempotence, source/export, modern authority, diagnostics; "<<liveCases<<" retained live512 pairs\n";
}
