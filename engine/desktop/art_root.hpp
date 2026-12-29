#pragma once

#include <filesystem>
#include <vector>

namespace avatar {
// The native catalogue uses these author-defined directory names. The discovery
// step is deliberately limited to the app folder and one packaging level.
inline bool hasArtRoot(const std::filesystem::path& root){
    std::error_code ec;
    for(auto mode:{"Retrato","corpo_inteiro"}){
        std::filesystem::directory_iterator it(root/"assets"/mode/"corpos",ec),end;
        if(ec){ec.clear();continue;}
        for(;!ec&&it!=end;it.increment(ec)){
            auto ext=it->path().extension().u8string();
            for(auto& c:ext)if(c>=u8'A'&&c<=u8'Z')c+=u8'a'-u8'A';
            if(it->is_regular_file(ec)&&ext==u8".png")return true;
        }
    }
    return false;
}

inline std::filesystem::path discoverArtRoot(const std::filesystem::path& base){
    if(hasArtRoot(base))return base;
    std::error_code ec;
    std::vector<std::filesystem::path> matches;
    for(std::filesystem::directory_iterator it(base,ec),end;!ec&&it!=end;it.increment(ec)){
        if(it->is_directory(ec)&&!it->is_symlink(ec)&&hasArtRoot(it->path()))matches.push_back(it->path());
    }
    // Do not silently choose between two distinct artwork collections.
    if(!ec&&matches.size()==1)return matches.front();
    return {};
}
}
