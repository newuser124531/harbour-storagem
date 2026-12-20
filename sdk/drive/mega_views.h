#pragma once
#include "views.h"
#include "mega_metadata.h"
#include <megaapi.h>
#include <memory>
#include <map>
#include <cstring>
namespace mf { namespace views {
inline int sdkOrder(const std::string& sort){
    if(sort=="DESC")return mega::MegaApi::ORDER_DEFAULT_DESC;
    if(sort=="SIZE")return mega::MegaApi::ORDER_SIZE_DESC;
    if(sort=="NEWEST")return mega::MegaApi::ORDER_MODIFICATION_DESC;
    return mega::MegaApi::ORDER_DEFAULT_ASC;
}
inline bool matches(mega::MegaNode* node,const drive::Entry& entry){
    return node&&node->getName()&&entry.name==node->getName()&&
        (entry.directory?node->getType()==mega::MegaNode::TYPE_FOLDER:node->getType()==mega::MegaNode::TYPE_FILE&&node->getSize()>=0&&std::uint64_t(node->getSize())==entry.size);
}
// Scoped to the owner's cloud root or the immediate rubbish root.
inline bool inCloud(mega::MegaApi& api,mega::MegaHandle handle,mega::MegaHandle root){
    std::set<mega::MegaHandle> seen;
    for(unsigned depth=0;handle!=root;++depth){
        if(depth>=256||handle==mega::INVALID_HANDLE||!seen.insert(handle).second)return false;
        std::unique_ptr<mega::MegaNode> parent(api.getNodeByHandle(handle));
        if(!parent||parent->getType()!=mega::MegaNode::TYPE_FOLDER)return false;
        handle=parent->getParentHandle();
    }return true;
}
inline bool readableShare(mega::MegaApi& api, mega::MegaHandle handle)
{
    const std::unique_ptr<mega::MegaNode> node(api.getNodeByHandle(handle));
    if (!node || api.getAccess(node.get()) < mega::MegaShare::ACCESS_READ ||
        api.getAccess(node.get()) >= mega::MegaShare::ACCESS_OWNER) return false;
    std::set<mega::MegaHandle> seen;
    for (unsigned depth = 0; depth < 256 && handle != mega::INVALID_HANDLE; ++depth) {
        if (!seen.insert(handle).second) break;
        const std::unique_ptr<mega::MegaNode> ancestor(api.getNodeByHandle(handle));
        if (!ancestor) break;
        if (ancestor->isInShare()) return true;
        handle = ancestor->getParentHandle();
    }
    return false;
}

inline bool listIncoming(mega::MegaApi& api, const Query& query, drive::Page& out)
{
    drive::Page page;
    page.id = virtualId();
    page.parent = "-";
    page.offset = query.offset;
    std::unique_ptr<mega::MegaNodeList> nodes;
    std::map<mega::MegaHandle,std::string> owners;
    mega::MegaHandle parent = mega::INVALID_HANDLE;
    if (query.kind == "INCOMING") {
        page.name = "Shared with me";
        nodes.reset(api.getInShares(mega::MegaApi::ORDER_DEFAULT_ASC));
        const std::unique_ptr<mega::MegaShareList> shares(api.getInSharesList());
        if (shares && shares->size()>0 && std::size_t(shares->size())<=drive::maxCount) {
            for (int i=0;i<shares->size();++i) {
                auto* share=shares->get(i);
                if (share && share->getUser() && strnlen(share->getUser(),255)<=254)
                    owners.emplace(share->getNodeHandle(),share->getUser());
            }
        }
    } else {
        std::uint64_t id = 0;
        if (!drive::id(query.term,&id) || !readableShare(api,id)) return false;
        const std::unique_ptr<mega::MegaNode> folder(api.getNodeByHandle(id));
        if (!folder || folder->getType() != mega::MegaNode::TYPE_FOLDER || !folder->getName()) return false;
        parent = folder->getHandle();
        page.name = folder->getName();
        const auto access=api.getAccess(folder.get());
        page.access=access==mega::MegaShare::ACCESS_FULL?"FULL":
            access==mega::MegaShare::ACCESS_READWRITE?"WRITE":"READ";
        nodes.reset(api.getChildren(folder.get(), mega::MegaApi::ORDER_DEFAULT_ASC));
    }
    if (!nodes || nodes->size() < 0 || std::size_t(nodes->size()) > drive::maxCount) return false;
    page.total = std::size_t(nodes->size());
    for (auto i = query.offset; i < std::min(page.total, query.offset + drive::pageSize); ++i) {
        auto* node = nodes->get(int(i));
        if (!node || !node->getName() || node->getHandle() > 0xffffffffffffULL ||
            !readableShare(api, node->getHandle()) ||
            (parent != mega::INVALID_HANDLE && node->getParentHandle() != parent)) return false;
        const bool directory = node->getType() == mega::MegaNode::TYPE_FOLDER;
        if (!directory && (node->getType() != mega::MegaNode::TYPE_FILE || node->getSize() < 0)) return false;
        page.entries.emplace_back(drive::handle(node->getHandle()), node->getName(), directory,
                                  directory ? 0 : std::uint64_t(node->getSize()));
        if (query.kind=="INCOMING" && directory) {
            auto& row=page.entries.back();
            const auto owner=owners.find(node->getHandle());
            if (owner!=owners.end()) row.shareOwner=owner->second;
            const auto access=api.getAccess(node);
            row.shareAccess=access==mega::MegaShare::ACCESS_FULL?"FULL":
                access==mega::MegaShare::ACCESS_READWRITE?"WRITE":"READ";
        }
    }
    if (!drive::valid(page) || api.isLoggedIn() <= 0) return false;
    out = std::move(page);
    return true;
}

inline bool listSharing(mega::MegaApi& api, const Query& query, drive::Page& out)
{
    const std::unique_ptr<mega::MegaNode> root(api.getRootNode());
    if (!root) return false;
    const bool links = query.kind == "LINKS";
    std::vector<mega::MegaHandle> handles;
    std::set<mega::MegaHandle> seen;
    const auto add = [&](mega::MegaHandle id) {
        if (id == root->getHandle() || id > 0xffffffffffffULL || !seen.insert(id).second) return;
        const std::unique_ptr<mega::MegaNode> node(api.getNodeByHandle(id));
        if (!node || !inCloud(api,node->getParentHandle(),root->getHandle())) return;
        if (links ? node->isExported() : node->getType() == mega::MegaNode::TYPE_FOLDER)
            handles.push_back(id);
    };
    if (links) {
        const std::unique_ptr<mega::MegaNodeList> nodes(api.getPublicLinks(mega::MegaApi::ORDER_DEFAULT_ASC));
        if (!nodes || nodes->size() < 0 || std::size_t(nodes->size()) > drive::maxCount) return false;
        for (int i=0; i<nodes->size(); ++i) if (auto* node=nodes->get(i)) add(node->getHandle());
    } else {
        const std::unique_ptr<mega::MegaShareList> shares(api.getOutShares(mega::MegaApi::ORDER_DEFAULT_ASC));
        if (!shares || shares->size() < 0 || std::size_t(shares->size()) > drive::maxCount) return false;
        for (int i=0; i<shares->size(); ++i)
            if (auto* share=shares->get(i)) if (share->getUser()) add(share->getNodeHandle());
    }

    drive::Page page;
    page.id=virtualId();
    page.name=links?"Public links":"Shared by me";
    page.parent="-";
    page.offset=query.offset;
    page.total=handles.size();
    if (page.offset>page.total) return false;
    for (auto i=page.offset; i<std::min(page.total,page.offset+drive::pageSize); ++i) {
        const std::unique_ptr<mega::MegaNode> node(api.getNodeByHandle(handles[i]));
        if (!node || !node->getName() || !inCloud(api,node->getParentHandle(),root->getHandle())) return false;
        const bool folder=node->getType()==mega::MegaNode::TYPE_FOLDER;
        if (!folder && (node->getType()!=mega::MegaNode::TYPE_FILE || node->getSize()<0)) return false;
        if ((links && !node->isExported()) || (!links && !folder)) return false;
        page.entries.emplace_back(drive::handle(handles[i]),node->getName(),folder,folder?0:std::uint64_t(node->getSize()));
        drive::enrich(api,node.get(),page.entries.back());
    }
    if (!drive::valid(page) || api.isLoggedIn()<=0 || !api.isFilesystemAvailable()) return false;
    out=std::move(page);
    return true;
}

inline bool filteredSearch(mega::MegaApi& api,mega::MegaSearchFilter* filter,int order,const Query& query,
                           std::vector<std::unique_ptr<mega::MegaNode>>& hits)
{
    constexpr std::size_t chunkSize=128, scanLimit=8192;
    std::size_t matches=0;
    for(std::size_t offset=0;offset<scanLimit;offset+=chunkSize){
        const std::unique_ptr<mega::MegaSearchPage> pagination(mega::MegaSearchPage::createInstance(offset,chunkSize));
        if(!pagination)return false;
        const std::unique_ptr<mega::MegaNodeList> nodes(api.search(filter,order,nullptr,pagination.get()));
        if(!nodes||nodes->size()<0||std::size_t(nodes->size())>chunkSize)return false;
        for(int i=0;i<nodes->size();++i){
            auto* node=nodes->get(i);
            if(!node)return false;
            if(query.label&&node->getLabel()!=int(query.label))continue;
            if(query.minBytes&&(node->getType()!=mega::MegaNode::TYPE_FILE||node->getSize()<0||
               std::uint64_t(node->getSize())<query.minBytes))continue;
            if(matches++<query.offset)continue;
            std::unique_ptr<mega::MegaNode> copy(node->copy());
            if(!copy)return false;
            hits.push_back(std::move(copy));
            if(hits.size()>drive::pageSize)return true;
        }
        if(std::size_t(nodes->size())<chunkSize)return matches>=query.offset;
    }
    return false;
}

inline bool list(mega::MegaApi& api,const Query& q,drive::Page& out){
    if(api.isLoggedIn()<=0||!api.isFilesystemAvailable()||q.offset>drive::maxCount-drive::pageSize-1)return false;
    if(q.kind=="INCOMING"||q.kind=="SHARED")return listIncoming(api,q,out);
    if(q.kind=="OUTGOING"||q.kind=="LINKS")return listSharing(api,q,out);
    const bool rubbish=q.kind=="RUBBISH", incoming=q.kind=="SEARCH"&&incomingSearch(q.scope);
    std::unique_ptr<mega::MegaNode> root(rubbish?api.getRubbishNode():api.getRootNode());if(!root)return false;
    auto scope=root->getHandle();
    if(q.kind=="SEARCH"&&q.scope!="ROOT"&&q.scope!="INCOMING"){
        std::uint64_t handle=0;
        if(!drive::id(incoming?q.scope.substr(6):q.scope,&handle)||
           !(incoming?readableShare(api,handle):inCloud(api,handle,scope)))return false;
        const std::unique_ptr<mega::MegaNode> folder(api.getNodeByHandle(handle));
        if(!folder||folder->getType()!=mega::MegaNode::TYPE_FOLDER)return false;
        scope=handle;
    }
    drive::Page page;page.id=virtualId();page.parent="-";page.offset=q.offset;
    std::unique_ptr<mega::MegaNodeList> nodes;
    std::vector<std::unique_ptr<mega::MegaNode>> filtered;
    std::size_t start=0,count=0;
    if(rubbish){
        page.name="Rubbish Bin";
        const int total=api.getNumChildren(root.get());if(total<0||std::size_t(total)>drive::maxCount)return false;
        nodes.reset(api.getChildren(root.get(),mega::MegaApi::ORDER_DEFAULT_ASC));
        if(!nodes||nodes->size()<0||std::size_t(nodes->size())>drive::maxCount)return false;
        page.total=std::size_t(nodes->size());if(q.offset>page.total)return false;start=q.offset;count=std::min(drive::pageSize,page.total-start);
    }else{
        std::unique_ptr<mega::MegaSearchFilter> filter(mega::MegaSearchFilter::createInstance());
        std::unique_ptr<mega::MegaSearchPage> pagination(mega::MegaSearchPage::createInstance(q.offset,drive::pageSize+1));
        if(!filter||!pagination)return false;
        if(q.scope=="INCOMING")filter->byLocation(mega::MegaApi::SEARCH_TARGET_INSHARE);
        else filter->byLocationHandle(scope);
        int order=mega::MegaApi::ORDER_DEFAULT_ASC;
        if(q.kind=="SEARCH"){
            page.name="Search";
            if(!q.term.empty()){
                const std::string expression="*"+q.term+"*";
                if(q.match=="DESCRIPTION")filter->byDescription(q.term.c_str());
                else filter->byName(expression.c_str());
            }
            if(q.nodes!="ALL")filter->byNodeType(q.nodes=="FILES"?mega::MegaNode::TYPE_FILE:mega::MegaNode::TYPE_FOLDER);
            if(q.category)filter->byCategory(int(q.category));
            if(q.since)filter->byModificationTime(std::int64_t(q.since),0);
        }
        else if(q.kind=="FAVOURITES"){page.name="Favourites";filter->byFavourite(mega::MegaSearchFilter::BOOL_FILTER_ONLY_TRUE);}
        else if(q.kind=="RECENT"){page.name="Recent files";filter->byNodeType(mega::MegaNode::TYPE_FILE);order=mega::MegaApi::ORDER_MODIFICATION_DESC;}
        else if(q.kind=="PHOTOS"){page.name="Photos";filter->byCategory(mega::MegaApi::FILE_TYPE_PHOTO);order=mega::MegaApi::ORDER_MODIFICATION_DESC;}
        else if(q.kind=="VIDEOS"){page.name="Videos";filter->byCategory(mega::MegaApi::FILE_TYPE_VIDEO);order=mega::MegaApi::ORDER_MODIFICATION_DESC;}
        else return false;
        std::size_t found=0;
        if(q.label||q.minBytes){
            if(!filteredSearch(api,filter.get(),order,q,filtered))return false;
            found=filtered.size();
        }else{
            nodes.reset(api.search(filter.get(),order,nullptr,pagination.get()));
            if(!nodes||nodes->size()<0||std::size_t(nodes->size())>drive::pageSize+1)return false;
            found=std::size_t(nodes->size());
        }
        page.total=q.offset+found;count=std::min(drive::pageSize,found);
    }
    for(std::size_t i=start;i<start+count;++i){
        auto* n=nodes?nodes->get(int(i)):filtered[i].get();if(!n||n->getHandle()==scope||n->getHandle()>0xffffffffffffULL)return false;
        const auto type=n->getType();if(type!=mega::MegaNode::TYPE_FILE&&type!=mega::MegaNode::TYPE_FOLDER)return false;
        if(rubbish?n->getParentHandle()!=scope:
           incoming?(!readableShare(api,n->getHandle())||
                     (q.scope!="INCOMING"&&!inCloud(api,n->getParentHandle(),scope))):
           !inCloud(api,n->getParentHandle(),scope))return false;
        const char* name=n->getName();if(!name)return false;
        const auto length=strnlen(name,drive::maxName+1);if(!length||length>drive::maxName)return false;
        const bool folder=type==mega::MegaNode::TYPE_FOLDER;const auto size=folder?0:n->getSize();if(size<0)return false;
        page.entries.emplace_back(drive::handle(n->getHandle()),std::string(name,length),folder,std::uint64_t(size));
        drive::enrich(api,n,page.entries.back());
    }
    if(!drive::valid(page)||api.isLoggedIn()<=0||!api.isFilesystemAvailable())return false;
    out=std::move(page);return true;
}
}}
