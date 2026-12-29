#include "mpc_plugin.h"
#include "virion/virus_import.hpp"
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
    VirionPresetLibrary actual;actual.loadFromDrives({},[](size_t,const VirionPresetEntry&,const virion::Patch&){});
    check(actual.entries.size()==256,"the original two EDM banks remain complete");
    for(const auto& group:actual.categories) {
        std::string previous;
        for(const auto program:group) {
            const auto title=lower(VirionPresetLibrary::hostName(actual.entries[size_t(program)]));
            check(previous<=title,"every actual preset category is alphabetical");previous=title;
        }
    }
    std::cout<<"PASS: 256 EDM presets, all categories, mixed case, user names, stable duplicates and unchanged program indices\n";
}
