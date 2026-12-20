#pragma once
#include "cloud_actions.h"

namespace mf { namespace fileRequest {
inline bool alphabet(const std::string& value){
    return std::all_of(value.begin(),value.end(),[](char c){
        return (c>='0'&&c<='9')||(c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='-'||c=='_';
    });
}
inline bool handle(const std::string& value){return value.size()==11&&alphabet(value);}
inline bool uploadHandle(const std::string& value){
    return (value.size()==8||value.size()==11)&&alphabet(value);
}
struct Receipt {
    std::string page,upload;
    bool valid()const{return handle(page)&&uploadHandle(upload);}
    bool operator==(const Receipt& other)const{return page==other.page&&upload==other.upload;}
};
constexpr std::size_t limit=64;
constexpr std::uint64_t maxFileSize=8ULL*1024*1024*1024*1024;
constexpr std::uint64_t maxExpiry=253402300799ULL;
struct Settings {
    std::string title,description,name;
    std::uint64_t expiry=0,bytes=0;
    bool filesOnly=false;
    bool operator==(const Settings& other)const{
        return title==other.title&&description==other.description&&name==other.name&&
            expiry==other.expiry&&bytes==other.bytes&&filesOnly==other.filesOnly;
    }
};
inline bool field(const std::string& encoded,std::size_t limit,bool optional,std::string& value){
    if(!cloud::boundedText(encoded,limit,value)||(!optional&&value.empty()))return false;
    return std::none_of(value.begin(),value.end(),[](unsigned char c){return c<32&&c!='\n'&&c!='\t';});
}
inline std::string encode(const Receipt& receipt){
    return receipt.valid()?"FILE-REQUEST|"+receipt.page+"|"+receipt.upload+"\n":"FILE-REQUEST-REFUSED\n";
}
inline std::string encodeSettings(const Receipt& receipt,const Settings& settings){
    const auto text=[](const std::string& field){return field.empty()?std::string("-"):drive::hex(field);};
    return "REQUEST-SETTINGS|"+receipt.page+"|"+receipt.upload+"|"+text(settings.title)+"|"+
        text(settings.description)+"|"+text(settings.name)+"|"+std::to_string(settings.expiry)+"|"+
        std::to_string(settings.bytes)+"|"+(settings.filesOnly?"1":"0")+"\n";
}
inline bool decodeSettings(const std::vector<std::string>& fields,Settings& settings,bool optional)
{
    if(fields.size()!=9||!field(fields[3],180,optional,settings.title)||
       !field(fields[4],512,true,settings.description)||!field(fields[5],180,optional,settings.name)||
       !drive::number(fields[6],maxExpiry,settings.expiry)||!drive::number(fields[7],maxFileSize,settings.bytes)||
       (fields[8]!="0"&&fields[8]!="1"))return false;
    settings.filesOnly=fields[8]=="1";
    return true;
}
}}
