#pragma once
#include "../drive-next/upload.h"
#include <set>

namespace mf { namespace transferBatch {
constexpr std::size_t limit=3;
struct Item {
    std::string folder,id,name,stage,source,stamp;
    std::uint64_t bytes=0;
    bool resume=false;
};

inline bool decode(const std::string& line,std::vector<Item>& items,bool& upload){
    const auto parts=drive::split(line,' ');
    if(parts.size()<3||parts.size()>limit+1)return false;
    const auto& verb=parts.front();
    const bool resume=verb=="BATCH-RESUME-GET"||verb=="BATCH-RESUME-PUT";
    upload=verb=="BATCH-PUT"||verb=="BATCH-RESUME-PUT";
    if(!resume&&!upload&&verb!="BATCH-GET")return false;
    std::set<std::string> paths,names;
    std::string directory;
    std::uint64_t total=0;
    std::vector<Item> parsed;
    for(std::size_t i=1;i<parts.size();++i){
        const auto fields=drive::split(parts[i],'|');
        Item item;
        item.resume=resume;
        if(fields.size()!=(upload?6u:5u)||!drive::id(fields[0]))return false;
        if(upload){
            if(!drive::unhex(fields[1],item.name)||!drive::unhex(fields[3],item.source)||
               !download::absolutePath(item.source)||!mf::upload::name(item.source.substr(item.source.rfind('/')+1))||
               !mf::upload::validStamp(fields[5]))return false;
            item.stamp=fields[5];
        }else if(!drive::id(fields[1])||!drive::unhex(fields[3],item.name))return false;
        if(!drive::number(fields[2],download::maxSavedBytes,item.bytes)||(resume&&!item.bytes)||!mf::upload::name(item.name)||
           !drive::unhex(fields[4],item.stage)||
           !download::stagePath(item.stage,upload?mf::upload::stagePrefix:resume?download::resumePrefix:download::savedPrefix)||
           !paths.insert(item.stage).second||!names.insert(upload?fields[0]+":"+item.name:item.name).second||
           item.bytes>download::maxSavedBytes-total)return false;
        total+=item.bytes;
        const auto parent=item.stage.substr(0,item.stage.rfind('/'));
        if(i==1)directory=parent;
        if(directory!=parent)return false;
        item.folder=fields[0];
        if(!upload)item.id=fields[1];
        parsed.push_back(std::move(item));
    }
    items.swap(parsed);
    return true;
}
}}
