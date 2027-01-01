#pragma once
#include "drive.h"
#include <megaapi.h>
namespace mf { namespace drive {
inline void enrich(mega::MegaApi& api,mega::MegaNode* node,Entry& entry){
    if(!node)return;
    const auto modified=node->getModificationTime();
    if(modified>0&&std::uint64_t(modified)<=253402300799ULL)entry.modified=std::uint64_t(modified);
    if(entry.directory){
        const int dirs=api.getNumChildFolders(node),files=api.getNumChildFiles(node);
        if(dirs<0||files<0||std::size_t(dirs)>maxCount||std::size_t(files)>maxCount)return;
        entry.folders=std::uint64_t(dirs);entry.files=std::uint64_t(files);
    }
    entry.favourite=node->isFavourite();entry.linked=node->isExported();entry.metadata=true;
}
}}
