#pragma once
#include "../drive/drive.h"

namespace mf { namespace sharing {
constexpr const char* thumbnailFile = "thumbnail-payload";
constexpr std::uint64_t thumbnailLimit = 512 * 1024;

inline bool publicLink(const std::string& link)
{
    const auto file = std::string("https://mega.nz/file/");
    const auto folder = std::string("https://mega.nz/folder/");
    const auto prefix = link.compare(0, file.size(), file) == 0 ? file : folder;
    if (link.size() <= prefix.size() || link.size() > 256 ||
        link.compare(0, prefix.size(), prefix) != 0) return false;

    const auto separator = link.find('#', prefix.size());
    if (separator != prefix.size() + 8) return false;
    const auto keySize = prefix == file ? 43u : 22u;
    if (link.size() != separator + 1 + keySize) return false;
    for (auto i = prefix.size(); i < link.size(); ++i) {
        if (i == separator) continue;
        const auto c = link[i];
        if (!((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') ||
              (c >= '0' && c <= '9') || c == '_' || c == '-')) return false;
    }
    return true;
}
inline bool albumLink(const std::string& link)
{
    const std::string prefix="https://mega.nz/collection/";
    return link.compare(0,prefix.size(),prefix)==0 &&
        publicLink("https://mega.nz/folder/"+link.substr(prefix.size()));
}
inline bool protectedLink(const std::string& link)
{
    const std::string prefix="https://mega.nz/#P!";
    if(link.compare(0,prefix.size(),prefix)!=0||link.size()<prefix.size()+80||link.size()>256)return false;
    for(auto i=prefix.size();i<link.size();++i){
        const auto c=link[i];
        if(!((c>='A'&&c<='Z')||(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'))return false;
    }
    return true;
}
inline std::string canonicalPublicLink(const std::string& input)
{
    if(publicLink(input))return input;
    const auto legacyFile=std::string("https://mega.nz/#!"),legacyFolder=std::string("https://mega.nz/#F!");
    const bool folder=input.compare(0,legacyFolder.size(),legacyFolder)==0;
    const auto& prefix=folder?legacyFolder:legacyFile;
    if(input.compare(0,prefix.size(),prefix)!=0||input.size()<=prefix.size()+8||input[prefix.size()+8]!='!')
        return {};
    const auto result=(folder?"https://mega.nz/folder/":"https://mega.nz/file/")+
        input.substr(prefix.size(),8)+"#"+input.substr(prefix.size()+9);
    return publicLink(result)?result:std::string{};
}

inline std::string incomingPublicLink(const std::string& input)
{
    if(input.size()>256)return {};
    auto link=input;
    if(link.compare(0,7,"mega://")==0){
        link.erase(0,7);
        if(link.compare(0,8,"mega.nz/")==0)link.erase(0,8);
        if(link.compare(0,9,"mega.app/")==0)link.erase(0,9);
        link="https://mega.nz/"+link;
    }
    for (const std::string prefix : {"https://www.mega.nz/", "https://mega.co.nz/", "https://mega.app/"}) {
        if (link.compare(0, prefix.size(), prefix) == 0) {
            link.replace(0, prefix.size(), "https://mega.nz/");
            break;
        }
    }
    if(protectedLink(link))return link;
    const auto canonical=canonicalPublicLink(link);
    if(!canonical.empty())return canonical;
    for(const std::string prefix:{"https://mega.nz/file/","https://mega.nz/folder/"}){
        if(link.size()!=prefix.size()+8||link.compare(0,prefix.size(),prefix))continue;
        const auto key=std::string(prefix.find("/file/")==std::string::npos?22:43,'A');
        if(publicLink(link+"#"+key))return link;
    }
    return {};
}
}}
