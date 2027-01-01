#pragma once
#include "../../../include/virion/preset_io.hpp"
#include "../../../include/virion/presets.hpp"
#include "../../../include/virion/virus_import.hpp"
#include <fstream>
#include <cstdio>
#include <stdexcept>
#include <filesystem>
#include <cctype>
#ifdef __linux__
#include <mntent.h>
#endif

struct VirionPresetEntry {
    std::string name;
    std::array<unsigned,2> categories{};
    bool user=false;
    virion::VirusPerformance performance{};
    std::string favoriteKey{};
    bool init=false;
};
struct VirionPresetLibrary {
    inline static constexpr size_t maxPresets=8192;
    inline static constexpr size_t patchesPerFactoryBank=128;
    inline static constexpr size_t edmCount=2*patchesPerFactoryBank;
    inline static constexpr size_t factoryCount=edmCount+1;
    std::vector<VirionPresetEntry> entries;
    // TI2 B123 and B124 use the same fixed table, codes 0 (unset) through 22.
    // OsTIrus parameterDescriptions_TI.json, toText "category".
    inline static constexpr std::array<const char*,23> categoryNames{{
        "Uncategorized","Lead","Bass","Pad","Decay","Pluck","Acid","Classic",
        "Arpeggiator","Effects","Drums","Percussion","Input","Vocoder",
        "Favourite 1","Favourite 2","Favourite 3","Organ","Piano","String","FM","Digital","Atomizer"}};
    std::array<std::vector<int>,categoryNames.size()+2> categories;
    size_t rejectedFiles=0,userCount=0;
    std::string userDirectory;
    static bool isExternalAudioCategory(unsigned code) {return code==12 || code==13;}
    static bool isExternalAudioPreset(const virion::VirusSingle& source) {
        // TI2 B123/B124 categories, B39 Vocoder Mode and D124 Input Mode.
        // Check mode selectors, never Input Select or retained vocoder settings.
        // Legacy v9/v10 stores Input Mode at101. Use the same canonical
        // playback view as the importer; stale destination bytes have no say.
        const auto effective=virion::canonicalTIParameterView(source);
        return isExternalAudioCategory(effective.parameters[251]) ||
               isExternalAudioCategory(effective.parameters[252]) ||
               (effective.parameterCount>167 && effective.parameters[167]!=0) ||
               (effective.parameterCount>508 && effective.parameters[508]!=0);
    }
    static unsigned categoryCode(const VirionPresetEntry& entry) {
        for(const auto code:entry.categories)if(code>0 && code<categoryNames.size())return code;
        return 0;
    }
    static std::string categoryName(const VirionPresetEntry& entry){return categoryNames[categoryCode(entry)];}
    static std::string categoryText(const VirionPresetEntry& entry) {
        std::string text;
        for(const auto code:entry.categories) {
            if(code==0 || code>=categoryNames.size())continue;
            if(!text.empty())text+=" / ";
            text+=categoryNames[code];
        }
        return text;
    }
    static std::string title(const VirionPresetEntry& entry) {
        if(entry.init)return entry.name;
        const auto start=entry.user && entry.name.rfind("USER: ",0)!=0?entry.name.rfind(": ")+2:6;
        return entry.name.substr(std::min(start,entry.name.size()));
    }
    static std::string searchTitle(const VirionPresetEntry& entry) {
        auto text=title(entry);
        for(auto& ch:text)if(ch>='A' && ch<='Z')ch=char(ch-'A'+'a');
        return text;
    }
    static bool isPlaceholder(const VirionPresetEntry& entry) {
        auto text=searchTitle(entry);
        const auto whitespace=[](unsigned char ch){return std::isspace(ch)!=0;};
        while(!text.empty() && whitespace(static_cast<unsigned char>(text.back())))text.pop_back();
        const auto start=text.find_first_not_of(" \t\r\n\f\v");
        if(start==std::string::npos)return false;
        text.erase(0,start);
        return text=="empty" || text=="other / empty";
    }
    void sortCategories() {
        std::vector<std::string> names;names.reserve(entries.size());
        for(const auto& entry:entries) {
            auto name=hostName(entry);
            for(auto& ch:name)if(ch>='A' && ch<='Z')ch=char(ch-'A'+'a');
            names.push_back(std::move(name));
        }
        for(auto& group:categories)std::stable_sort(group.begin(),group.end(),[&](int a,int b){
            if(entries[size_t(a)].init!=entries[size_t(b)].init)return entries[size_t(a)].init;
            return names[size_t(a)]<names[size_t(b)];
        });
    }
    static std::string hostName(const VirionPresetEntry& entry) {
        if(entry.init)return entry.name;
        const auto category=categoryCode(entry);
        const auto start=entry.user && entry.name.rfind("USER: ",0)!=0?entry.name.rfind(": ")+2:6;
        return std::string(category?categoryNames[category]:"Other")+" / "+entry.name.substr(start);
    }
    // MPC OS exposes removable storage below /media and internal storage at /nvme.
    // Resolve the installation drive too, including native development fixtures.
    static bool isMpcDriveMount(const std::filesystem::path& mount) {
        const auto path=mount.lexically_normal().string();
        return path=="/nvme" || path.rfind("/media/",0)==0;
    }
    static std::vector<std::filesystem::path> driveRoots() {
        namespace fs=std::filesystem;
        std::vector<fs::path> roots;
#ifdef __linux__
        if(auto* mounts=setmntent("/proc/mounts","r")) {
            mntent mount{};char buffer[16384];
            while(getmntent_r(mounts,&mount,buffer,sizeof(buffer)))
                if(isMpcDriveMount(mount.mnt_dir))roots.emplace_back(mount.mnt_dir);
            endmntent(mounts);
        }
#endif
        const fs::path folder(mpc::pluginFolder());
        if(folder.parent_path().filename()=="VST2 Plugins")
            roots.push_back(folder.parent_path().parent_path());
        return roots;
    }
    void load() {load([](size_t,const VirionPresetEntry&,const virion::Patch&){});}
    template<class Visitor> void load(Visitor&& visit) {loadFromDrives(driveRoots(),visit);}
    template<class Visitor> void loadFromDrives(const std::vector<std::filesystem::path>& roots,Visitor&& visit) {
        entries.clear();for(auto& group:categories)group.clear();
        rejectedFiles=0;userCount=0;userDirectory="Virion/Patches";
        for(int bank=1;bank<=2;++bank) {
            const auto path=mpc::contentPath("Presets/EDM-Soundbank-"+std::to_string(bank)+".mid");
            if(!loadFile(path,false,bank,visit))throw std::runtime_error("Missing or invalid EDM bank: "+path);
        }
        loadInit(visit);
        namespace fs=std::filesystem;
        std::vector<fs::path> directories,files;
        for(const auto& root:roots) {
            std::error_code error;
            const auto directory=fs::canonical(root/"Virion"/"Patches",error);
            if(!error && fs::is_directory(directory,error))directories.push_back(directory);
        }
        std::sort(directories.begin(),directories.end());
        directories.erase(std::unique(directories.begin(),directories.end()),directories.end());
        for(const auto& directory:directories) {
            std::error_code error;
            for(fs::recursive_directory_iterator it(directory,fs::directory_options::skip_permission_denied,error),end;
                !error && it!=end;it.increment(error)) {
                const auto status=it->symlink_status(error);
                if(error){error.clear();continue;}
                // Do not follow links outside Patches, or recurse through link cycles.
                if(!fs::is_regular_file(status))continue;
                const auto ext=extension(it->path());
                if(ext==".syx" || ext==".sysex" || ext==".mid" || ext==".midi" || ext==".virion")files.push_back(it->path());
            }
        }
        std::sort(files.begin(),files.end());
        files.erase(std::unique(files.begin(),files.end()),files.end());
        std::stable_partition(files.begin(),files.end(),[](const fs::path& file){return extension(file)!=".virion";});
        for(const auto& file:files) {
            std::error_code error;
            const auto size=fs::file_size(file,error);
            if(error || size>8*1024*1024)++rejectedFiles;
            else if(extension(file)==".virion") {
                std::ifstream input(file,std::ios::binary);virion::Patch patch;
                if(entries.size()>=maxPresets || !input || !virion::loadPreset(input,patch))++rejectedFiles;
                else {
                    const auto& source=patch.ti2OriginalParameters;
                    const std::array<unsigned,2> tags=source.present?
                        std::array<unsigned,2>{{source.values[251],source.values[252]}}:std::array<unsigned,2>{};
                    addEntry({"USER: "+file.stem().string(),tags,true,{},userFavoriteKey(file,0)},patch,visit);
                }
            } else if(!loadFile(file,true,0,visit))++rejectedFiles;
        }
        sortCategories();
    }
private:
    template<class Visitor> void loadInit(Visitor& visit) {
        VirionPresetEntry entry{"Init",{},false,{},"factory:init",true};
        auto patch=virion::presets::make("init");
        std::ifstream input(mpc::contentPath("Presets/Init.syx"),std::ios::binary);
        virion::VirusBank data;
        if(input && virion::loadVirusBank(input,data) && data.patches.size()==1 &&
           !isExternalAudioPreset(data.patches.front())) {
            const auto& source=data.patches.front();
            auto imported=virion::importVirusSingle(source);
            entry.categories={{source.parameters[251],source.parameters[252]}};
            entry.performance=imported.performance;
            patch=std::move(imported.patch);
        }
        patch.effects.expanded=true;
        addEntry(std::move(entry),patch,visit);
    }

