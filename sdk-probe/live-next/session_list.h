#pragma once
#include "../drive-next/drive.h"

namespace mf { namespace sessions {
constexpr std::size_t limit=64;
struct Row {
    std::string id,agent,country;
    std::uint64_t used=0;
    bool current=false;
};
inline std::string encode(const std::vector<Row>& rows){
    std::string frame="SESSIONS\n";
    for(const auto& row:rows)
        frame+=row.id+"|"+drive::hex(row.agent)+"|"+(row.country.empty()?"-":drive::hex(row.country))+
            "|"+std::to_string(row.used)+"|"+(row.current?"1":"0")+"\n";
    return frame+"END\n";
}
inline bool decode(const std::string& data,std::vector<Row>& rows){
    const auto lines=drive::split(data,'\n');
    if(lines.size()<3||lines.size()>limit+3||lines.front()!="SESSIONS"||
       lines[lines.size()-2]!="END"||!lines.back().empty())return false;
    std::vector<Row> parsed;
    std::set<std::string> seen;
    bool current=false;
    for(std::size_t i=1;i+2<lines.size();++i){
        const auto values=drive::split(lines[i],'|');
        Row row;
        if(values.size()!=5||!drive::id(values[0])||!seen.insert(values[0]).second||
           !drive::unhex(values[1],row.agent)||row.agent.size()>256||
           (values[2]!="-"&&(!drive::unhex(values[2],row.country)||row.country.size()>8))||
           !drive::number(values[3],253402300799ULL,row.used)||
           (values[4]!="0"&&values[4]!="1")||(current&&values[4]=="1"))return false;
        row.id=values[0];
        row.current=values[4]=="1";
        current=current||row.current;
        parsed.push_back(std::move(row));
    }
    rows=std::move(parsed);
    return true;
}
}}
