#pragma once

#include "PresetLibrary.hpp"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <iomanip>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string_view>

// Editable category metadata belongs to the library on the install drive.
// All store operations other than revision() are control-thread operations.
class VirionPresetCategories {
public:
    static constexpr unsigned firstCustom=VirionPresetLibrary::categoryNames.size();
    static constexpr unsigned maxCode=firstCustom+23;
    static constexpr unsigned inherited=maxCode+1;
    static constexpr size_t maxNameBytes=24;
    using Slots=std::array<unsigned,2>;
    enum class Result { ok, invalid, duplicate, full, inUse, ioError };

    struct Snapshot {
        std::array<std::string,maxCode+1> names{};
        std::map<std::string,Slots,std::less<>> assignments;
        uint64_t revision=0;

        Slots effective(std::string_view key,Slots imported) const {
            // Out-of-range TI bytes are unclassified, never Virion custom IDs.
            for(auto& code:imported)if(code>=firstCustom)code=0;
            if(const auto entry=assignments.find(key);entry!=assignments.end())
                for(size_t slot=0;slot<imported.size();++slot)
                    if(entry->second[slot]!=inherited)imported[slot]=entry->second[slot];
            for(auto& code:imported)
                if(code>maxCode || names[code].empty())code=0;
            return imported;
        }

        bool inUse(unsigned code,const VirionPresetLibrary& library) const {
            if(!code || code>maxCode || names[code].empty())return false;
            const auto uses=[code](Slots slots){return slots[0]==code || slots[1]==code;};
            // Saved edits can refer to files on a drive that is now disconnected.
            for(const auto& assignment:assignments)
                if(uses(assignment.second))return true;
            for(const auto& entry:library.entries)
                if(uses(effective(entry.favoriteKey,entry.categories)))return true;
            return false;
        }
    };

    static std::shared_ptr<VirionPresetCategories> open(const std::filesystem::path& pluginFolder) {
        const auto path=storePath(pluginFolder);
        if(path.empty())return std::shared_ptr<VirionPresetCategories>(new VirionPresetCategories(path));

        static std::mutex registryMutex;
        static std::map<std::filesystem::path,std::weak_ptr<VirionPresetCategories>> registry;
        const std::lock_guard<std::mutex> lock(registryMutex);
        for(auto it=registry.begin();it!=registry.end();)
            if(it->second.expired())it=registry.erase(it);
            else ++it;
        auto& entry=registry[path];
        if(auto shared=entry.lock())return shared;
        auto shared=std::shared_ptr<VirionPresetCategories>(new VirionPresetCategories(path));
        entry=shared;
        return shared;
    }

