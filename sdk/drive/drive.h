#pragma once
// Bounded read-only directory protocol shared by the native worker and UI.
// Names are opaque bytes on the wire (hex); never command delimiters or markup.
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <limits>
#include <set>
#include <string>
#include <vector>
#include <utility>

namespace mf { namespace drive {
constexpr std::size_t pageSize=24, maxName=1024, maxCount=1000000, maxFrame=70000;
struct Entry {
    std::string id, name, shareOwner, shareAccess;
    bool directory=false;
    std::uint64_t size=0,modified=0,folders=0,files=0;
    bool favourite=false,metadata=false,linked=false;
    Entry()=default;
    Entry(std::string handle,std::string title,bool folder,std::uint64_t bytes):
        id(std::move(handle)),name(std::move(title)),directory(folder),size(bytes){}
};
struct Page { std::string id, parent, name; std::size_t offset=0,total=0; std::vector<Entry> entries; std::string access; };
inline std::string handle(std::uint64_t h) {
    char s[17]; std::snprintf(s,sizeof(s),"%016llx",static_cast<unsigned long long>(h)); return s;
}
inline int digit(char c) { if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; return -1; }
inline bool id(const std::string& s, std::uint64_t* h=nullptr) {
    if(s.size()!=16||s=="ffffffffffffffff")return false;
    std::uint64_t n=0; for(char c:s){int d=digit(c);if(d<0)return false;n=(n<<4)|static_cast<unsigned>(d);}
    if(h)*h=n;
    return true;
}
inline bool number(const std::string& s,std::uint64_t limit,std::uint64_t& result) {
    if(s.empty()||s.size()>20||(s.size()>1&&s[0]=='0'))return false;
    std::uint64_t n=0;for(char c:s){if(c<'0'||c>'9')return false;auto d=static_cast<unsigned>(c-'0');if(d>limit||n>(limit-d)/10)return false;n=n*10+d;}result=n;return true;
}
inline std::vector<std::string> split(const std::string& s,char sep) {
    std::vector<std::string> out; std::size_t start=0;
    for(;;){auto end=s.find(sep,start);out.push_back(s.substr(start,end==std::string::npos?end:end-start));if(end==std::string::npos)break;start=end+1;}return out;
}
inline bool name(const std::string& s) {return !s.empty()&&s.size()<=maxName&&s.find('\0')==std::string::npos;}
inline std::string hex(const std::string& s) {
    const char digits[]="0123456789abcdef"; std::string out;out.reserve(s.size()*2);for(unsigned char c:s){out+=digits[c>>4];out+=digits[c&15];}return out;
}
inline bool unhex(const std::string& s,std::string& out) {
    if(s.empty()||s.size()>2*maxName||s.size()%2)return false;
    std::string v;v.reserve(s.size()/2);for(std::size_t i=0;i<s.size();i+=2){int a=digit(s[i]),b=digit(s[i+1]);if(a<0||b<0)return false;v+=static_cast<char>((a<<4)|b);}if(!name(v))return false;out=std::move(v);return true;
}
inline bool request(const std::string& line,std::string& folder,std::size_t& offset) {
    const auto p=split(line,' ');std::uint64_t n=0;
    if(p.size()!=3||p[0]!="LIST"||(p[1]!="ROOT"&&!id(p[1]))||!number(p[2],maxCount,n)||n%pageSize)return false;
    folder=p[1];offset=static_cast<std::size_t>(n);return true;
}
inline bool valid(const Page& p) {
    if(!p.access.empty()&&(p.id!="fffffffffffffffe"||
       (p.access!="READ"&&p.access!="WRITE"&&p.access!="FULL")))return false;
    if(!id(p.id)||(p.parent!="-"&&(!id(p.parent)||p.parent==p.id))||!name(p.name)||p.total>maxCount||p.offset>p.total||(p.total&&p.offset==p.total)||p.offset%pageSize||p.entries.size()!=std::min(pageSize,p.total-p.offset))return false;
    std::set<std::string> seen;
    for(const auto& e:p.entries)if(!id(e.id)||e.id==p.id||e.id==p.parent||!seen.insert(e.id).second||!name(e.name)||(e.directory&&e.size!=0)||
       (!e.shareOwner.empty()&&(!name(e.shareOwner)||e.shareOwner.size()>254||e.shareAccess.empty()))||
       (!e.shareAccess.empty()&&(p.id!="fffffffffffffffe"||!e.directory||e.metadata||
          (e.shareAccess!="READ"&&e.shareAccess!="WRITE"&&e.shareAccess!="FULL")))||(e.metadata&&(e.folders>maxCount||e.files>maxCount||(!e.directory&&(e.folders||e.files))||e.modified>253402300799ULL)))return false;
    return true;
}
inline std::string encode(const Page& p) {
    if(!valid(p))return "DRIVE-ERROR\n";
    std::string out="DRIVE|"+p.id+"|"+p.parent+"|"+std::to_string(p.offset)+"|"+std::to_string(p.total)+"|"+hex(p.name);
    if(!p.access.empty())out+="|"+p.access;
    out+='\n';
    for(const auto& e:p.entries){
        out+=(e.directory?"D|":"F|")+e.id+"|"+std::to_string(e.size)+"|"+hex(e.name);
        if(!e.shareAccess.empty())out+="|"+(e.shareOwner.empty()?"-":hex(e.shareOwner))+"|"+e.shareAccess;
        else if(e.metadata)out+="|"+std::to_string(e.modified)+"|"+std::to_string(e.folders)+"|"+std::to_string(e.files)+"|"+(e.favourite?"1":"0")+(e.linked?"|1":"");
        out+='\n';
    }
    out+="END\n";return out.size()<=maxFrame?out:"DRIVE-ERROR\n";
}
inline bool decode(const std::string& data,Page& page) {
    if(data.size()>maxFrame)return false;
    const auto lines=split(data,'\n');if(lines.size()<3||lines.size()>pageSize+3||lines[lines.size()-2]!="END"||!lines.back().empty())return false;
    const auto header=split(lines[0],'|');Page p;std::uint64_t offset=0,total=0;
    if((header.size()!=6&&header.size()!=7)||header[0]!="DRIVE"||!number(header[3],maxCount,offset)||!number(header[4],maxCount,total)||!unhex(header[5],p.name))return false;
    if(header.size()==7){if(header[6].empty())return false;p.access=header[6];}
    p.id=header[1];p.parent=header[2];p.offset=static_cast<std::size_t>(offset);p.total=static_cast<std::size_t>(total);
    for(std::size_t i=1;i+2<lines.size();++i){auto f=split(lines[i],'|');Entry e{};if((f.size()!=4&&f.size()!=6&&f.size()!=8&&f.size()!=9)||(f[0]!="D"&&f[0]!="F")||!number(f[2],std::numeric_limits<std::uint64_t>::max(),e.size)||!unhex(f[3],e.name))return false;e.directory=f[0]=="D";e.id=f[1];
        if(f.size()==6){if(f[5].empty()||(f[4]!="-"&&!unhex(f[4],e.shareOwner)))return false;e.shareAccess=f[5];}
        if(f.size()>=8){
            if(!number(f[4],253402300799ULL,e.modified)||!number(f[5],maxCount,e.folders)||
               !number(f[6],maxCount,e.files)||(f[7]!="0"&&f[7]!="1")||(f.size()==9&&f[8]!="1"))return false;
            e.metadata=true;e.favourite=f[7]=="1";e.linked=f.size()==9;
        }
        p.entries.push_back(std::move(e));
    }
    if(!valid(p))return false;
    page=std::move(p);return true;
}
class Backend {
public:
    virtual ~Backend()=default;
    virtual bool list(const std::string& folder,std::size_t offset,Page& out)=0;
};
} }
