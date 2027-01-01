#define VIRION_ADAPTER_TEST
#include "../mpc/Virion/src/Virion.cpp"
#include "allocation_probe.hpp"
#include <iostream>
#include <map>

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
    check(VirionPresetLibrary::categoryText({"",{{3,21}}})=="Pad / Digital",
          "both preset category names appear in their stored order");
    check(VirionPresetLibrary::categoryText({"",{{0,21}}})=="Digital" &&
          VirionPresetLibrary::categoryText({"",{{3,255}}})=="Pad" &&
          VirionPresetLibrary::categoryText({"",{{0,255}}}).empty(),
          "missing and invalid tags do not produce separators or placeholder text");
    for(unsigned first=0;first<VirionPresetLibrary::categoryNames.size();++first)
        for(unsigned second=0;second<VirionPresetLibrary::categoryNames.size();++second)
            check(VirionPresetLibrary::categoryText({"",{{first,second}}}).size()<=31,
                  "every pair fits the MPC parameter display buffer");
    {
        VirionPresetLibrary library;
        for(int i=0;i<8192;++i) {
            char title[48];std::snprintf(title,sizeof(title),"USER: preset-%04d",i);
            library.entries.push_back({title,{},true,{}});
            library.categories[0].insert(library.categories[0].begin(),i);
        }
        library.sortCategories();
        library.categories[3]={0,1,2};library.categories[4]={1,2,3};
        library.entries[1].favoriteKey="favorite-one";
        library.entries[3].favoriteKey="favorite-three";
        VirionPresetSearch search;search.prepare(library);
        const auto last=search.update(0,1);
        check(last && last->count==8192 && last->rows[6]==8192 && last->rows[7]==0,
              "8192 presets use the same fixed 21 row bindings and seven visible rows");
        static_assert(sizeof(VirionPresetSearch::View)<=128,"audio receives a bounded viewport, not the catalogue");
        const auto combined=search.update((1u<<2)|(1u<<3),0);
        check(combined && combined->count==4 && combined->rows[0]==1 && combined->rows[3]==4,
              "multiple categories form an alphabetical union without duplicated presets");
        check(search.step(1,1)==2 && search.step(1,-1)==0 && search.step(3,1)==0 && search.step(0,-1)==3,
              "previous and next use the filtered order and wrap at each end");
        check(search.step(99,1)==0 && search.step(99,-1)==3 && search.step(3,2)==1,
              "stepping from outside the filter enters at the matching end, including repeated presses");
        check(search.replaceFavorites(library,{"favorite-one","favorite-three"}),"favorites change the search index");
        const auto favorites=search.update(0,0,false,false,true);
        check(favorites && favorites->count==2 && favorites->rows[0]==2 && favorites->rows[1]==4 &&
              search.step(1,1)==3,"Favorites alone lists only starred presets and steps within the result");
        const auto mixed=search.update(1u<<2,0,false,false,true);
        check(mixed && mixed->count==4 && mixed->rows[0]==1 && mixed->rows[1]==2 &&
              mixed->rows[2]==3 && mixed->rows[3]==4,
              "Favorites adds a starred preset outside the selected category without duplicating others");
        check(search.replaceFavorites(library,{"favorite-one"}),"unfavoriting updates the search index");
        const auto remaining=search.update(1u<<2,0,false,false,true);
        check(remaining && remaining->count==3 && remaining->rows[3]==0,
              "removing a favorite outside the selected category removes it from the open results");
        for(char ch:std::string("PrEsEt-000"))check(search.type(unsigned(ch)),"query input is queued");
        check(search.type('3'),"a query targeting a non-favorite is queued");
        const auto searchedFavorites=search.update(0,0,false,false,true);
        check(searchedFavorites && searchedFavorites->count==0,"the search also narrows Favorites");
        check(search.type(8),"Backspace is queued");
        const auto matches=search.update(0,0);
        check(matches && matches->count==10 && matches->top==0,
              "search is case-insensitive and preserves the requested viewport");
        check(search.type(127),"Clear queued");
        for(int i=0;i<60;++i)check(search.type('A'),"bounded text input queued");
        search.update(0,0);
        check(search.text().size()==VirionPresetSearch::maxText,"query length is bounded");
        check(search.step(0,1)<0 && search.step(0,-1)<0,"previous and next leave the preset intact when no results match");
    }
    {
        VirionPresetLibrary library;
        library.entries={
            {"1:001 Alpha",{{1,0}},false,{},"alpha"},
            {"USER: Beta",{{2,22}},true,{},"beta"},
            {"USER: Gamma",{{0,0}},true,{},"gamma"},
            {"1:004 Zulu",{{2,0}},false,{},"zulu"},
        };
        library.categories[0]={0,1,2,3};
        library.categories[1]={1,2};
        library.categories[2]={2};
        library.categories[3]={0};
        library.categories[4]={1,3};
        library.categories[24]={1};
        VirionPresetSearch search;
        search.prepare(library);
        const auto lead=1u<<2, bass=1u<<3, user=1u, uncategorized=1u<<1;
        const auto firstCustom=1u, lastCustom=1u<<23;
        const auto original=search.update(lead,0);
        check(original && original->count==1 && original->rows[0]==1,"initial imported category matches");
        std::map<std::string,std::array<unsigned,2>> assigned{
            {"alpha",{{23,23}}},{"zulu",{{46,2}}},
        };
        const auto effective=[&](const VirionPresetEntry& entry) {
            const auto found=assigned.find(entry.favoriteKey);
            return found==assigned.end()?entry.categories:found->second;
        };
        check(search.replaceCategories(library,effective),"changed assignments reindex the open browser");
        check(!search.replaceCategories(library,effective),"unchanged metadata requires no second reindex");
        const auto changed=search.update(lead,0);
        check(changed && changed->count==0 && changed->rows[0]==0,"live filter removes the reassigned preset");
        const auto combined=search.update(bass,0,false,false,false,firstCustom|lastCustom);
        check(combined && combined->count==3 && combined->rows[0]==1 && combined->rows[1]==2 && combined->rows[2]==4,
              "both custom mask boundaries union with built-in filters without duplicates");
        check(search.replaceFavorites(library,{"gamma"}),"favorite metadata remains separate from categories");
        const auto mixed=search.update(bass,0,false,false,true,firstCustom|lastCustom);
        check(mixed && mixed->count==4 && mixed->rows[2]==3,"favorites join the custom and built-in category union");
        check(search.type('z'),"custom category filtering retains search");
        const auto query=search.update(0,0,false,false,false,lastCustom);
        check(query && query->count==1 && query->rows[0]==4,"query narrows custom category results");
        assigned["alpha"]={{0,0}};
        check(search.replaceCategories(library,effective),"clearing both assignments updates the filter index");
        const auto emptied=search.update(0,0,false,true,false,firstCustom);
        check(emptied && emptied->count==0,"clearing an assignment removes it from its custom category");
        const auto noTags=search.update(uncategorized,0);
        check(noTags && noTags->count==2 && noTags->rows[0]==1 && noTags->rows[1]==3,
              "presets with no assigned categories appear in Uncategorized");
        const auto personal=search.update(user,0);
        check(personal && personal->count==2 && personal->rows[0]==2 && personal->rows[1]==3,
              "category editing preserves the independent User filter");
        const auto lastBuiltIn=search.update(1u<<23,0);
        check(lastBuiltIn && lastBuiltIn->count==1 && lastBuiltIn->rows[0]==2,
              "the last built-in category retains its saved mask bit");
        check(library.entries[0].categories[0]==1 && library.entries[3].categories[0]==2,
              "category reindexing leaves the imported catalogue untouched");
    }
    AEffect effect{};
    auto plugin=std::make_unique<Virion>(false,false);
    effect.object=plugin.get();plugin->effect_=&effect;
    plugin->host_=[](AEffect* instance,VstInt32 opcode,VstInt32 index,VstIntPtr,void*,float value)->VstIntPtr {
        if(opcode==audioMasterVersion)return 2400;
        if(opcode==audioMasterAutomate && (index==kBrowserSearchTextIndex || index==kBrowserSearchCommandIndex))
            static_cast<Virion*>(instance->object)->setNormalised(index,value);
        return 1;
    };
    plugin->set(kEngineThreadIndex,0);plugin->prepare(48000,32);
    std::array<float,32> left{},right{};float* outputs[]{left.data(),right.data()};
    mpc::ProcessContext ctx;ctx.outputs=outputs;ctx.numOutputs=2;ctx.numFrames=32;ctx.sampleRate=48000;
    const auto pump=[&](auto ready) {
        for(unsigned attempt=0;attempt<1500;++attempt) {
            allocation_probe::allocations=0;allocation_probe::trackAllocations=true;
            plugin->process(ctx);allocation_probe::trackAllocations=false;
            check(allocation_probe::allocations==0,"browser processing never allocates on audio");
            if(ready())return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        return false;
    };
    VirionPresetLibrary reference;reference.load();
    auto order=reference.categories[0];
    constexpr int factoryCount=int(VirionPresetLibrary::factoryCount);
    check(order.size()==size_t(factoryCount) && reference.entries[size_t(order.front())].init,
          "the factory browser contains Init and all EDM presets");
    std::stable_sort(order.begin()+1,order.end(),[&](int a,int b) {
        return VirionPresetLibrary::searchTitle(reference.entries[size_t(a)])<
               VirionPresetLibrary::searchTitle(reference.entries[size_t(b)]);
    });
    const int active=plugin->currentProgram();
    const auto rank=size_t(std::find(order.begin(),order.end(),active)-order.begin());
    check(rank==0,"Init is active and appears first in the factory catalogue");
    constexpr size_t visible=VirionPresetSearch::visibleRows;
    const auto first=rank<visible?size_t(0):rank-visible+1;
    plugin->set(kUIBrowserOpenIndex,1);
    check(pump([&]{
        if(plugin->getInt(kBrowserCountIndex)!=factoryCount ||
           plugin->getInt(kBrowserSelectionRowIndex)!=int(rank-first+1))return false;
        for(size_t row=0;row<kBrowserRows.size();++row) {
            const auto index=first+row;
            if(plugin->getInt(kBrowserRows[row])!=(index<order.size()?order[index]+1:0))return false;
        }
        return true;
    }),
          "the list opens with Init first and highlighted, then the remaining presets in alphabetical order");
    check(plugin->displayText(kBrowserRows[0])=="Init","the first row shows Init");
    check(plugin->displayText(kBrowserCountIndex)==std::to_string(factoryCount)+" presets","total preset count is visible");
    std::string previous;
    for(const auto index:kBrowserRows) {
        if(index==kBrowserRows[0])continue;
        if(plugin->getInt(index)==0)break;
        const auto title=lower(plugin->displayText(index));
        check(previous<=title,"preset names sort alphabetically, independently of category/bank prefixes");previous=title;
    }
    const auto toggle=[&](int category){plugin->set(kBrowserCategoryCommandIndex,float(category+1));};
    const auto& names=plugin->param(kBrowserCategoryIndex).choices;
    const int lead=int(std::find(names.begin(),names.end(),"Lead")-names.begin());
    const int bass=int(std::find(names.begin(),names.end(),"Bass")-names.begin());
    std::array<bool,factoryCount> included{};
    for(const int category:{lead,bass})for(const int program:reference.categories[size_t(category)])included[size_t(program)]=true;
    const auto unionCount=int(std::count(included.begin(),included.end(),true));
    const int marked=order[0],unmarked=order[1];
    plugin->setProgram(marked);
    plugin->set(kBrowserSearchCommandIndex,float(VirionPresetSearch::toggleFavorite));
    plugin->setProgram(unmarked);
    plugin->set(kBrowserCategoryCommandIndex,float(VirionPresetSearch::favoritesCategoryCommand));
    check(pump([&]{return plugin->getBool(kBrowserFavoritesFilterIndex) &&
                        plugin->getInt(kBrowserCountIndex)==1 && plugin->getInt(kBrowserRows[0])==marked+1 &&
                        !plugin->getBool(kBrowserFavoriteIndex);}),
          "a star tap marks the preset active at the tap and filters the list without selecting it");
    plugin->setProgram(marked);
    check(pump([&]{return plugin->getBool(kBrowserFavoriteIndex);}),"the marked current preset shows its filled star");
    const auto favoriteProject=plugin->internalSaveState();
    toggle(0);
    check(pump([&]{return !plugin->getBool(kBrowserFavoritesFilterIndex) && plugin->getInt(kBrowserCountIndex)==factoryCount;}),
          "All / Clear removes the Favorites filter without removing the mark");
    check(plugin->internalLoadState(favoriteProject.data(),favoriteProject.size()),"the project restores the Favorites filter");
    check(pump([&]{return plugin->getBool(kBrowserFavoritesFilterIndex) && plugin->getInt(kBrowserCountIndex)==1;}),
          "the restored filter uses library favorites");
    plugin->set(kBrowserSearchCommandIndex,float(VirionPresetSearch::toggleFavorite));
    check(pump([&]{return !plugin->getBool(kBrowserFavoriteIndex) && plugin->getInt(kBrowserCountIndex)==0;}),
          "tapping the filled star removes the mark and clears the only result");
    toggle(0);
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==factoryCount;}),"clearing Favorites restores the catalogue");
    toggle(lead);toggle(bass);
    const auto mask=(1u<<(lead-1))|(1u<<(bass-1));
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==unionCount;}),"Lead and Bass can be selected together");
    check(uint32_t(plugin->getInt(kBrowserCategoriesIndex))==mask && plugin->displayText(kBrowserCategoriesIndex)=="2 selected",
          "one mask stores all selected categories and the header reports the selection");
    const auto project=plugin->internalSaveState();toggle(0);
    check(plugin->internalLoadState(project.data(),project.size()),"category selection project restores");
    check(uint32_t(plugin->getInt(kBrowserCategoriesIndex))==mask,"multiple categories survive project recall");
    check(uint32_t(plugin->getInt(kBrowserCategorySummaryIndex))==mask,
          "the category summary reflects the restored selection before the first display tick");
    plugin->set(kBrowserCategoriesIndex,16777215.f);
    check(plugin->getInt(kBrowserCategoriesIndex)==16777215,"all24category bits retain exact values through normalized VST storage");
    toggle(0);
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==factoryCount;}),"All clears the category selection");
    const auto key=[&](unsigned value) {
        plugin->set(kBrowserSearchCommandIndex,float(value));
        check(plugin->getInt(kBrowserSearchCommandIndex)==0,"keyboard command rearms for repeated keys");
    };
    plugin->set(kBrowserCategoriesOpenIndex,1);
    key('f');
    plugin->set(kBrowserCategoriesOpenIndex,0);
    plugin->set(kBrowserSearchOpenIndex,1);
    for(const auto ch:std::string("hYpErLd"))key(unsigned(ch));
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==1 && plugin->displayText(kBrowserRows[0])=="HyperLd QR";}),
          "case-insensitive substring search finds the original HyperLd preset");
    check(plugin->displayText(kBrowserCountIndex)=="1 of "+std::to_string(factoryCount)+" presets","filtered and total counts are visible");
    check(plugin->displayText(kBrowserSearchTextIndex)=="hYpErLd","search box displays entered text");
    key('~');
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==0 && plugin->getInt(kBrowserRows[0])==0;}),
          "zero matches clears the visible rows");
    key(8);
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==1;}),"Backspace restores matches");
    key(127);
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==factoryCount;}),"Clear restores the complete list");
    plugin->set(kBrowserSearchOpenIndex,0);
    plugin->set(kBrowserScrollIndex,1);
    check(pump([&]{return plugin->getInt(kBrowserRows[6])>0 && plugin->getInt(kBrowserRows[7])==0;}),
          "scrollbar reaches the final seven presets without creating row parameters");
    const int expected=plugin->getInt(kBrowserRows[6])-1;
    plugin->set(kBrowserLoads[6],1);
    check(pump([&]{return plugin->currentProgram()==expected;}),"scroll selection loads the displayed preset");
    check(!plugin->getBool(kUIBrowserOpenIndex),"a valid row selection closes the browser");
    check(pump([&]{return plugin->get(kBrowserScrollIndex)==1.f && plugin->getInt(kBrowserRows[7])==0;}),
          "loading a preset retains the scroll position");
    // Searching and scrolling preserve the complete imported Patch until an
    // explicit row selection. Empty categories remain safe and show zero.
    const auto patch=plugin->audiblePatch();
    plugin->set(kBrowserSearchOpenIndex,1);key('H');key('H');
    check(pump([&]{return plugin->displayText(kBrowserSearchTextIndex)=="HH";}),"consecutive identical characters are retained");
    check(virion::samePatch(patch,plugin->audiblePatch()),"searching does not edit the sounding Patch");
    key(127);plugin->set(kBrowserSearchOpenIndex,0);plugin->set(kBrowserCategoryIndex,1);
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==0;}),"empty user category has zero presets");
    plugin->set(kBrowserCategoryIndex,0);plugin->set(kBrowserScrollIndex,0);
    check(pump([&]{return plugin->getInt(kBrowserCountIndex)==factoryCount && plugin->getInt(kBrowserRows[7])>0 &&
                        plugin->displayText(kBrowserSearchTextIndex)=="Search presets...";}),
          "the complete list is restored after clearing the filter");
    std::cout<<"PASS: alphabetical scroll, query/edit/clear/repeat, empty/category counts, displayed selection, no audio allocations\n";
    std::cout<<"BROWSER {\"browser_count\":"<<std::quoted(plugin->displayText(kBrowserCountIndex))
             <<",\"search_text\":"<<std::quoted(plugin->displayText(kBrowserSearchTextIndex))<<",\"browser_rows\":[";
    for(size_t row=0;row<VirionPresetSearch::visibleRows;++row){if(row)std::cout<<',';std::cout<<std::quoted(plugin->displayText(kBrowserRows[row]));}
    std::cout<<"]}\n";
}
