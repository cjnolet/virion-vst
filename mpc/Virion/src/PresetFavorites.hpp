#pragma once

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <utility>

// Favorites belong to the preset library and are shared by the loaded plugin
// instances. Open, snapshot and toggle are control/worker-thread operations.
class VirionPresetFavorites {
public:
    static std::shared_ptr<VirionPresetFavorites> open(const std::filesystem::path& pluginFolder) {
        const auto path=storePath(pluginFolder);
        if(path.empty())return std::shared_ptr<VirionPresetFavorites>(new VirionPresetFavorites(path));

        static std::mutex registryMutex;
        static std::map<std::filesystem::path,std::weak_ptr<VirionPresetFavorites>> registry;
        const std::lock_guard<std::mutex> lock(registryMutex);
        for(auto it=registry.begin();it!=registry.end();) {
            if(it->second.expired())it=registry.erase(it);
            else ++it;
        }
        auto& entry=registry[path];
        if(auto shared=entry.lock())return shared;
        auto shared=std::shared_ptr<VirionPresetFavorites>(new VirionPresetFavorites(path));
        entry=shared;
        return shared;
    }

    uint64_t revision() const noexcept {return revision_.load(std::memory_order_acquire);}

    std::set<std::string> snapshot() const {
        const std::lock_guard<std::mutex> lock(mutex_);
        return keys_;
    }

    void toggle(std::string_view key) {
        if(key.empty() || key.size()>maxKeyBytes)return;
        const std::lock_guard<std::mutex> lock(mutex_);
        std::string identity(key);
        if(!keys_.erase(identity)) {
            if(keys_.size()>=maxKeys)return;
            keys_.insert(std::move(identity));
        }
        if(persistent_)save();
        revision_.fetch_add(1,std::memory_order_release);
    }

private:
    inline static constexpr std::string_view header="VirionPresetFavorites 1\n";
    inline static constexpr char hex[]="0123456789abcdef";
    inline static constexpr size_t maxKeyBytes=8192,maxKeys=16384,maxStoreBytes=16*1024*1024;

    explicit VirionPresetFavorites(std::filesystem::path path):path_(std::move(path)) {
        persistent_=!path_.empty() && load();
    }

    static std::filesystem::path storePath(const std::filesystem::path& pluginFolder) {
        namespace fs=std::filesystem;
        if(pluginFolder.empty())return {};
        std::error_code error;
        const auto absolute=fs::absolute(pluginFolder,error).lexically_normal();
        if(error || absolute.parent_path().filename()!="VST2 Plugins")return {};
        const auto drive=fs::canonical(absolute.parent_path().parent_path(),error);
        if(error || !fs::is_directory(drive/"VST2 Plugins",error))return {};
        return drive/"Virion"/"PresetFavorites-v1";
    }

    static bool missing(std::filesystem::file_status status,const std::error_code& error) {
        return status.type()==std::filesystem::file_type::not_found &&
               (!error || error==std::errc::no_such_file_or_directory);
    }

    static int unhex(char digit) {
        if(digit>='0' && digit<='9')return digit-'0';
        if(digit>='a' && digit<='f')return digit-'a'+10;
        return -1;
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
        if(error || size<header.size() || size>maxStoreBytes)return false;

        std::ifstream input(path_,std::ios::binary);
        std::string contents(static_cast<size_t>(size),'\0');
        input.read(contents.data(),std::streamsize(contents.size()));
        if(!input || input.peek()!=std::char_traits<char>::eof() || input.bad())return false;
        if(contents.compare(0,header.size(),header)!=0)return false;

        // Decode into a scratch set so a damaged file cannot partly load or
        // be replaced by the next edit. Hex preserves every path byte.
        std::set<std::string> loaded;
        for(size_t start=header.size();start<contents.size();) {
            const auto end=contents.find('\n',start);
            if(end==std::string::npos)return false;
            const auto bytes=end-start;
            if(!bytes || bytes%2 || bytes/2>maxKeyBytes || loaded.size()>=maxKeys)return false;
            std::string key;
            key.reserve(bytes/2);
            for(size_t offset=start;offset<end;offset+=2) {
                const int high=unhex(contents[offset]),low=unhex(contents[offset+1]);
                if(high<0 || low<0)return false;
                key.push_back(static_cast<char>((high<<4)|low));
            }
            if(!loaded.insert(std::move(key)).second)return false;
            start=end+1;
        }
        keys_.swap(loaded);
        return true;
    }

    void save() {
        namespace fs=std::filesystem;
        size_t bytes=header.size();
        for(const auto& key:keys_)bytes+=2*key.size()+1;
        if(bytes>maxStoreBytes)return;

        std::error_code error;
        const auto directory=path_.parent_path();
        if(!fs::is_directory(directory.parent_path()/"VST2 Plugins",error))return;
        const auto directoryStatus=fs::symlink_status(directory,error);
        if(missing(directoryStatus,error)) {
            error.clear();
            fs::create_directory(directory,error);
            if(error)return;
        } else if(error || !fs::is_directory(directoryStatus))return;

        const auto targetStatus=fs::symlink_status(path_,error);
        if(!missing(targetStatus,error) && (error || !fs::is_regular_file(targetStatus)))return;
        auto temporary=path_;
        temporary+=".tmp-"+std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
        const auto temporaryStatus=fs::symlink_status(temporary,error);
        if(!missing(temporaryStatus,error))return;

        std::ofstream output(temporary,std::ios::binary);
        if(!output)return;
        output<<header;
        for(const auto& key:keys_) {
            for(const unsigned char byte:key) {
                output.put(hex[byte>>4]);
                output.put(hex[byte&15]);
            }
            output.put('\n');
        }
        output.close();
        if(output) {
            fs::rename(temporary,path_,error);
            if(!error)return;
        }
        // The old store remains intact if writing or publishing fails.
        fs::remove(temporary,error);
    }

    const std::filesystem::path path_;
    mutable std::mutex mutex_;
    std::set<std::string> keys_;
    std::atomic<uint64_t> revision_{0};
    bool persistent_=false;
};
