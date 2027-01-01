#include "mpc_plugin.h"
#include "virion/virus_import.hpp"
#include "virion/patch_equal.hpp"
#include "../mpc/Virion/src/PresetLibrary.hpp"
#include <iostream>

namespace {
void check(bool ok,const char* message) {
    if(!ok){std::cerr<<"FAIL: "<<message<<'\n';std::exit(1);}
}
std::string lower(std::string text) {
    for(auto& ch:text)if(ch>='A' && ch<='Z')ch=char(ch-'A'+'a');
    return text;
}
}
int main() {
    for(const auto& name:{"1:001 Empty","2:127  EMPTY  ","USER: Other / Empty",
                          "USER bank: Empty","USER: \tother / empty\t"})
        check(VirionPresetLibrary::isPlaceholder({name,{},std::string(name).rfind("USER",0)==0,{}}),"placeholder names ignore prefixes, case and padding");
    for(const auto& name:{"1:001 Empty Pad","USER: NotEmpty","USER bank: Other / Empty Space","USER: "})
        check(!VirionPresetLibrary::isPlaceholder({name,{},std::string(name).rfind("USER",0)==0,{}}),"only complete placeholder names are excluded");
    virion::VirusSingle external;
    for(const size_t category:{251u,252u})for(const unsigned code:{12u,13u}) {
        external.parameters[category]=uint8_t(code);
        check(VirionPresetLibrary::isExternalAudioPreset(external),"Input and Vocoder excluded in either category");
        external.parameters[category]=0;
    }
    for(const size_t mode:{167u,508u}) {
        external.parameters[mode]=1;
        check(VirionPresetLibrary::isExternalAudioPreset(external),"active untagged Input and Vocoder modes excluded");
        external.parameters[mode]=0;
    }
    external.parameters[509]=1; // Input Select defaults to a nonzero channel.
    external.parameters[168]=64; // Retained vocoder settings do not enable it.
    check(!VirionPresetLibrary::isExternalAudioPreset(external),"ordinary synth patches retain dormant input/vocoder controls");
    external.parameterCount=256;external.parameters[508]=1;
    check(!VirionPresetLibrary::isExternalAudioPreset(external),"absent long-dump input mode is not interpreted");
    VirionPresetLibrary fixture;
    fixture.entries={{"1:001 zeta",{{1,2}},false,{}},{"2:002 alpha",{{2,1}},false,{}},
                     {"USER: Beta",{{1,0}},true,{}},{"USER bank: ALPHA",{{2,0}},true,{}},
                     {"1:003 Aardvark",{},false,{}}};
    fixture.categories[0]={0,1,2,3,4};fixture.categories[1]={2,3};
    fixture.sortCategories();
    check(fixture.categories[0]==std::vector<int>({1,3,2,0,4}),
          "final names sort category first, then patch name, case-insensitively with stable duplicates");
    check(fixture.categories[1]==std::vector<int>({3,2}),"user-file categories sort by the same name rule");
    check(fixture.entries[0].name=="1:001 zeta" && fixture.entries[1].name=="2:002 alpha",
          "alphabetical browsing leaves stored names and program indices unchanged");
    auto expected=virion::presets::make("init");
    std::ifstream init(mpc::contentPath("Presets/Init.syx"),std::ios::binary);
    const bool hasDump=bool(init);
    if(hasDump) {
        virion::VirusBank dump;
        check(virion::loadVirusBank(init,dump) && dump.patches.size()==1,"the local Init dump is a valid Virus Single");
        expected=virion::importVirusSingle(dump.patches.front()).patch;
    }
    expected.effects.expanded=true;
    VirionPresetLibrary actual;
    size_t initEntries=0;
    actual.loadFromDrives({},[&](size_t,const VirionPresetEntry& entry,const virion::Patch& patch){
        if(!entry.init)return;
        ++initEntries;
        check(virion::samePatch(patch,expected),"Init uses the source import or the native Init fallback");
    });
    check(actual.entries.size()==VirionPresetLibrary::factoryCount,"Init and the original two EDM banks are complete");
    check(initEntries==1 && actual.entries[size_t(actual.categories[0].front())].init,
          "there is one factory Init and it appears first");
    for(const auto& group:actual.categories) {
        std::string previous;
        for(const auto program:group) {
            const auto& entry=actual.entries[size_t(program)];
            if(entry.init) {
                check(previous.empty() && VirionPresetLibrary::hostName(entry)=="Init","Init precedes alphabetical entries");
                continue;
            }
            check(!VirionPresetLibrary::isExternalAudioCategory(entry.categories[0]) &&
                  !VirionPresetLibrary::isExternalAudioCategory(entry.categories[1]),"no external-audio category in factory catalogue");
            const auto title=lower(VirionPresetLibrary::hostName(actual.entries[size_t(program)]));
            check(previous<=title,"every actual preset category is alphabetical");previous=title;
        }
    }
    std::cout<<"PASS: "<<(hasDump?"Imported":"Native")<<" Init first, plus 256 sorted EDM presets\n";
}
