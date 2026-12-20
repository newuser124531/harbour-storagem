#pragma once
#include <algorithm>
#include <string>

namespace mf { namespace accountAccess {
inline bool base64url(char c)
{
    return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||c=='-'||c=='_';
}
inline bool link(const std::string& value,bool recovery)
{
    const auto fragment=value.find("/#");
    if(fragment==std::string::npos||value.size()>1024)return false;
    const auto host=value.substr(0,fragment);
    if(host!="https://mega.nz"&&host!="https://mega.app")return false;
    const std::string action=recovery?"recover":"confirm";
    const auto start=fragment+2;
    return value.compare(start,action.size(),action)==0&&value.size()>=start+action.size()+8&&
        std::all_of(value.begin()+start+action.size(),value.end(),base64url);
}
inline bool recoveryKey(const std::string& value)
{
    return value.size()==22&&std::all_of(value.begin(),value.end(),base64url)&&
        std::string("AQgw").find(value.back())!=std::string::npos;
}
}}
