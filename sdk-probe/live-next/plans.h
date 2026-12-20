#pragma once
#include "../drive-next/drive.h"

namespace mf { namespace plans {
constexpr std::size_t limit=64;
struct Plan {
    std::uint64_t level,months,cents,storageGiB;
    std::string currency;
};

inline bool currency(const std::string& code)
{
    return code.size()==3&&std::all_of(code.begin(),code.end(),[](char c){return c>='A'&&c<='Z';});
}

inline std::string encode(const std::vector<Plan>& rows)
{
    std::string frame="MEGA-PLANS\n";
    for(const auto& row:rows)
        frame+=std::to_string(row.level)+'|'+std::to_string(row.months)+'|'+std::to_string(row.cents)+'|'+
            std::to_string(row.storageGiB)+'|'+row.currency+'\n';
    return frame+"END\n";
}

inline bool decode(const std::string& frame,std::vector<Plan>& plans)
{
    const auto lines=drive::split(frame,'\n');
    if(lines.size()<3||lines.size()>limit+3||lines.front()!="MEGA-PLANS"||lines[lines.size()-2]!="END"||
       !lines.back().empty())return false;
    std::vector<Plan> result;
    for(std::size_t i=1;i+2<lines.size();++i){
        const auto fields=drive::split(lines[i],'|');
        Plan row{};
        if(fields.size()!=5||!drive::number(fields[0],1024,row.level)||!drive::number(fields[1],120,row.months)||
           !row.months||!drive::number(fields[2],0x7fffffffU,row.cents)||
           !drive::number(fields[3],0x7fffffffU,row.storageGiB)||!currency(fields[4]))return false;
        row.currency=fields[4];result.push_back(std::move(row));
    }
    plans.swap(result);return true;
}
}}
