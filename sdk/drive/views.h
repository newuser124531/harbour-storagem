#pragma once
#include "drive.h"
namespace mf { namespace views {
// Synthetic page IDs cannot collide with MEGA's 48-bit node handles.
inline const char* virtualId(){return "fffffffffffffffe";}
inline bool virtualPage(const drive::Page& p){return p.id==virtualId();}
struct Query {
    std::string kind,term,scope="ROOT",nodes="ALL",match="NAME";
    std::size_t offset=0;
    std::uint64_t category=0,since=0,minBytes=0,label=0;
};
inline bool incomingSearch(const std::string& scope){
    return scope=="INCOMING"||(scope.size()==22&&scope.compare(0,6,"SHARED")==0&&drive::id(scope.substr(6)));
}
inline bool search(const std::string& value,Query& query){
    const auto fields=drive::split(value,':');
    if(fields.size()!=1&&fields.size()!=8)return false;
    if(fields[0]!="-"&&(!drive::unhex(fields[0],query.term)||query.term.size()>128))return false;
    for(unsigned char c:query.term)if(c<32||c==127)return false;
    if(fields.size()==1)return !query.term.empty();
    query.scope=fields[1]; query.nodes=fields[2]; query.match=fields[7];
    if((query.scope!="ROOT"&&!drive::id(query.scope)&&!incomingSearch(query.scope))||
       (query.nodes!="ALL"&&query.nodes!="FILES"&&query.nodes!="FOLDERS")||
       (query.match!="NAME"&&query.match!="DESCRIPTION")||
       !drive::number(fields[3],13,query.category)||!drive::number(fields[4],253402300799ULL,query.since)||
       !drive::number(fields[5],0x7fffffffffffffffULL,query.minBytes)||
       !drive::number(fields[6],7,query.label))return false;
    if(query.nodes=="FOLDERS"&&(query.category||query.since||query.minBytes))return false;
    return !query.term.empty()||query.scope!="ROOT"||query.nodes!="ALL"||
        query.category||query.since||query.minBytes||query.label;
}
inline bool request(const std::string& line,Query& out){
    auto p=drive::split(line,' ');std::uint64_t offset=0;Query q;
    if(p.size()!=4||p[0]!="VIEW"||!drive::number(p[3],drive::maxCount-drive::pageSize-1,offset)||offset%drive::pageSize)return false;
    q.kind=p[1];q.offset=static_cast<std::size_t>(offset);
    if(q.kind=="SEARCH"){
        if(!search(p[2],q))return false;
    }else if(q.kind=="SHARED"||q.kind=="ALBUM"){
        if(!drive::id(p[2])||p[2]==virtualId())return false;
        q.term=p[2];
    }else if((q.kind!="FAVOURITES"&&q.kind!="RECENT"&&q.kind!="PHOTOS"&&q.kind!="VIDEOS"&&
              q.kind!="RUBBISH"&&q.kind!="INCOMING"&&q.kind!="OUTGOING"&&q.kind!="LINKS")||p[2]!="-")return false;
    out=std::move(q);return true;
}
inline bool selected(const drive::Page& page,const std::string& id){
    return drive::valid(page)&&drive::id(id)&&id!=virtualId()&&std::any_of(page.entries.begin(),page.entries.end(),[&](const drive::Entry& e){return e.id==id;});
}
constexpr std::size_t browseWindowPages=12;
constexpr std::size_t batchLimit=drive::pageSize;
inline bool mediaCollection(const std::string& kind){
    return kind=="PHOTOS"||kind=="VIDEOS"||kind=="ALBUM";
}
class Window {
    std::string scope_;
    std::vector<drive::Page> pages_;
    drive::Page retained_;
public:
    void clear(){scope_.clear();pages_.clear();retained_={};}
    void add(const std::string& scope,const drive::Page& page,const std::vector<std::string>* keep=nullptr){
        drive::Page kept;
        if(keep&&scope==scope_&&!pages_.empty()&&pages_.front().id==page.id){
            selection(pages_.back(),*keep,kept);
            const bool before=page.offset+drive::pageSize==pages_.front().offset;
            const bool after=pages_.back().offset+drive::pageSize==page.offset;
            if(before||after){
                retained_=std::move(kept);
                if(before)pages_.insert(pages_.begin(),page);else pages_.push_back(page);
                if(pages_.size()>browseWindowPages){
                    if(before)pages_.pop_back();else pages_.erase(pages_.begin());
                }
                return;
            }
        }
        if(scope_!=scope||pages_.empty()||pages_.size()>=browseWindowPages||
           pages_.back().id!=page.id||pages_.back().offset+drive::pageSize!=page.offset)clear();
        retained_=std::move(kept);
        scope_=scope;
        pages_.push_back(page);
    }
    const drive::Page& pageFor(const drive::Page& current,const std::string& id)const{
        if(!drive::valid(current)||selected(current,id))return current;
        for(auto it=pages_.rbegin();it!=pages_.rend();++it)if(it->id==current.id&&selected(*it,id))return *it;
        if(retained_.id==current.id&&selected(retained_,id))return retained_;
        return current;
    }
    bool selection(const drive::Page& current,const std::vector<std::string>& ids,drive::Page& out)const{
        if(ids.empty()||ids.size()>batchLimit||!drive::valid(current))return false;
        auto page=current;
        page.offset=0;page.total=ids.size();page.entries.clear();
        for(const auto& id:ids){
            const auto& original=pageFor(current,id);
            const auto it=std::find_if(original.entries.begin(),original.entries.end(),
                [&](const drive::Entry& row){return row.id==id;});
            if(it==original.entries.end())return false;
            page.entries.push_back(*it);
        }
        if(!drive::valid(page))return false;
        out=std::move(page);
        return true;
    }
};
inline bool scrollRequest(const std::string& line,std::vector<std::string>& keep,std::string& page)
{
    const auto split=line.find(' ',7);
    if(line.compare(0,7,"SCROLL ")!=0||split==std::string::npos)return false;
    const auto ids=line.substr(7,split-7);
    if(ids!="-"){
        keep=drive::split(ids,',');
        if(keep.empty()||keep.size()>batchLimit)return false;
        std::set<std::string> seen;
        for(const auto& id:keep)if(!drive::id(id)||id==virtualId()||!seen.insert(id).second)return false;
    }
    page=line.substr(split+1);
    return page.compare(0,7,"BROWSE ")==0||page.compare(0,5,"VIEW ")==0;
}
inline bool batchItems(const std::vector<std::string>& fields,std::size_t start,std::vector<std::string>& ids){
    if(fields.size()<=start||fields.size()-start>batchLimit)return false;
    std::set<std::string> seen;
    for(std::size_t i=start;i<fields.size();++i)
        if(!drive::id(fields[i])||fields[i]==virtualId()||!seen.insert(fields[i]).second)return false;
    ids.assign(fields.begin()+start,fields.end());
    return true;
}
inline bool batch(const std::string& line,std::vector<std::string>& ids){
    const auto fields=drive::split(line,' ');
    return fields[0]=="TRASHMANY"&&batchItems(fields,1,ids);
}
inline bool order(const std::string& s){return s=="NAME"||s=="DESC"||s=="SIZE"||s=="NEWEST";}
inline bool browse(const std::string& line,std::string& folder,std::size_t& offset,std::string& sort){
    auto p=drive::split(line,' ');if(p.size()!=4||p[0]!="BROWSE"||!order(p[3])||!drive::request("LIST "+p[1]+" "+p[2],folder,offset)||folder==virtualId())return false;
    sort=p[3];return true;
}
}}