    uint64_t revision() const noexcept {return revision_.load(std::memory_order_acquire);}
    Snapshot snapshot() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return state_;
    }

    Result add(std::string_view text,unsigned* added=nullptr) {
        const auto name=cleanName(text);
        if(!validName(name))return Result::invalid;
        const auto key=foldName(name);
        const std::lock_guard<std::mutex> lock(mutex_);
        Snapshot next=state_;
        const auto commitCategory=[&](unsigned code) {
            const auto result=commit(std::move(next));
            if(result==Result::ok && added)*added=code;
            return result;
        };
        for(unsigned code=1;code<firstCustom;++code) {
            if(foldName(VirionPresetLibrary::categoryNames[code])!=key)continue;
            if(!state_.names[code].empty())return Result::duplicate;
            // An imported TI tag always has its original code and spelling.
            next.names[code]=VirionPresetLibrary::categoryNames[code];
            return commitCategory(code);
        }
        auto free=next.names.end();
        for(auto candidate=next.names.begin()+firstCustom;candidate!=next.names.end();++candidate) {
            if(candidate->empty()) {
                if(free==next.names.end())free=candidate;
            } else if(foldName(*candidate)==key)return Result::duplicate;
        }
        if(free==next.names.end())return Result::full;
        *free=name;
        return commitCategory(unsigned(free-next.names.begin()));
    }

    Result assign(std::string_view key,Slots imported,size_t slot,unsigned code,
                  std::optional<std::string_view> expectedName=std::nullopt) {
        if(key.empty() || key.size()>maxKeyBytes || key.find('\0')!=std::string_view::npos ||
           slot>=imported.size() || code>maxCode)return Result::invalid;
        const std::lock_guard<std::mutex> lock(mutex_);
        if((code && state_.names[code].empty()) || (expectedName && state_.names[code]!=*expectedName))
            return Result::invalid;
        if(state_.effective(key,imported)[slot]==code)return Result::ok;
        Snapshot next=state_;
        auto entry=next.assignments.find(key);
        Slots values=entry==next.assignments.end()?Slots{inherited,inherited}:entry->second;
        const unsigned source=imported[slot]<firstCustom?imported[slot]:0;
        values[slot]=source==code?inherited:code;
        if(values==Slots{inherited,inherited}) {
            if(entry!=next.assignments.end())next.assignments.erase(entry);
        } else if(entry!=next.assignments.end())entry->second=values;
        else {
            if(next.assignments.size()>=maxAssignments)return Result::full;
            next.assignments.emplace(std::string(key),values);
        }
        return commit(std::move(next));
    }

    // Call only after explicit confirmation in the editor. Recheck the name
    // and both slots under the same lock that commits assignments or deletes.
    Result remove(unsigned code,const VirionPresetLibrary& library,
                  std::optional<std::string_view> expectedName=std::nullopt) {
        if(!code || code>maxCode)return Result::invalid;
        const std::lock_guard<std::mutex> lock(mutex_);
        if(state_.names[code].empty() || (expectedName && state_.names[code]!=*expectedName))
            return Result::invalid;
        if(state_.inUse(code,library))return Result::inUse;
        Snapshot next=state_;
        next.names[code].clear();
        return commit(std::move(next));
    }

