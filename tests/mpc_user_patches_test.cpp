#include "mpc_resources.h"
#include "../mpc/Virion/src/PresetLibrary.hpp"
#include <iostream>

namespace fs=std::filesystem;
void check(bool ok,const char* message) {
    if(!ok)throw std::runtime_error(message);
}
void copyFixture(const fs::path& source,const fs::path& destination) {
    fs::create_directories(destination.parent_path());
    fs::copy_file(source,destination);
}
int main(int argc,char** argv) {
    check(argc==2,"supply a disposable fixture directory");
    const fs::path root=argv[1],usb=root/"Samsung USB",sd=root/"SD Card",nvme=root/"nvme";
    // The SDK caches pluginFolder() at first use: establish the installed
    // fixture before calling any resource helper, just as a fresh host does.
    const auto installed=usb/"VST2 Plugins/FreqHeads - VST - Virion";
    const auto* sourceFolder=std::getenv("MPC_PLUGIN_FOLDER");
    check(sourceFolder!=nullptr,"MPC_PLUGIN_FOLDER supplies the factory fixture");
    for(int i=1;i<=2;++i) {
        const auto name="EDM-Soundbank-"+std::to_string(i)+".mid";
        copyFixture(fs::path(sourceFolder)/"Content/Presets"/name,installed/"Content/Presets"/name);
    }
#ifdef _WIN32
    _putenv_s("MPC_PLUGIN_FOLDER",installed.string().c_str());
#else
    setenv("MPC_PLUGIN_FOLDER",installed.string().c_str(),1);
#endif
    const auto bank=fs::path(mpc::contentPath("Presets/EDM-Soundbank-1.mid"));
    copyFixture(bank,usb/"Virion/Patches/EDM/ROM bank.MID");
    copyFixture(bank,sd/"Virion/Patches/Deep/Nested/Other.midi");
    // Files elsewhere on a drive must not enter the library.
    copyFixture(bank,usb/"Outside.mid");
    copyFixture(bank,usb/"Virion/Old location.mid");
    copyFixture(bank,usb/"Virion/Patches/Ignore.txt");
    fs::create_directories(nvme/"Virion/Patches/Native");
    virion::Patch native;native.cutoffHz=1234;
    const auto nativeFile=nvme/"Virion/Patches/Native/My patch.VIRION";
    const auto saveNative=[&](const virion::Patch& patch) {
        std::ofstream output(nativeFile);
        check(virion::saveSparsePreset(output,patch),"write native fixture");
    };
    saveNative(native);
    virion::VirusBank parsed;
    {std::ifstream input(bank,std::ios::binary);check(virion::loadVirusBank(input,parsed),"read source MIDI bank");}
    for(unsigned version:{9u,10u,11u,12u}) {
        auto patch=parsed.patches.front();patch.parameters[0]=std::uint8_t(version);
        patch.parameters[251]=patch.parameters[252]=patch.parameters[167]=0;
        patch.parameters[101]=2;patch.parameters[508]=0;
        check(VirionPresetLibrary::isExternalAudioPreset(patch)==(version<11),
              "Input Mode follows legacy relocation, not an overwritten modern byte");
        patch.parameters[101]=0;patch.parameters[508]=2;
        check(VirionPresetLibrary::isExternalAudioPreset(patch)==(version>=11),
              "modern Input Mode is authoritative only in the modern layout");
    }
    std::vector<uint8_t> bytes;
    check(virion::encodeVirusSingle(parsed.patches.front(),bytes),"encode individual TI2 patch");
    for(const auto* name:{"Single.SYX","Other.sysex"}) {
        std::ofstream output(sd/"Virion/Patches/Deep"/name,std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    }
    {std::ofstream output(usb/"Virion/Patches/Invalid.mid");output<<"not MIDI";}
    {std::ofstream output(usb/"Virion/Patches/Invalid.virion");output<<"not a patch";}
    {std::ofstream output(usb/"Virion/Patches/Oversized.syx",std::ios::binary);output.seekp(8*1024*1024);output.put(0);}
    // Native and bank placeholder names are omitted before host registration.
    for(const auto* name:{"Empty.virion","  eMpTy  .virion"}) {
        std::ofstream output(nvme/"Virion/Patches/Native"/name);
        check(virion::saveSparsePreset(output,native),"write native placeholder fixture");
    }
    auto empty=parsed.patches.front();
    std::fill(empty.parameters.begin()+240,empty.parameters.begin()+250,' ');
    const std::string emptyName="Empty";
    std::copy(emptyName.begin(),emptyName.end(),empty.parameters.begin()+240);
    check(virion::encodeVirusSingle(empty,bytes),"encode empty TI2 preset");
    {
        std::ofstream output(sd/"Virion/Patches/Empty.syx",std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    }
    {
        // Keep the original valid sibling after an ignored slot in one bank.
        std::ofstream output(sd/"Virion/Patches/Deep/Single.SYX",std::ios::binary);
        output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        check(virion::encodeVirusSingle(parsed.patches.front(),bytes),"encode valid sibling after empty preset");
        output.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    }
    // Exclusions apply to both category positions and to active, untagged modes.
    std::vector<virion::VirusSingle> excluded;
    for(const auto& category:std::array<std::array<unsigned,2>,4>{{{{12,0}},{{1,12}},{{13,1}},{{1,13}}}}) {
        auto patch=parsed.patches.front();patch.parameters[251]=uint8_t(category[0]);patch.parameters[252]=uint8_t(category[1]);
        excluded.push_back(patch);
    }
    for(const unsigned mode:{167u,508u}) {
        auto patch=parsed.patches.front();patch.parameters[251]=patch.parameters[252]=0;patch.parameters[mode]=1;
        excluded.push_back(patch);
    }
    {
        std::ofstream allExcluded(sd/"Virion/Patches/External.syx",std::ios::binary);
        std::ofstream mixed(sd/"Virion/Patches/Deep/Single.SYX",std::ios::binary);
        check(virion::encodeVirusSingle(empty,bytes),"encode placeholder before excluded patches");
        mixed.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        for(const auto& patch:excluded) {
            check(virion::encodeVirusSingle(patch,bytes),"encode excluded category or active mode");
            for(auto* output:{&allExcluded,&mixed})output->write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
        }
        check(virion::encodeVirusSingle(parsed.patches.front(),bytes),"encode valid sibling after external-audio patches");
        mixed.write(reinterpret_cast<const char*>(bytes.data()),std::streamsize(bytes.size()));
    }
    // Neither a directory loop nor a link to an external bank should be followed.
    fs::create_directory_symlink(sd/"Virion/Patches",sd/"Virion/Patches/Deep/Loop");
    fs::create_symlink(bank,sd/"Virion/Patches/Linked.mid");
    fs::create_directory_symlink(usb,root/"USB alias");
    const std::vector<fs::path> drives{sd,root/"Missing",nvme,usb,usb,root/"USB alias"};
    size_t visits=0;bool restoredNative=false;
    VirionPresetLibrary library;
    library.loadFromDrives(drives,[&](size_t index,const VirionPresetEntry& entry,const virion::Patch& patch) {
        check(index==visits++,"visitor receives contiguous program indices");
        if(entry.name=="USER: My patch")restoredNative=patch.cutoffHz==1234 && !patch.effects.expanded;
        else check(patch.effects.expanded,"factory and newly imported Virus patches default to the expanded effects chain");
    });
    const auto total=VirionPresetLibrary::factoryCount+259;
    check(library.entries.size()==total && visits==total,"factory plus two 128-patch banks, two singles and one native patch");
    check(library.userCount==259 && library.categories[1].size()==259,"all extracted bank patches belong to User");
    check(library.categories[0].size()==total,"all imported patches are individually browsable");
    check(library.rejectedFiles==3,"valid excluded banks are skipped without being counted as malformed files");
    check(library.categories[14].empty() && library.categories[15].empty(),"Input and Vocoder categories contain no browsable presets");
    for(const auto& entry:library.entries)
        check(!VirionPresetLibrary::isExternalAudioCategory(entry.categories[0]) &&
              !VirionPresetLibrary::isExternalAudioCategory(entry.categories[1]),"external categories never reach the loaded list");
    check(restoredNative,"native patch settings survive recursive import");
    const auto findNative=[&] {
        const auto result=std::find_if(library.entries.begin(),library.entries.end(),
                                       [](const auto& entry){return entry.name=="USER: My patch";});
        check(result!=library.entries.end(),"the native patch is present after each scan");
        return int(result-library.entries.begin());
    };
    const auto contains=[&](size_t group,int program) {
        const auto& programs=library.categories[group];
        return std::find(programs.begin(),programs.end(),program)!=programs.end();
    };
    check(contains(2,findNative()),"an untagged native patch is indexed under Uncategorized");
    for(const int index:library.categories[1])check(size_t(index)>=VirionPresetLibrary::factoryCount && library.entries[size_t(index)].user,"User excludes factory programs");
    std::vector<std::string> names;
    for(const auto& entry:library.entries)names.push_back(entry.name);
    // Repeat with roots in another order; aliases and repeated drives must not duplicate patches.
    auto reversed=drives;std::reverse(reversed.begin(),reversed.end());
    library.loadFromDrives(reversed,[](size_t,const VirionPresetEntry&,const virion::Patch&){});
    check(library.entries.size()==names.size(),"reloading replaces the library");
    for(size_t i=0;i<names.size();++i)check(library.entries[i].name==names[i],"deterministic ordering across drive enumeration");
    check(VirionPresetLibrary::isMpcDriveMount("/media/Samsung USB"),"MPC removable mount with spaces");
    check(VirionPresetLibrary::isMpcDriveMount("/nvme"),"MPC internal NVMe mount");
    check(!VirionPresetLibrary::isMpcDriveMount("/") && !VirionPresetLibrary::isMpcDriveMount("/media-other"),"ignore system mounts");
    auto tagged=native;
    tagged.ti2OriginalParameters.present=true;
    tagged.ti2OriginalParameters.values[251]=3;
    tagged.ti2OriginalParameters.values[252]=21;
    saveNative(tagged);
    library.loadFromDrives(drives,[](size_t,const VirionPresetEntry&,const virion::Patch&){});
    const int taggedProgram=findNative();
    check(VirionPresetLibrary::categoryText(library.entries[size_t(taggedProgram)])=="Pad / Digital" &&
          contains(1,taggedProgram) && contains(5,taggedProgram) && contains(23,taggedProgram) &&
          !contains(2,taggedProgram),"reopening reads both stored native tags and updates filter membership");
    tagged.ti2OriginalParameters.values[251]=127;
    tagged.ti2OriginalParameters.values[252]=2;
    saveNative(tagged);
    library.loadFromDrives(drives,[](size_t,const VirionPresetEntry&,const virion::Patch&){});
    const int editedProgram=findNative();
    check(VirionPresetLibrary::categoryText(library.entries[size_t(editedProgram)])=="Bass" &&
          contains(4,editedProgram) && !contains(5,editedProgram) && !contains(23,editedProgram),
          "the next scan reads the edited tags and rejects an out-of-range TI2 category code");
    library.loadFromDrives({root/"Missing"},[](size_t,const VirionPresetEntry&,const virion::Patch&){});
    check(library.entries.size()==VirionPresetLibrary::factoryCount && library.userCount==0,"absent patch folders leave factory library intact");
    check(!fs::exists(root/"Missing"),"startup scan does not create folders");
    const auto discovered=VirionPresetLibrary::driveRoots();
    check(std::find(discovered.begin(),discovered.end(),usb)!=discovered.end(),"startup discovers the installation drive");
    library.load();
    check(library.userCount>=128,"default startup loader finds individual bank patches in Virion/Patches");
    std::cout<<"PASS: recursive multi-drive User patches, individual MIDI bank extraction, native/SysEx import, deterministic deduplication and invalid-file isolation\n";
}