    static std::string userFavoriteKey(const std::filesystem::path& file,size_t record) {
        // The scan starts at a canonical Patches directory and skips symlinks.
        return "user:"+std::to_string(record)+':'+file.generic_u8string();
    }

    static std::string extension(const std::filesystem::path& file) {
        auto ext=file.extension().string();
        for(auto& ch:ext)ch=char(std::tolower(static_cast<unsigned char>(ch)));
        return ext;
    }
    template<class Visitor> void addEntry(VirionPresetEntry entry,const virion::Patch& patch,Visitor& visit) {
        if(isPlaceholder(entry))return;
        for(auto& code:entry.categories)
            if(code>=categoryNames.size())code=0;
        const int index=int(entries.size());
        entries.push_back(std::move(entry));
        const auto& preset=entries.back();
        visit(size_t(index),preset,patch);
        categories[0].push_back(index);
        if(preset.user){categories[1].push_back(index);++userCount;}
        const auto a=preset.categories[0],b=preset.categories[1];
        if(a)categories[a+2].push_back(index);
        if(b && b!=a)categories[b+2].push_back(index);
        if(!a && !b)categories[2].push_back(index);
    }
    template<class Visitor> bool loadFile(const std::filesystem::path& path,bool user,int bank,Visitor& visit) {
        std::ifstream input(path,std::ios::binary);virion::VirusBank data;
        if(!input || !virion::loadVirusBank(input,data) || data.patches.empty() || (!user && data.patches.size()!=patchesPerFactoryBank))return false;
        for(size_t i=0;i<data.patches.size();++i) {
            const auto& source=data.patches[i];
            if(isExternalAudioPreset(source))continue;
            if(entries.size()>=maxPresets)return false;
            char prefix[16];std::snprintf(prefix,sizeof(prefix),"%d:%03u ",bank,unsigned(i+1));
            const auto name=user?"USER "+path.stem().string().substr(0,12)+": "+source.name():std::string(prefix)+source.name();
            auto imported=virion::importVirusSingle(source);
            imported.patch.effects.expanded=true;
            // Use the original slot before any filtering or sorting changes the catalogue index.
            auto favoriteKey=user?userFavoriteKey(path,i):"factory:edm:"+std::to_string(bank)+':'+std::to_string(i);
            addEntry({name,{{source.parameters[251],source.parameters[252]}},user,imported.performance,std::move(favoriteKey)},imported.patch,visit);
        }
        return true;
    }
};
