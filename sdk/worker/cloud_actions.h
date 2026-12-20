#pragma once

#include "sharing.h"
#include <set>

namespace mf { namespace cloud {
struct Version {
    std::string id;
    std::uint64_t modified = 0;
    std::uint64_t bytes = 0;
};

constexpr std::size_t versionLimit = 100;

inline std::string encodeVersions(const std::vector<Version>& versions, bool more=false)
{
    std::string reply = "VERSIONS\n";
    for (const auto& v : versions)
        reply += v.id + "|" + std::to_string(v.modified) + "|" + std::to_string(v.bytes) + "\n";
    return reply + (more?"MORE\nEND\n":"END\n");
}

inline bool decodeVersions(const std::string& reply, std::vector<Version>& versions, bool* more=nullptr)
{
    const auto lines = drive::split(reply, '\n');
    if (lines.size() < 3 || lines.size() > versionLimit + 4 ||
        lines.front() != "VERSIONS" || lines[lines.size() - 2] != "END" ||
        !lines.back().empty()) return false;
    const bool paged=lines.size()>3 && lines[lines.size()-3]=="MORE";
    const auto count=lines.size()-(paged?4:3);
    if(count>versionLimit || (paged&&count!=versionLimit))return false;
    std::set<std::string> seen;
    std::vector<Version> rows;
    for (std::size_t i = 1; i <= count; ++i) {
        const auto fields = drive::split(lines[i], '|');
        Version version;
        if (fields.size() != 3 || !drive::id(fields[0]) || !seen.insert(fields[0]).second ||
            !drive::number(fields[1], 253402300799ULL, version.modified) ||
            !drive::number(fields[2], 0x7fffffffffffffffULL, version.bytes)) return false;
        version.id = fields[0];
        rows.push_back(version);
    }
    versions = std::move(rows);
    if(more)*more=paged;
    return true;
}

inline bool twoFactorPin(const std::string& value)
{
    return value.size()==6 && std::all_of(value.begin(),value.end(),[](char c){return c>='0'&&c<='9';});
}
inline bool twoFactorSeed(const std::string& value)
{
    return value.size()>=16 && value.size()<=64 &&
        std::all_of(value.begin(),value.end(),[](char c){return (c>='A'&&c<='Z')||(c>='2'&&c<='7');});
}

inline bool fingerprint(const std::string& value)
{
    return value.size()==40 && std::all_of(value.begin(),value.end(),[](char c){return drive::digit(c)>=0;});
}

inline bool activityKind(const std::string& kind){
    return kind=="CONTACTS"||kind=="REQUESTS"||kind=="SENT"||kind=="ALERTS";
}
inline bool activityAction(const std::string& kind,const std::string& action){
    if(kind=="CONTACTS")return action=="INVITE"||action=="REMOVE";
    if(kind=="REQUESTS")return action=="ACCEPT"||action=="DECLINE"||action=="IGNORE";
    if(kind=="SENT")return action=="WITHDRAW"||action=="REMIND";
    return kind=="ALERTS"&&action=="READ";
}

inline bool shareEmail(const std::string& email)
{
    if (email.size() < 3 || email.size() > 254) return false;
    const auto at = email.find('@');
    if (at == 0 || at >= email.size() - 1 || email.find('@', at + 1) != std::string::npos)
        return false;
    for (const unsigned char c : email)
        if (c <= ' ' || c >= 127 || c == '<' || c == '>') return false;
    return true;
}

inline bool fileLink(const std::string& link)
{
    return link.compare(0, 21, "https://mega.nz/file/") == 0 && sharing::publicLink(link);
}
inline bool folderLink(const std::string& link)
{
    return link.compare(0,23,"https://mega.nz/folder/")==0 && sharing::publicLink(link);
}

inline bool shareAccess(const std::string& access)
{
    return access == "READ" || access == "WRITE" || access == "FULL";
}

struct Member {
    std::string email;
    std::string access;
    bool pending;
};
constexpr std::size_t memberLimit = 64;

struct NodeInfo {
    std::string description,path,access;
    std::uint64_t label=0;
    bool linked=false;
};
inline bool boundedText(const std::string& encoded,std::size_t limit,std::string& text)
{
    if(encoded=="-"){text.clear();return true;}
    if(encoded.empty()||encoded.size()>2*limit||encoded.size()%2)return false;
    std::string value;
    value.reserve(encoded.size()/2);
    for(std::size_t i=0;i<encoded.size();i+=2){
        const auto high=drive::digit(encoded[i]),low=drive::digit(encoded[i+1]);
        if(high<0||low<0||(high==0&&low==0))return false;
        value.push_back(static_cast<char>(high*16+low));
    }
    text=std::move(value);
    return true;
}
inline std::string encodeNodeInfo(const NodeInfo& info)
{
    return "NODE-INFO\n"+std::to_string(info.label)+"|"+info.access+(info.linked?"|1|":"|0|")+
        (info.path.empty()?"-":drive::hex(info.path))+"|"+
        (info.description.empty()?"-":drive::hex(info.description))+"\nEND\n";
}
inline bool decodeNodeInfo(const std::string& reply,NodeInfo& info)
{
    const auto lines=drive::split(reply,'\n');
    if(lines.size()!=4||lines.front()!="NODE-INFO"||lines[2]!="END"||!lines.back().empty())return false;
    const auto fields=drive::split(lines[1],'|');
    if(fields.size()!=5||!drive::number(fields[0],7,info.label)||
       (fields[1]!="OWNER"&&fields[1]!="OUTGOING"&&!shareAccess(fields[1]))||
       (fields[2]!="0"&&fields[2]!="1")||!boundedText(fields[3],4096,info.path)||
       !boundedText(fields[4],3000,info.description))return false;
    info.access=fields[1];info.linked=fields[2]=="1";
    return true;
}

inline std::string encodeAccess(const std::vector<Member>& members, bool more=false)
{
    std::string reply = "FOLDER-ACCESS\n";
    for (const auto& member : members)
        reply += drive::hex(member.email) + "|" + member.access + (member.pending ? "|1\n" : "|0\n");
    return reply + (more?"MORE\nEND\n":"END\n");
}

inline bool decodeAccess(const std::string& reply, std::vector<Member>& members, bool* more=nullptr)
{
    const auto lines = drive::split(reply, '\n');
    if (lines.size()<3 || lines.size()>memberLimit+4 || lines.front()!="FOLDER-ACCESS" ||
        lines[lines.size()-2]!="END" || !lines.back().empty()) return false;
    std::vector<Member> result;
    const bool paged=lines.size()>3 && lines[lines.size()-3]=="MORE";
    const auto count=lines.size()-(paged?4:3);
    if(count>memberLimit || (paged&&count!=memberLimit))return false;
    std::set<std::string> seen;
    for (std::size_t i=1; i<=count; ++i) {
        const auto row = drive::split(lines[i], '|');
        std::string email;
        if (row.size()!=3 || !drive::unhex(row[0],email) || !shareEmail(email) ||
            !seen.insert(email).second || !shareAccess(row[1]) || (row[2]!="0" && row[2]!="1")) return false;
        result.push_back({email,row[1],row[2]=="1"});
    }
    members=std::move(result);
    if(more)*more=paged;
    return true;
}
}}
