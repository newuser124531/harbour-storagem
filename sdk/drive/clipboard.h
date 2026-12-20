#pragma once
#include "upload.h"
#include "views.h"
namespace mf { namespace clipboard {
enum class Collision { Stop, Skip, KeepBoth, Rename, Replace, Merge };

inline std::string alternateName(const std::string& name,bool directory,unsigned number)
{
    auto dot=directory?name.size():name.rfind('.');
    if(dot==0 || dot==std::string::npos)dot=name.size();
    const auto candidate=name.substr(0,dot)+" ("+std::to_string(number)+")"+name.substr(dot);
    return upload::name(candidate)?candidate:std::string();
}
// A single source page in the authenticated worker. No persistent clipboard
// and no clipboard-system access. The destination must be the displayed folder.
struct Pick {
    drive::Page page;
    std::vector<std::string> ids;
    manage::Action action = manage::Action::Copy;
    bool empty() const { return ids.empty(); }
    void clear(){page=drive::Page{};ids.clear();}
    bool select(const drive::Page& shown,const std::string& mode,const std::vector<std::string>& selected){
        if(views::virtualPage(shown)||selected.empty()||selected.size()>views::batchLimit||(mode!="MOVE"&&mode!="COPY"))return false;
        std::set<std::string> seen;
        for(const auto& id:selected)if(!views::selected(shown,id)||!seen.insert(id).second)return false;
        page=shown;
        ids=selected;
        action=mode=="COPY"?manage::Action::Copy:manage::Action::Move;
        return true;
    }
    bool prepare(const drive::Page& target,std::vector<manage::Command>& out)const{
        if(empty()||!drive::valid(page)||!drive::valid(target)||views::virtualPage(target)||
           target.id==page.id||std::find(ids.begin(),ids.end(),target.id)!=ids.end())return false;
        for(const auto& id:ids){
            manage::Command command;
            command.action=action;
            command.source=id;
            command.argument=target.id;
            out.push_back(std::move(command));
        }
        return true;
    }
};
}}
