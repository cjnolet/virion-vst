#include "../mpc/Virion/src/PresetFavorites.hpp"

#include <iostream>
#include <iterator>
#include <stdexcept>
#include <thread>

namespace {
namespace fs=std::filesystem;

void check(bool condition,const char* message) {
    if(!condition)throw std::runtime_error(message);
}

fs::path pluginFolder(const fs::path& drive) {
    const auto folder=drive/"VST2 Plugins"/"FreqHeads - VST - Virion";
    fs::create_directories(folder);
    return folder;
}

void checkSharedPersistence(const fs::path& root) {
    const auto drive=root/"writable";
    const auto folder=pluginFolder(drive);
    const auto storePath=drive/"Virion"/"PresetFavorites-v1";
    const std::string factory="factory:edm:2:43";
    const std::string firstUser="user:0:/drive A/Virion/Patches/one/Same name.mid";
    const std::string secondUser="user:1:/drive A/Virion/Patches/one/Same name.mid";
    const std::string thirdUser="user:0:/drive B/Virion/Patches/two/Same name.mid";
    const std::string unusual="user:0:/drive/Virion/Patches/line\nbreak-\xc3\xa4.virion";
    const std::set<std::string> expected{factory,firstUser,secondUser,thirdUser,unusual};
    {
        auto first=VirionPresetFavorites::open(folder);
        auto second=VirionPresetFavorites::open(folder/".."/"Other folder");
        check(first==second,"instances share the install-drive store");
        check(first->snapshot().empty(),"missing file starts empty");
        check(!fs::exists(storePath),"startup leaves the drive untouched");
        const auto initial=second->revision();
        std::thread firstWorker([&]{first->toggle(factory);first->toggle(firstUser);first->toggle(secondUser);});
        std::thread secondWorker([&]{second->toggle(thirdUser);second->toggle(unusual);});
        firstWorker.join();secondWorker.join();
        check(second->revision()==initial+expected.size(),"shared revision counts edits");
        check(second->snapshot()==expected,"same-title paths and record ordinals are independent");
        check(fs::is_regular_file(storePath),"save outside installed plugin folder");
        check(fs::is_empty(folder),"plugin folder remains empty");
    }
    {
        auto reopened=VirionPresetFavorites::open(folder);
        check(reopened->snapshot()==expected,"saved keys restore in a new store");
        reopened->toggle(secondUser);
    }
    auto remaining=expected;
    remaining.erase(secondUser);
    check(VirionPresetFavorites::open(folder)->snapshot()==remaining,"unmark reopens without that favorite");
    check(std::distance(fs::directory_iterator(storePath.parent_path()),fs::directory_iterator{})==1,
          "successful saves leave no temporary files");
}

void checkSessionOnly(const fs::path& root) {
    const auto folder=pluginFolder(root/"malformed");
    const auto storePath=root/"malformed"/"Virion"/"PresetFavorites-v1";
    fs::create_directory(storePath.parent_path());
    const std::string invalid="VirionPresetFavorites 1\n61\nthis is not a key\n";
    std::ofstream(storePath,std::ios::binary)<<invalid;
    auto malformed=VirionPresetFavorites::open(folder);
    check(malformed->snapshot().empty(),"damaged file does not partially load");
    malformed->toggle("user:0:a");
    check(malformed->snapshot().count("user:0:a")==1,"damaged file still allows session favorites");
    auto input=std::ifstream(storePath,std::ios::binary);
    check(std::string(std::istreambuf_iterator<char>(input),{})==invalid,"damaged file is preserved");

    auto unavailable=VirionPresetFavorites::open(root/"native");
    unavailable->toggle("factory:edm:1:0");
    check(unavailable->snapshot().count("factory:edm:1:0")==1,"native fallback tracks session marks");
    check(VirionPresetFavorites::open(root/"native")->snapshot().empty(),"native fallback stays isolated");
    check(!fs::exists(root/"native"),"fallback creates no storage");
}
}

int main(int argc,char** argv) {
    try {
        check(argc==2,"pass the temporary test workspace");
        const fs::path workspace(argv[1]);
        checkSharedPersistence(workspace);
        checkSessionOnly(workspace);
        std::cout<<"PASS: shared, persistent Favorites and safe session fallback\n";
    } catch(const std::exception& error) {
        std::cerr<<error.what()<<'\n';
        return 1;
    }
}
