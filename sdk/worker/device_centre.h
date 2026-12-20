#pragma once

#include "cloud_actions.h"

namespace mf { namespace devices {
struct Backup {
    std::string id, name, agent;
    std::uint64_t type=0, state=0, updated=0;
};
constexpr std::size_t limit=64;

inline std::string encode(const std::vector<Backup>& rows,bool more=false)
{
    std::string frame="DEVICE-BACKUPS\n";
    for (const auto& row:rows) {
        frame+=row.id+'|'+drive::hex(row.name)+'|'+(row.agent.empty()?"-":drive::hex(row.agent))+'|'+
            std::to_string(row.type)+'|'+std::to_string(row.state)+'|'+std::to_string(row.updated)+'\n';
    }
    return frame+(more?"MORE\nEND\n":"END\n");
}

inline bool decode(const std::string& frame,std::vector<Backup>& rows,bool* more=nullptr)
{
    const auto lines=drive::split(frame,'\n');
    if(lines.size()<3||lines.size()>limit+4||lines.front()!="DEVICE-BACKUPS"||
       lines[lines.size()-2]!="END"||!lines.back().empty())return false;
    const bool paged=lines.size()>3&&lines[lines.size()-3]=="MORE";
    const auto end=lines.size()-(paged?3:2);
    if(end-1>limit||(paged&&end-1!=limit))return false;
    std::vector<Backup> result;
    std::set<std::string> seen;
    for(std::size_t i=1;i<end;++i){
        const auto fields=drive::split(lines[i],'|');
        Backup row;
        if(fields.size()!=6||!drive::id(fields[0])||!seen.insert(fields[0]).second||
           !cloud::boundedText(fields[1],128,row.name)||row.name.empty()||
           !cloud::boundedText(fields[2],128,row.agent)||
           !drive::number(fields[3],5,row.type)||!drive::number(fields[4],8,row.state)||
           !drive::number(fields[5],253402300799ULL,row.updated))return false;
        row.id=fields[0];
        result.push_back(std::move(row));
    }
    rows.swap(result);
    if(more)*more=paged;
    return true;
}
}}
