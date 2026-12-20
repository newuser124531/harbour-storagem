#include "mega_drive.h"
#include "mega_metadata.h"
#include <cstring>
namespace mf { namespace drive {
namespace {
bool readName(const char* value,std::string& out) {
    if(!value)return false;
    const std::size_t n=strnlen(value,maxName+1);
    if(!n||n>maxName)return false;
    out.assign(value,n);return name(out);
}
}
bool MegaDrive::requestFetch(mega::MegaRequestListener& listener) {
    if(api_.isLoggedIn()<=0)return false;
    api_.fetchNodes(&listener);return true;
}
bool MegaDrive::list(const std::string& folder,std::size_t offset,Page& out) {return listOrdered(folder,offset,mega::MegaApi::ORDER_DEFAULT_ASC,out);}
bool MegaDrive::listOrdered(const std::string& folder,std::size_t offset,int order,Page& out) {
    if(api_.isLoggedIn()<=0||!api_.isFilesystemAvailable()||offset>maxCount||offset%pageSize)return false;
    std::unique_ptr<mega::MegaNode> root(api_.getRootNode());if(!root)return false;
    const auto rootId=root->getHandle();std::uint64_t requested=rootId;
    if(folder!="ROOT"&&!id(folder,&requested))return false;
    std::unique_ptr<mega::MegaNode> node(api_.getNodeByHandle(requested));
    if(!node||(requested!=rootId&&node->getType()!=mega::MegaNode::TYPE_FOLDER))return false;
    // Do not enumerate incoming shares, trash or other roots through an arbitrary handle.
    auto ancestor=requested;std::set<std::uint64_t> seen;
    for(unsigned depth=0;ancestor!=rootId;++depth){
        if(depth>=256||ancestor==mega::INVALID_HANDLE||!seen.insert(ancestor).second)return false;
        std::unique_ptr<mega::MegaNode> n(api_.getNodeByHandle(ancestor));if(!n)return false;ancestor=n->getParentHandle();
    }
    Page p;p.id=handle(requested);p.parent=requested==rootId?"-":handle(node->getParentHandle());
    if(!readName(requested==rootId?"Cloud drive":node->getName(),p.name))return false;
    const int count=api_.getNumChildren(node.get());if(count<0||static_cast<std::size_t>(count)>maxCount)return false;
    std::unique_ptr<mega::MegaNodeList> children(api_.getChildren(node.get(),order));
    if(!children||children->size()<0||static_cast<std::size_t>(children->size())>maxCount)return false;
    p.total=static_cast<std::size_t>(children->size());p.offset=offset;if(offset>p.total)return false;
    for(std::size_t i=offset;i<std::min(p.total,offset+pageSize);++i){
        auto* child=children->get(static_cast<int>(i));if(!child||child->getParentHandle()!=requested)return false;
        const int type=child->getType();if(type!=mega::MegaNode::TYPE_FILE&&type!=mega::MegaNode::TYPE_FOLDER)return false;
        std::string title;if(!readName(child->getName(),title))return false;
        const bool directory=type==mega::MegaNode::TYPE_FOLDER;const auto size=directory?0:child->getSize();if(size<0)return false;
        p.entries.emplace_back(handle(child->getHandle()),title,directory,static_cast<std::uint64_t>(size));
        enrich(api_,child,p.entries.back());
    }
    if(!valid(p)||api_.isLoggedIn()<=0||!api_.isFilesystemAvailable())return false;
    out=std::move(p);return true;
}
} }
