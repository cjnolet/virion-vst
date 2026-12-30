#include "mpc_plugin.h"
#include "../mpc/Virion/src/PresetCategories.hpp"

#include <iostream>
#include <iterator>
#include <thread>

namespace {
namespace fs=std::filesystem;
using Categories=VirionPresetCategories;
using Result=Categories::Result;
using Slots=Categories::Slots;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

fs::path pluginFolder(const fs::path& drive) {
    const auto folder=drive/"VST2 Plugins"/"FreqHeads - VST - Virion";
    fs::create_directories(folder);
    return folder;
}

void checkCategoryEdits(const fs::path& root) {
    const auto drive=root/"categories";
    const auto folder=pluginFolder(drive);
    const auto sidecar=drive/"Virion"/"PresetCategories-v1";
    const std::string factory="factory:edm:1:5";
    const std::string user="user:1:/drive/Virion/Patches/line\nbreak-\"label\".mid";
    constexpr auto custom=Categories::firstCustom;
    VirionPresetLibrary library;
    library.entries.push_back({"1:006 Test",Slots{3,6},false,{},factory});
    library.entries.push_back({"USER: Test",Slots{3,0},true,{},user});
    {
        auto first=Categories::open(folder);
        auto second=Categories::open(folder.parent_path()/"Other instance");
        check(first==second,"instances share the category sidecar");
        check(first->snapshot().names[3]=="Pad" && first->snapshot().effective(factory,{3,6})==Slots{3,6},
              "imported tags seed both slots");
        check(!fs::exists(sidecar),"opening the original category list leaves the drive untouched");
        check(first->add("  Chords  ")==Result::ok && first->snapshot().names[custom]=="Chords",
              "new names are trimmed and use the first custom category ID");
        check(first->snapshot().effective("invalid imported bytes",{custom,255})==Slots{0,0},
              "unsupported TI category bytes cannot become custom categories");
        for(const auto* duplicate:{"CHORDS","pad"})
            check(first->add(duplicate)==Result::duplicate,"duplicates are case-insensitive");
        for(const auto* invalid:{" Favorites ", "Uncategorized","","bad\nname","1234567890123456789012345"})
            check(first->add(invalid)==Result::invalid,"reject reserved and invalid names");
        check(first->revision()==1 && second->snapshot().revision==1,"invalid edits do not publish a revision");
        check(second->remove(3,library,"Pad")==Result::inUse,"block deletion with imported assignments");

        Result firstEdit=Result::invalid, secondEdit=Result::invalid;
        std::thread assignFirst([&]{firstEdit=first->assign(factory,{3,6},0,custom,"Chords");});
        std::thread assignSecond([&]{secondEdit=second->assign(factory,{3,6},1,custom,"Chords");});
        assignFirst.join();assignSecond.join();
        check(firstEdit==Result::ok && secondEdit==Result::ok &&
              second->snapshot().effective(factory,{3,6})==Slots{custom,custom},
              "simultaneous changes preserve both slots");
        check(first->remove(custom,library,"Chords")==Result::inUse,"block deletion with duplicate slot references");
        check(first->assign(factory,{3,6},0,0)==Result::ok &&
              first->remove(custom,library,"Chords")==Result::inUse,"the second slot protects its assignment");
        check(first->assign(factory,{3,6},1,6,"Acid")==Result::ok,"choosing the imported category removes that slot override");
        check(second->snapshot().effective(factory,{3,5})==Slots{0,5},
              "an untouched imported slot still follows the source preset");
        check(first->assign(user,{3,0},1,custom,"Chords")==Result::ok,"save an independent category for a user file");
        check(first->remove(custom,VirionPresetLibrary{},"Chords")==Result::inUse,
              "persisted assignments also protect categories when their drive is disconnected");
        check(fs::is_regular_file(sidecar) && fs::is_empty(folder),"save metadata outside the plug-in folder");
    }
    auto reopened=Categories::open(folder);
    check(reopened->snapshot().effective(factory,{3,6})==Slots{0,6} &&
          reopened->snapshot().effective(user,{3,0})==Slots{3,custom},"both slots reopen from the sidecar");
    check(reopened->assign(user,{3,0},0,0)==Result::ok &&
          reopened->remove(3,library,"Pad")==Result::ok && reopened->snapshot().names[3].empty(),
          "unmapped built-in category can be deleted");
    check(reopened->snapshot().effective("another imported preset",{3,0})==Slots{0,0},
          "deletion hides the original code without changing imported files");
    check(reopened->add("pad")==Result::ok && reopened->snapshot().names[3]=="Pad" &&
          reopened->snapshot().effective("another imported preset",{3,0})==Slots{3,0},
          "re-adding a deleted built-in restores its original code");
    library.entries.push_back({"USER: New import",Slots{0,3},true,{},"other"});
    check(reopened->remove(3,library,"Pad")==Result::inUse,"re-added imports block deletion through slot two");

    check(reopened->assign(user,{3,0},1,0)==Result::ok &&
          reopened->remove(custom,library,"Chords")==Result::ok &&
          reopened->add("Leads 2")==Result::ok && reopened->snapshot().names[custom]=="Leads 2",
          "deleting an unused custom category frees its slot");
    check(reopened->remove(custom,library,"Chords")==Result::invalid &&
          reopened->assign(user,{3,0},1,custom,"Chords")==Result::invalid,
          "an old selection or confirmation cannot change a category that reused its code");
    check(std::distance(fs::directory_iterator(sidecar.parent_path()),fs::directory_iterator{})==1,
          "successful saves leave no temporary files");
}

void checkMalformedAndUnwritable(const fs::path& root) {
    const auto folder=pluginFolder(root/"malformed");
    const auto sidecar=root/"malformed"/"Virion"/"PresetCategories-v1";
    fs::create_directory(sidecar.parent_path());
    const std::string invalid="VirionPresetCategories 1\n\"bad record\"\n";
    std::ofstream(sidecar,std::ios::binary)<<invalid;
    auto malformed=Categories::open(folder);
    check(malformed->snapshot().names[1]=="Lead" && malformed->add("New") == Result::ioError,
          "damaged metadata preserves imported defaults and rejects writes");
    check(malformed->revision()==0 && malformed->snapshot().names[Categories::firstCustom].empty(),
          "a failed save cannot change the live list");
    std::ifstream input(sidecar,std::ios::binary);
    check(std::string(std::istreambuf_iterator<char>(input),{})==invalid,"damaged sidecar is preserved");

    const auto blockedFolder=pluginFolder(root/"blocked");
    const auto blockedDirectory=root/"blocked"/"Virion";
    auto unwritable=Categories::open(blockedFolder);
    std::ofstream(blockedDirectory,std::ios::binary)<<"a file occupying the metadata directory";
    check(unwritable->add("New")==Result::ioError && unwritable->revision()==0 &&
          unwritable->snapshot().names[Categories::firstCustom].empty(),
          "a write failure leaves the current list intact");

    auto memory=Categories::open({});
    check(memory->add("Session")==Result::ok &&
          memory->snapshot().names[Categories::firstCustom]=="Session","fixtures can use a session store");
    check(Categories::open({})->snapshot().names[Categories::firstCustom].empty(),"session stores are isolated");
}
}

int main(int argc,char** argv) {
    try {
        check(argc==2,"pass a temporary test workspace");
        const fs::path workspace(argv[1]);
        checkCategoryEdits(workspace);
        checkMalformedAndUnwritable(workspace);
        std::cout<<"PASS: shared preset categories, two-slot edits, protected deletion and persistent sidecar\n";
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
