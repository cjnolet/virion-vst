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
    VirionPresetLibrary fixture;
    fixture.entries={{"1:001 zeta",{},false,{}},{"2:002 alpha",{},false,{}},
                     {"USER: Beta",{},true,{}},{"USER bank: ALPHA",{},true,{}}};
    fixture.categories[0]={0,1,2,3};fixture.categories[1]={2,3};
    fixture.sortCategories();
    check(fixture.categories[0]==std::vector<int>({1,3,2,0}),
          "names sort case-insensitively without bank/category prefixes, with stable duplicates");
    check(fixture.categories[1]==std::vector<int>({3,2}),"user-file categories sort by the same name rule");
    check(fixture.entries[0].name=="1:001 zeta" && fixture.entries[1].name=="2:002 alpha",
          "alphabetical browsing leaves stored names and program indices unchanged");
    VirionPresetLibrary actual;actual.loadFromDrives({},[](size_t,const VirionPresetEntry&,const virion::Patch&){});
    check(actual.entries.size()==256,"the original two EDM banks remain complete");
    for(const auto& group:actual.categories) {
        std::string previous;
        for(const auto program:group) {
            const auto title=lower(VirionPresetLibrary::title(actual.entries[size_t(program)]));
            check(previous<=title,"every actual preset category is alphabetical");previous=title;
        }
    }
    std::cout<<"PASS: 256 EDM presets, all categories, mixed case, user names, stable duplicates and unchanged program indices\n";
}