private:
    inline static constexpr std::string_view header="VirionPresetCategories 1";
    static constexpr size_t maxKeyBytes=8192,maxAssignments=16384,maxStoreBytes=16*1024*1024;

    explicit VirionPresetCategories(std::filesystem::path path):path_(std::move(path)) {
        for(unsigned code=1;code<firstCustom;++code)state_.names[code]=VirionPresetLibrary::categoryNames[code];
        if(!path_.empty())readable_=load();
    }

    static std::filesystem::path storePath(const std::filesystem::path& pluginFolder) {
        namespace fs=std::filesystem;
        if(pluginFolder.empty())return {};
        std::error_code error;
        const auto absolute=fs::absolute(pluginFolder,error).lexically_normal();
        if(error || absolute.parent_path().filename()!="VST2 Plugins")return {};
        const auto drive=fs::canonical(absolute.parent_path().parent_path(),error);
        if(error || !fs::is_directory(drive/"VST2 Plugins",error))return {};
        return drive/"Virion"/"PresetCategories-v1";
    }

    static bool missing(std::filesystem::file_status status,const std::error_code& error) {
        return status.type()==std::filesystem::file_type::not_found &&
               (!error || error==std::errc::no_such_file_or_directory);
    }

    static std::string_view cleanName(std::string_view name) {
        const auto first=name.find_first_not_of(' ');
        return first==std::string_view::npos?std::string_view{}:
            name.substr(first,name.find_last_not_of(' ')-first+1);
    }

    static std::string foldName(std::string_view name) {
        std::string key(name);
        for(auto& ch:key)if(ch>='A' && ch<='Z')ch=char(ch-'A'+'a');
        return key;
    }

    static bool validName(std::string_view name) {
        if(name.empty() || name.size()>maxNameBytes ||
           std::any_of(name.begin(),name.end(),[](unsigned char ch){return ch<32 || ch>126;}))return false;
        const auto key=foldName(name);
        constexpr std::array<std::string_view,8> reserved{
            "none","all","clear","all/clear","all / clear","user","uncategorized","favorites"};
        return std::find(reserved.begin(),reserved.end(),key)==reserved.end();
    }

    static bool readQuoted(std::istream& stream,std::string& text) {
        stream>>std::ws;
        return stream.peek()=='"' && bool(stream>>std::quoted(text));
    }

    bool load() {
        namespace fs=std::filesystem;
        std::error_code error;
        const auto directory=fs::symlink_status(path_.parent_path(),error);
        if(missing(directory,error))return true;
        if(error || !fs::is_directory(directory))return false;
        const auto status=fs::symlink_status(path_,error);
        if(missing(status,error))return true;
        if(error || !fs::is_regular_file(status))return false;
        const auto size=fs::file_size(path_,error);
        if(error || size>maxStoreBytes)return false;

        std::ifstream input(path_,std::ios::binary);
        Snapshot loaded;
        std::string line;
        if(!std::getline(input,line) || line!=header)return false;
        for(unsigned code=1;code<=maxCode;++code) {
            auto& name=loaded.names[code];
            if(!readQuoted(input,name))return false;
            if(name.empty())continue;
            if(code<firstCustom) {
                if(name!=VirionPresetLibrary::categoryNames[code])return false;
                continue;
            }
            if(!validName(name) || cleanName(name)!=name)return false;
            const auto key=foldName(name);
            // Also reserve hidden built-in names for their original codes.
            for(unsigned prior=1;prior<code;++prior) {
                const std::string_view label=prior<firstCustom?VirionPresetLibrary::categoryNames[prior]:
                    std::string_view(loaded.names[prior]);
                if(foldName(label)==key)return false;
            }
        }
        size_t count=0;
        if(!(input>>count) || count>maxAssignments)return false;
        for(size_t item=0;item<count;++item) {
            std::string key;
            Slots slots{};
            if(!readQuoted(input,key) || key.empty() || key.size()>maxKeyBytes || key.find('\0')!=std::string::npos ||
               !(input>>slots[0]>>slots[1]) || slots==Slots{inherited,inherited})return false;
            for(const auto code:slots)
                if(code>inherited || (code && code!=inherited && loaded.names[code].empty()))return false;
            if(!loaded.assignments.emplace(std::move(key),slots).second)return false;
        }
        input>>std::ws;
        if(!input.eof() || input.bad())return false;
        state_=std::move(loaded);
        return true;
    }

    bool save(const Snapshot& next) const {
        namespace fs=std::filesystem;
        std::error_code error;
        const auto directory=path_.parent_path();
        if(!fs::is_directory(directory.parent_path()/"VST2 Plugins",error))return false;
        const auto directoryStatus=fs::symlink_status(directory,error);
        if(missing(directoryStatus,error)) {
            error.clear();
            fs::create_directory(directory,error);
            if(error)return false;
        } else if(error || !fs::is_directory(directoryStatus))return false;
        const auto targetStatus=fs::symlink_status(path_,error);
        if(!missing(targetStatus,error) && (error || !fs::is_regular_file(targetStatus)))return false;
        auto temporary=path_;
        temporary+=".tmp-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        const auto temporaryStatus=fs::symlink_status(temporary,error);
        if(!missing(temporaryStatus,error))return false;
        std::ofstream output(temporary,std::ios::binary);
        if(!output)return false;
        output<<header<<'\n';
        for(unsigned code=1;code<=maxCode;++code)output<<std::quoted(next.names[code])<<'\n';
        output<<next.assignments.size()<<'\n';
        for(const auto& [key,slots]:next.assignments)
            output<<std::quoted(key)<<' '<<slots[0]<<' '<<slots[1]<<'\n';
        const auto size=output.tellp();
        output.close();
        if(output && size>=0 && size<=std::streamoff(maxStoreBytes)) {
            fs::rename(temporary,path_,error);
            if(!error)return true;
        }
        fs::remove(temporary,error);
        return false;
    }

    Result commit(Snapshot&& next) {
        if(!readable_ || (!path_.empty() && !save(next)))return Result::ioError;
        next.revision=state_.revision+1;
        state_=std::move(next);
        revision_.store(state_.revision,std::memory_order_release);
        return Result::ok;
    }

    const std::filesystem::path path_;
    mutable std::mutex mutex_;
    Snapshot state_;
    std::atomic<uint64_t> revision_{0};
    bool readable_=true;
};
