// Included within Live; shares the authenticated API and bounded callback ownership.
    mf::download::Result manageNode(const mf::drive::Page& page,const mf::manage::Command& command,bool browsedDestination=false,
                                    mf::clipboard::Collision collision=mf::clipboard::Collision::Stop,bool* skipped=nullptr,
                                    const std::string& choice={}){
        using mf::download::Result;using mf::manage::Action;
        if(folders_.size()>=256)return Result::Refused;
        if(!browsedDestination&&!mf::manage::allowed(page,command))return Result::Refused;
        if(browsedDestination&&(!mf::drive::valid(page)||!mf::views::selected(page,command.source)||
            (command.action!=Action::Move&&command.action!=Action::Copy)||!mf::drive::id(command.argument)||
            command.argument==page.id||command.argument==command.source||command.argument==mf::views::virtualId()))return Result::Refused;
        try{
            const auto* selected=mf::manage::entry(page,command.source);
            std::uint64_t handle=0;if(!selected||!mf::drive::id(selected->id,&handle))return Result::Refused;
            std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
            if(!mf::views::matches(node.get(),*selected))return Result::Refused;
            const bool fromMedia=command.action==Action::Trash&&mf::views::virtualPage(page);
            if(fromMedia&&selected->directory)return Result::Refused;
            const auto parent=destination(fromMedia?mf::drive::handle(node->getParentHandle()):page.id);
            if(!parent||node->getParentHandle()!=parent->getHandle())return Result::Refused;
            if(command.action==Action::Trash){
                const std::unique_ptr<mega::MegaNode> rubbish(api_->getRubbishNode());
                if(!rubbish)return Result::Refused;
                // Owned nodes are moved by handle. A same-named item in Rubbish can coexist.
                folders_.push_back(std::make_unique<FolderRequest>());
                api_->moveNode(node.get(),rubbish.get(),folders_.back().get());
                int code=mf::unknown;
                mega::MegaHandle returned=mega::INVALID_HANDLE;
                bool overridden=true;
                if(!folders_.back()->wait(code,returned,overridden)){poisoned_=true;return Result::Fatal;}
                if(code!=mf::ok)return Result::Refused;
                return returned==handle&&confirmNode(handle,rubbish->getHandle(),selected->name,
                    selected->directory,selected->size)?Result::Complete:Result::Fatal;
            }
            const bool rename=command.action==Action::Rename,copy=command.action==Action::Copy;
            std::string name=rename?command.argument:collision==mf::clipboard::Collision::Rename?choice:selected->name;
            if(collision==mf::clipboard::Collision::Rename&&!mf::upload::name(name))return Result::Refused;
            std::unique_ptr<mega::MegaNode> target;
            if(rename)target=destination(page.id);
            else {
                target=destination(command.argument);
                if(target&&!browsedDestination){
                    if(command.argument==page.parent){if(parent->getParentHandle()!=target->getHandle())return Result::Refused;}
                    else {const auto* shown=mf::manage::entry(page,command.argument);
                        if(!shown||target->getParentHandle()!=parent->getHandle()||!target->getName()||shown->name!=target->getName())return Result::Refused;}
                }
            }
            if(!target||target->getHandle()==handle)return Result::Refused;
            if((copy||command.action==Action::Move)&&selected->directory&&mf::views::inCloud(*api_,target->getHandle(),handle))return Result::Refused;
            if(collision==mf::clipboard::Collision::Replace||collision==mf::clipboard::Collision::Merge){
                std::unique_ptr<mega::MegaNode> previous(api_->getChildNode(target.get(),name.c_str()));
                if(!previous||previous->getParentHandle()!=target->getHandle()||
                   mf::drive::handle(previous->getHandle())!=choice)return Result::Refused;
                if(collision==mf::clipboard::Collision::Merge){
                    if(!selected->directory||previous->getType()!=mega::MegaNode::TYPE_FOLDER)return Result::Refused;
                    unsigned changed=0,visited=0;
                    return mergeClipboardFolder(*node,*previous,copy,0,changed,visited);
                }
                if(selected->directory||previous->getType()!=mega::MegaNode::TYPE_FILE||previous->getSize()<0)
                    return Result::Refused;
                const auto backup=unusedClipboardName(target.get(),name,false);
                if(backup.empty())return Result::Refused;
                const auto saved=mutateClipboardNode(*previous,*target,backup,true,false);
                if(saved!=Result::Complete)return saved;
                // Never delete the displaced version. If the second operation
                // fails, both originals are still recoverable by their names.
                if(!noCollision(target.get(),name))return Result::Fatal;
                return mutateClipboardNode(*node,*target,name,false,copy)==Result::Complete?Result::Complete:Result::Fatal;
            }
            if(!noCollision(target.get(),name)) {
                if(collision==mf::clipboard::Collision::Skip && skipped) {
                    *skipped=true;
                    return Result::Complete;
                }
                if(collision!=mf::clipboard::Collision::KeepBoth)return Result::Refused;
                name=unusedClipboardName(target.get(),name,selected->directory);
                if(name.empty())return Result::Refused;
            }
            return mutateClipboardNode(*node,*target,name,rename,copy);
        }catch(...){poisoned_=true;return Result::Fatal;}
    }

    std::string unusedClipboardName(mega::MegaNode* target,const std::string& name,bool directory)
    {
        for(unsigned suffix=2;suffix<=99;++suffix){
            const auto candidate=mf::clipboard::alternateName(name,directory,suffix);
            if(candidate.empty()||noCollision(target,candidate))return candidate;
        }
        return {};
    }

    mf::download::Result mutateClipboardNode(mega::MegaNode& item,mega::MegaNode& target,const std::string& name,bool rename,bool copy)
    {
        using mf::download::Result;
        if(folders_.size()>=256)return Result::Refused;
        const auto handle=item.getHandle();
        const bool directory=item.getType()==mega::MegaNode::TYPE_FOLDER;
        const auto bytes=directory?0:std::uint64_t(item.getSize());
        folders_.push_back(std::make_unique<FolderRequest>());
        if(rename)api_->renameNode(&item,name.c_str(),folders_.back().get());
        else if(copy)api_->copyNode(&item,&target,name.c_str(),folders_.back().get());
        else api_->moveNode(&item,&target,name.c_str(),folders_.back().get());
        int code=mf::unknown;mega::MegaHandle returned=mega::INVALID_HANDLE;bool overridden=true;
        if(!folders_.back()->wait(code,returned,overridden)){poisoned_=true;return Result::Fatal;}
        if(code==mega::MegaError::API_EEXIST)return Result::Refused;
        if(code!=mf::ok||(!copy&&returned!=handle)||(!rename&&overridden)||(copy&&returned==handle))return Result::Fatal;
        return confirmNode(copy?returned:handle,target.getHandle(),name,directory,bytes)?Result::Complete:Result::Fatal;
    }

    mf::download::Result mergeClipboardFolder(mega::MegaNode& source,mega::MegaNode& target,bool copy,unsigned depth,
                                              unsigned& changed,unsigned& visited)
    {
        using mf::download::Result;
        const auto aborted=[&]{return changed?Result::Fatal:Result::Refused;};
        if(depth>=12||changed>=128||!destination(mf::drive::handle(target.getHandle())))return aborted();
        const std::unique_ptr<mega::MegaNodeList> children(api_->getChildren(&source));
        if(!children||children->size()<0||children->size()>128)return aborted();
        for(int i=0;i<children->size();++i){
            auto* shown=children->get(i);
            if(!shown||!shown->getName()||!mf::upload::name(shown->getName())||++visited>128)return aborted();
            const bool directory=shown->getType()==mega::MegaNode::TYPE_FOLDER;
            if(!directory&&(shown->getType()!=mega::MegaNode::TYPE_FILE||shown->getSize()<0))return aborted();
            const std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(shown->getHandle()));
            std::string name=shown->getName();
            const mf::drive::Entry expected(mf::drive::handle(shown->getHandle()),name,directory,
                                             directory?0:std::uint64_t(shown->getSize()));
            if(!mf::views::matches(node.get(),expected)||node->getParentHandle()!=source.getHandle())return aborted();
            const std::unique_ptr<mega::MegaNode> existing(api_->getChildNode(&target,name.c_str()));
            if(existing&&directory&&existing->getType()==mega::MegaNode::TYPE_FOLDER){
                const auto result=mergeClipboardFolder(*node,*existing,copy,depth+1,changed,visited);
                if(result!=Result::Complete)return result;
                continue;
            }
            if(existing)name=unusedClipboardName(&target,name,directory);
            if(name.empty())return aborted();
            const auto result=mutateClipboardNode(*node,target,name,false,copy);
            if(result!=Result::Complete)return result==Result::Fatal?result:aborted();
            ++changed;
        }
        return Result::Complete;
    }
    mf::download::Result trashSyncedFile(const std::string& folder, const std::string& id,
                                       const std::string& name, std::uint64_t bytes, std::string* resultId)
    {
        using mf::download::Result;
        auto parent = destination(folder);
        std::uint64_t handle = 0;
        if (!parent || folders_.size() >= 256 || !mf::drive::id(id,&handle)) return Result::Refused;
        const std::unique_ptr<mega::MegaNode> file(api_->getNodeByHandle(handle));
        const mf::drive::Entry expected(id,name,false,bytes);
        const std::unique_ptr<mega::MegaNode> rubbish(api_->getRubbishNode());
        if (!rubbish || !mf::views::matches(file.get(),expected) ||
            file->getParentHandle() != parent->getHandle() || !noCollision(rubbish.get(),name))
            return Result::Refused;
        folders_.push_back(std::make_unique<FolderRequest>());
        api_->moveNode(file.get(),rubbish.get(),name.c_str(),folders_.back().get());
        int code = mf::unknown;
        mega::MegaHandle returned = mega::INVALID_HANDLE;
        bool overridden = true;
        if (!folders_.back()->wait(code,returned,overridden)) { poisoned_ = true; return Result::Fatal; }
        if (code != mf::ok) return Result::Refused;
        if (overridden || returned != handle || !confirmNode(handle,rubbish->getHandle(),name,false,bytes))
            return Result::Fatal;
        *resultId = id;
        return Result::Complete;
    }

    mf::download::Result pasteNode(const mf::drive::Page& source,const mf::manage::Command& command,
                                  mf::clipboard::Collision collision,bool& skipped,const std::string& choice){
        return manageNode(source,command,true,collision,&skipped,choice);
    }
    mf::download::Result downloadView(const mf::drive::Page& page,const std::string& id,std::uint64_t bytes,bool shared = false){
        using mf::download::Result;
        if(!loggedIn()||!mf::views::virtualPage(page)||!mf::views::selected(page,id))return Result::Refused;
        const auto* shown=mf::manage::entry(page,id);std::uint64_t handle=0;
        if(!shown||shown->directory||shown->size!=bytes||!mf::drive::id(id,&handle))return Result::Refused;
        std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
        if(!mf::views::matches(node.get(),*shown))return Result::Refused;
        const auto parent=mf::drive::handle(node->getParentHandle());
        return download(parent,id,bytes,shown->name,shared);
    }
    bool browse(const std::string& folder,std::size_t offset,const std::string& order,mf::drive::Page& page){
        if(!loggedIn()||!mf::views::order(order))return false;
        mf::drive::MegaDrive drive(*api_);return drive.listOrdered(folder,offset,mf::views::sdkOrder(order),page);
    }
    bool view(const mf::views::Query& query,mf::drive::Page& page){
        return loggedIn()&&(query.kind=="ALBUM"?viewAlbum(query,page):mf::views::list(*api_,query,page));
    }
    bool locate(const mf::drive::Page& page,const std::string& id,mf::drive::Page& out){
        if(!loggedIn()||!mf::views::virtualPage(page)||!mf::views::selected(page,id))return false;
        const auto* selected=mf::manage::entry(page,id);std::uint64_t handle=0;
        if(!selected||!mf::drive::id(id,&handle))return false;
        std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
        if(!mf::views::matches(node.get(),*selected))return false;
        const auto parentId=mf::drive::handle(node->getParentHandle());
        auto parent=destination(parentId);if(!parent)return false;
        if(selected->directory)return list(id,0,out);
        const int count=api_->getNumChildren(parent.get());if(count<0||std::size_t(count)>mf::drive::maxCount)return false;
        std::unique_ptr<mega::MegaNodeList> siblings(api_->getChildren(parent.get(),mega::MegaApi::ORDER_DEFAULT_ASC));
        if(!siblings||siblings->size()<0||std::size_t(siblings->size())>mf::drive::maxCount)return false;
        for(int i=0;i<siblings->size();++i){auto* item=siblings->get(i);if(item&&item->getHandle()==handle){
            const auto offset=(std::size_t(i)/mf::drive::pageSize)*mf::drive::pageSize;
            return list(parentId,offset,out)&&mf::views::selected(out,id);
        }}
        return false;
    }
    mf::download::Result favourite(const mf::drive::Page& page,const std::string& id,bool value){
        using mf::download::Result;
        if(!loggedIn()||!mf::views::selected(page,id))return Result::Refused;
        const auto* selected=mf::manage::entry(page,id);std::uint64_t handle=0;
        if(!selected||!mf::drive::id(id,&handle))return Result::Refused;
        std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
        if(!mf::views::matches(node.get(),*selected))return Result::Refused;
        const auto parentId=mf::drive::handle(node->getParentHandle());
        if((!mf::views::virtualPage(page)&&parentId!=page.id)||!destination(parentId))return Result::Refused;
        if(node->isFavourite()==value)return Result::Complete;
        auto result=call([&](mf::Request* listener){api_->setNodeFavourite(node.get(),value,listener);});
        if(!mf::session::success(result))return Result::Fatal;
        const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        do{
            if(!loggedIn())return Result::Fatal;
            std::unique_ptr<mega::MegaNode> updated(api_->getNodeByHandle(handle));
            if(updated&&updated->getParentHandle()==node->getParentHandle()&&updated->isFavourite()==value)return Result::Complete;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }while(std::chrono::steady_clock::now()<until);
        return Result::Fatal;
    }
    mf::download::Result restore(const mf::drive::Page& page,const std::string& id,bool toRoot){
        using mf::download::Result;
        if(!loggedIn()||!mf::views::virtualPage(page)||!mf::views::selected(page,id)||folders_.size()>=256)return Result::Refused;
        try{
            const auto* selected=mf::manage::entry(page,id);std::uint64_t handle=0;
            if(!selected||!mf::drive::id(id,&handle))return Result::Refused;
            std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle)),rubbish(api_->getRubbishNode()),root(api_->getRootNode());
            if(!rubbish||!root||!mf::views::matches(node.get(),*selected)||node->getParentHandle()!=rubbish->getHandle())return Result::Refused;
            auto target=destination(mf::drive::handle(toRoot?root->getHandle():node->getRestoreHandle()));
            if(!target||!noCollision(target.get(),selected->name))return Result::Refused;
            folders_.push_back(std::make_unique<FolderRequest>());
            api_->moveNode(node.get(),target.get(),selected->name.c_str(),folders_.back().get());
            int code=mf::unknown;mega::MegaHandle returned=mega::INVALID_HANDLE;bool overridden=true;
            if(!folders_.back()->wait(code,returned,overridden)){poisoned_=true;return Result::Fatal;}
            if(code==mega::MegaError::API_EEXIST)return Result::Refused;
            if(code!=mf::ok||returned!=handle||overridden)return Result::Fatal;
            return confirmNode(handle,target->getHandle(),selected->name,selected->directory,selected->size)?Result::Complete:Result::Fatal;
        }catch(...){poisoned_=true;return Result::Fatal;}
    }
    mf::download::Result purgeRubbish(const mf::drive::Page& page,const std::string& id)
    {
        using mf::download::Result;
        if(!loggedIn()||!mf::views::virtualPage(page)||!mf::views::selected(page,id))return Result::Refused;
        const auto* shown=mf::manage::entry(page,id);
        std::uint64_t handle=0;
        if(!shown||!mf::drive::id(id,&handle))return Result::Refused;
        const std::unique_ptr<mega::MegaNode> rubbish(api_->getRubbishNode()),node(api_->getNodeByHandle(handle));
        if(!rubbish||!mf::views::matches(node.get(),*shown)||node->getParentHandle()!=rubbish->getHandle())
            return Result::Refused;
        const auto reply=call([&](mf::Request* listener){api_->remove(node.get(),listener);});
        if(!reply.completed)return Result::Fatal;
        if(reply.code!=mf::ok)return Result::Refused;
        return confirmRubbishChange(rubbish->getHandle(),handle);
    }

    mf::download::Result emptyRubbish(const mf::drive::Page& page)
    {
        using mf::download::Result;
        if(!loggedIn()||!mf::views::virtualPage(page)||!mf::drive::valid(page))return Result::Refused;
        const std::unique_ptr<mega::MegaNode> rubbish(api_->getRubbishNode());
        if(!rubbish)return Result::Refused;
        const auto reply=call([&](mf::Request* listener){api_->cleanRubbishBin(listener);});
        if(!reply.completed)return Result::Fatal;
        if(reply.code!=mf::ok&&reply.code!=mega::MegaError::API_ENOENT)return Result::Refused;
        return confirmRubbishChange(rubbish->getHandle(),mega::INVALID_HANDLE);
    }

private:
    mf::download::Result confirmRubbishChange(mega::MegaHandle rubbish,mega::MegaHandle removed)
    {
        using mf::download::Result;
        const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        do {
            if(!loggedIn()||!api_->isFilesystemAvailable())return Result::Fatal;
            if(removed==mega::INVALID_HANDLE){
                const std::unique_ptr<mega::MegaNode> bin(api_->getRubbishNode());
                if(bin&&bin->getHandle()==rubbish&&api_->getNumChildren(bin.get())==0)return Result::Complete;
            }else{
                const std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(removed));
                if(!node)return Result::Complete;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }while(std::chrono::steady_clock::now()<until);
        return Result::Fatal;
    }

public:
