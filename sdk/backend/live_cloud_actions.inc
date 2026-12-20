    bool fileVersions(const mf::drive::Page& page, const std::string& id, std::size_t offset,
                      std::vector<mf::cloud::Version>& out, bool& more)
    {
        auto node = selectedCloudNode(page, id);
        if (!node || node->getType() != mega::MegaNode::TYPE_FILE) return false;
        const std::unique_ptr<mega::MegaNodeList> versions(api_->getVersions(node.get()));
        if (!versions) return false;
        std::size_t position=0;
        for (int i = 0; i < versions->size(); ++i) {
            auto* version = versions->get(i);
            if (!version || version->getHandle() == node->getHandle()) continue;
            if (version->getType() != mega::MegaNode::TYPE_FILE ||
                version->getHandle() > 0xffffffffffffULL || version->getSize() < 0) return false;
            if (position++ < offset) continue;
            if (out.size() == mf::cloud::versionLimit) { more=true; break; }
            const auto modified = version->getModificationTime();
            mf::cloud::Version row;
            row.id = mf::drive::handle(version->getHandle());
            row.bytes = std::uint64_t(version->getSize());
            row.modified = modified > 0 && modified <= 253402300799LL ? std::uint64_t(modified) : 0;
            out.push_back(row);
        }
        return true;
    }

    bool nodeInfo(const mf::drive::Page& page,const std::string& id,bool shared,mf::cloud::NodeInfo& out)
    {
        std::unique_ptr<mega::MegaNode> node;
        if(shared&&loggedIn()){
            std::uint64_t handle=0;
            const auto* shown=mf::manage::entry(page,id);
            if(!shown||!mf::drive::id(id,&handle)||!mf::views::readableShare(*api_,handle))return false;
            node.reset(api_->getNodeByHandle(handle));
            if(!mf::views::matches(node.get(),*shown))return false;
        }else node=selectedCloudNode(page,id);
        if(!node)return false;
        const auto label=node->getLabel();
        if(label>=0&&label<=7)out.label=std::uint64_t(label);
        const auto level=api_->getAccess(node.get());
        out.access=shared?(level==mega::MegaShare::ACCESS_READ?"READ":
            level==mega::MegaShare::ACCESS_READWRITE?"WRITE":"FULL"):(node->isOutShare()?"OUTGOING":"OWNER");
        out.linked=!shared&&node->isExported();
        const std::unique_ptr<char[]> path(api_->getNodePath(node.get()));
        if(path&&strnlen(path.get(),4097)<=4096)out.path=path.get();
        const auto* description=node->getDescription();
        if(description&&strnlen(description,3001)<=3000)out.description=description;
        return true;
    }

    mf::download::Result setNodeInfo(const mf::drive::Page& page,const std::string& id,
                                    std::uint64_t label,const std::string& description)
    {
        using mf::download::Result;
        const auto node=selectedCloudNode(page,id);
        if(!node||label>7||description.size()>3000||description.find('\0')!=std::string::npos)
            return Result::Refused;
        if(node->getLabel()!=int(label)){
            const auto changed=cloudResult(call([&](mf::Request* r){
                if(label)api_->setNodeLabel(node.get(),int(label),r);
                else api_->resetNodeLabel(node.get(),r);
            }));
            if(changed!=Result::Complete)return changed;
        }
        const auto* previous=node->getDescription();
        if(description==(previous?previous:""))return Result::Complete;
        return cloudResult(call([&](mf::Request* r){
            api_->setNodeDescription(node.get(),description.empty()?nullptr:description.c_str(),r);
        }));
    }

    mf::download::Result changeFileVersion(const mf::drive::Page& page, const std::string& id,
                                           const std::string& version, bool remove)
    {
        using mf::download::Result;
        auto node = selectedCloudNode(page, id);
        std::uint64_t handle = 0;
        if (!node || node->getType() != mega::MegaNode::TYPE_FILE ||
            !mf::drive::id(version, &handle) || node->getHandle() == handle) return Result::Refused;
        const std::unique_ptr<mega::MegaNodeList> versions(api_->getVersions(node.get()));
        if (!versions) return Result::Refused;
        for (int i = 0; i < versions->size(); ++i) {
            auto* candidate = versions->get(i);
            if (!candidate || candidate->getHandle() != handle || candidate->getType() != mega::MegaNode::TYPE_FILE)
                continue;
            return cloudResult(call([&](mf::Request* listener) {
                if (remove) api_->removeVersion(candidate, listener);
                else api_->restoreVersion(candidate, listener);
            }));
        }
        return Result::Refused;
    }

    mf::download::Result downloadFileVersion(const mf::drive::Page& page,const std::string& id,
                                             const std::string& version,std::uint64_t bytes,const std::string& stage={},bool resume=false)
    {
        using mf::download::Result;
        const auto node=selectedCloudNode(page,id);
        std::uint64_t handle=0;
        if(!node||node->getType()!=mega::MegaNode::TYPE_FILE||!mf::drive::id(version,&handle)||
           handle==node->getHandle())return Result::Refused;
        const std::unique_ptr<mega::MegaNodeList> versions(api_->getVersions(node.get()));
        if(!versions)return Result::Refused;
        for(int i=0;i<versions->size();++i){
            auto* candidate=versions->get(i);
            if(candidate&&candidate->getHandle()==handle&&candidate->getType()==mega::MegaNode::TYPE_FILE&&
               candidate->getSize()>=0&&std::uint64_t(candidate->getSize())==bytes)
                return resume?downloadWithCheckpoint(candidate,bytes,stage):
                    stage.empty()?downloadNode(candidate,bytes):downloadToStage(candidate,bytes,stage);
        }
        return Result::Refused;
    }

    mf::download::Result inviteToFolder(const mf::drive::Page& page, const std::string& id,
                                       const std::string& email, const std::string& access)
    {
        using mf::download::Result;
        auto node = selectedCloudNode(page, id);
        if (!node || node->getType() != mega::MegaNode::TYPE_FOLDER ||
            !mf::cloud::shareEmail(email) || !mf::cloud::shareAccess(access)) return Result::Refused;
        const auto prepared = cloudResult(call([&](mf::Request* r) { api_->openShareDialog(node.get(), r); }));
        if (prepared != Result::Complete) return prepared;
        return cloudResult(call([&](mf::Request* r) { api_->share(node.get(), email.c_str(), shareLevel(access), r); }));
    }

    bool folderAccess(const mf::drive::Page& page, const std::string& id, std::size_t offset,
                      std::vector<mf::cloud::Member>& out, bool& more)
    {
        const auto node=selectedCloudNode(page,id);
        if (!node || node->getType()!=mega::MegaNode::TYPE_FOLDER) return false;
        const std::unique_ptr<mega::MegaShareList> shares(api_->getOutShares(node.get()));
        if (!shares || shares->size()<0) return false;
        std::set<std::string> seen;
        std::size_t position=0;
        for (int i=0; i<shares->size(); ++i) {
            auto* share=shares->get(i);
            if (!share || !share->getUser() || share->getNodeHandle()!=node->getHandle()) continue;
            const std::string email=share->getUser();
            if (!mf::cloud::shareEmail(email) || !seen.insert(email).second) continue;
            const auto level=share->getAccess();
            if (level<mega::MegaShare::ACCESS_READ || level>mega::MegaShare::ACCESS_FULL) continue;
            if (position++ < offset) continue;
            if (out.size() == mf::cloud::memberLimit) { more=true; break; }
            const std::string role=level==mega::MegaShare::ACCESS_READ?"READ":
                level==mega::MegaShare::ACCESS_READWRITE?"WRITE":"FULL";
            out.push_back({email,role,share->isPending()});
        }
        return true;
    }

    mf::download::Result setFolderAccess(const mf::drive::Page& page, const std::string& id,
                                        const std::string& email, const std::string& access)
    {
        using mf::download::Result;
        if (!mf::cloud::shareEmail(email) || (access!="REMOVE" && !mf::cloud::shareAccess(access))) return Result::Refused;
        const auto node=selectedCloudNode(page,id);
        if (!node || node->getType()!=mega::MegaNode::TYPE_FOLDER) return Result::Refused;
        const std::unique_ptr<mega::MegaShareList> shares(api_->getOutShares(node.get()));
        if (!shares) return Result::Refused;
        for (int i=0;i<shares->size();++i) {
            auto* share=shares->get(i);
            if (share && share->getUser() && share->getNodeHandle()==node->getHandle() &&
                email==share->getUser() && share->getAccess()>=mega::MegaShare::ACCESS_READ &&
                share->getAccess()<=mega::MegaShare::ACCESS_FULL)
                return cloudResult(call([&](mf::Request* r){api_->share(node.get(),email.c_str(),shareLevel(access),r);}));
        }
        return Result::Refused;
    }

    mf::download::Result importPublicFile(const std::string& folder, const std::string& link)
    {
        using mf::download::Result;
        if(mf::cloud::folderLink(link))return importPublicFolder(folder,link);
        auto parent = destination(folder);
        if (!parent || !mf::cloud::fileLink(link) || folders_.size() >= 14) return Result::Refused;

        folders_.push_back(std::make_unique<FolderRequest>(true));
        auto* preview = folders_.back().get();
        api_->getPublicNode(link.c_str(), preview);
        int code = mf::unknown;
        mega::MegaHandle handle = mega::INVALID_HANDLE;
        bool overridden = true;
        if (!preview->wait(code, handle, overridden)) { poisoned_ = true; return Result::Fatal; }
        const auto publicFile = preview->takePublicNode();
        if (code != mf::ok || !publicFile || !publicFile->getName() || publicFile->getSize() < 0)
            return Result::Refused;
        const std::string name(publicFile->getName());
        if (!mf::upload::name(name) || !noCollision(parent.get(), name)) return Result::Refused;

        folders_.push_back(std::make_unique<FolderRequest>());
        api_->importFileLink(link.c_str(), parent.get(), folders_.back().get());
        if (!folders_.back()->wait(code, handle, overridden)) { poisoned_ = true; return Result::Fatal; }
        if (code != mf::ok) return Result::Refused;
        return !overridden && confirmNode(handle, parent->getHandle(), name, false,
                                         std::uint64_t(publicFile->getSize())) ? Result::Complete : Result::Fatal;
    }

    mf::download::Result importProtectedLink(const std::string& folder,const std::string& link,const char* password)
    {
        using mf::download::Result;
        if(!destination(folder))return Result::Refused;
        const auto opened=openProtectedLink(link,password);
        return opened.empty()?Result::Refused:importPublicFile(folder,opened);
    }

    bool previewPublicLink(const std::string& link,const char* password,mf::drive::Page& page)
    {
        publicPreviewClient_.reset();
        publicPreviewUrl_.clear();
        const auto url=password?openProtectedLink(link,password):mf::sharing::canonicalPublicLink(link);
        if(mf::cloud::folderLink(url)){
            publicPreviewClient_=publicFolderClient(url);
            if(!publicPreviewClient_||!previewPublicFolder("ROOT",0,page)){
                publicPreviewClient_.reset();
                return false;
            }
        }else if(mf::cloud::fileLink(url)){
            if(folders_.size()>=64)return false;
            folders_.push_back(std::make_unique<FolderRequest>(true));
            auto* request=folders_.back().get();
            api_->getPublicNode(url.c_str(),request);
            int code=mf::unknown;
            mega::MegaHandle unused=mega::INVALID_HANDLE;
            bool overridden=false;
            if(!request->wait(code,unused,overridden)||code!=mf::ok)return false;
            const auto node=request->takePublicNode();
            if(!node||!node->getName()||node->getSize()<0)return false;
            page.id=mf::views::virtualId();
            page.parent="-";
            page.name="Public MEGA file";
            page.total=1;
            page.entries.emplace_back(mf::drive::handle(node->getHandle()),node->getName(),false,
                                      std::uint64_t(node->getSize()));
            if(!mf::drive::valid(page))return false;
        }else return false;
        publicPreviewUrl_=url;
        return true;
    }

    bool previewPublicFolder(const std::string& folder,std::size_t offset,mf::drive::Page& page)
    {
        if(!publicPreviewClient_||!publicPreviewClient_->isFilesystemAvailable())return false;
        auto& api=*publicPreviewClient_;
        const std::unique_ptr<mega::MegaNode> root(api.getRootNode());
        if(!root)return false;
        auto handle=root->getHandle();
        std::uint64_t requested=0;
        if(folder!="ROOT"){
            if(!mf::drive::id(folder,&requested))return false;
            handle=requested;
        }
        const std::unique_ptr<mega::MegaNode> node(api.getNodeByHandle(handle));
        if(!node||!node->getName()||!mf::views::inCloud(api,handle,root->getHandle()))return false;
        const std::unique_ptr<mega::MegaNodeList> items(api.getChildren(node.get(),mega::MegaApi::ORDER_DEFAULT_ASC));
        if(!items||items->size()<0||std::size_t(items->size())>mf::drive::maxCount)return false;
        page.id=mf::drive::handle(handle);
        page.parent=handle==root->getHandle()?"-":mf::drive::handle(node->getParentHandle());
        page.name=node->getName();
        page.offset=offset;
        page.total=std::size_t(items->size());
        for(auto i=offset;i<std::min(page.total,offset+mf::drive::pageSize);++i){
            auto* child=items->get(int(i));
            if(!child||!child->getName()||child->getParentHandle()!=handle)return false;
            const bool directory=child->getType()==mega::MegaNode::TYPE_FOLDER;
            if(!directory&&(child->getType()!=mega::MegaNode::TYPE_FILE||child->getSize()<0))return false;
            page.entries.emplace_back(mf::drive::handle(child->getHandle()),child->getName(),directory,
                                      directory?0:std::uint64_t(child->getSize()));
        }
        return mf::drive::valid(page);
    }

    mf::download::Result importPreviewedLink(const std::string& folder,const mf::drive::Page& page,
                                            const std::string& selection)
    {
        using mf::download::Result;
        if(publicPreviewUrl_.empty()||!destination(folder))return Result::Refused;
        if(!publicPreviewClient_){
            if(selection!="-")return Result::Refused;
            const auto imported=importPublicFile(folder,publicPreviewUrl_);
            if(imported==Result::Complete)publicPreviewUrl_.clear();
            return imported;
        }
        auto& api=*publicPreviewClient_;
        std::unique_ptr<mega::MegaNode> root(api.getRootNode()),node;
        if(!root)return Result::Refused;
        if(selection=="-"){
            node=std::move(root);
        }else{
            std::uint64_t handle=0,pageHandle=0;
            if(!mf::drive::id(selection,&handle)||!mf::drive::id(page.id,&pageHandle))return Result::Refused;
            node.reset(api.getNodeByHandle(handle));
            if(!node||!node->getName())return Result::Refused;
            if(selection==page.id){
                if(page.name!=node->getName()||
                   !mf::views::inCloud(api,handle,root->getHandle()))return Result::Refused;
            }else{
                const auto* shown=mf::manage::entry(page,selection);
                if(!shown||!mf::views::matches(node.get(),*shown)||node->getParentHandle()!=pageHandle||
                   !mf::views::inCloud(api,pageHandle,root->getHandle()))return Result::Refused;
            }
        }
        const auto result=copyPublicItem(folder,api,std::move(node));
        if(result==Result::Complete){
            publicPreviewClient_.reset();
            publicPreviewUrl_.clear();
        }
        return result;
    }

private:
    struct PublicImportItem {
        std::string name;
        std::size_t parent;
        unsigned depth;
        std::unique_ptr<mega::MegaNode> source, authorized;
        std::string copied;
    };
    unsigned publicFolderImports_=0;

    std::unique_ptr<mega::MegaApi> publicPreviewClient_;
    std::string publicPreviewUrl_;

    std::string openProtectedLink(const std::string& link,const char* password)
    {
        if(!mf::sharing::protectedLink(link)||!password||!*password||exports_.size()>=32)return {};
        exports_.push_back(std::make_unique<ExportRequest>(ExportRequest::Value::Text));
        api_->decryptPasswordProtectedLink(link.c_str(),password,exports_.back().get());
        return mf::sharing::canonicalPublicLink(exports_.back()->wait());
    }

    std::unique_ptr<mega::MegaApi> publicFolderClient(const std::string& link)
    {
        if(publicFolderImports_>=16||!mf::cloud::folderLink(link))return {};
        mf::Request login,fetched;
        const auto directory=root_+"/public-"+std::to_string(++publicFolderImports_);
        if(mkdir(directory.c_str(),0700))return {};
        // This anonymous client never receives the signed-in account's session.
        auto source=std::make_unique<mega::MegaApi>("",directory.c_str(),"DriveFish for MEGA/public-folder");
        source->setPublicKeyPinning(true);
        source->retrySSLerrors(false);
        source->setDefaultFilePermissions(0600);
        source->setDefaultFolderPermissions(0700);
        source->loginToFolder(link.c_str(),&login);
        if(!mf::session::success(login.wait()))return {};
        source->fetchNodes(&fetched);
        if(!mf::session::success(fetched.wait())||!source->isFilesystemAvailable())return {};
        return source;
    }

    mf::download::Result importPublicFolder(const std::string& folder,const std::string& link)
    {
        if(!destination(folder))return mf::download::Result::Refused;
        const auto source=publicFolderClient(link);
        if(!source)return mf::download::Result::Refused;
        return copyPublicItem(folder,*source,std::unique_ptr<mega::MegaNode>(source->getRootNode()));
    }

    mf::download::Result copyPublicItem(const std::string& folder,mega::MegaApi& source,
                                        std::unique_ptr<mega::MegaNode> root)
    {
        using mf::download::Result;
        constexpr std::size_t limit=48;
        if(!destination(folder))return Result::Refused;
        const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(130);
        if(!root||!root->getName()||!mf::upload::name(root->getName()))return Result::Refused;
        std::vector<PublicImportItem> items;
        std::set<mega::MegaHandle> seen{root->getHandle()};
        items.push_back({root->getName(),0,0,std::move(root),{},{}});
        for(std::size_t i=0;i<items.size();++i){
            auto* node=items[i].source.get();
            if(node->getType()==mega::MegaNode::TYPE_FILE){
                if(node->getSize()<0)return Result::Refused;
                items[i].authorized.reset(source.authorizeNode(node));
                if(!items[i].authorized)return Result::Refused;
                continue;
            }
            if(i&&node->getType()!=mega::MegaNode::TYPE_FOLDER)return Result::Refused;
            const auto depth=items[i].depth+1;
            const std::unique_ptr<mega::MegaNodeList> children(source.getChildren(node));
            if(!children||children->size()<0||items.size()+std::size_t(children->size())>limit||
               (depth>12&&children->size()>0))return Result::Refused;
            std::set<std::string> names;
            for(int j=0;j<children->size();++j){
                auto* child=children->get(j);
                if(!child||!child->getName()||!mf::upload::name(child->getName())||
                   child->getParentHandle()!=node->getHandle()||!names.insert(child->getName()).second||
                   !seen.insert(child->getHandle()).second)return Result::Refused;
                auto copy=std::unique_ptr<mega::MegaNode>(child->copy());
                if(!copy)return Result::Refused;
                items.push_back({copy->getName(),i,depth,std::move(copy),{},{}});
            }
        }
        if(folders_.size()+items.size()>64)return Result::Refused;
        for(std::size_t i=0;i<items.size();++i){
            auto& item=items[i];
            if(std::chrono::steady_clock::now()>=deadline)return i?Result::Fatal:Result::Refused;
            const auto parentId=i?items[item.parent].copied:folder;
            Result result=Result::Refused;
            if(!item.authorized)result=makeFolder(parentId,item.name,&item.copied);
            else{
                const auto parent=destination(parentId);
                if(!parent||!noCollision(parent.get(),item.name))return Result::Fatal;
                folders_.push_back(std::make_unique<FolderRequest>());
                api_->copyNode(item.authorized.get(),parent.get(),folders_.back().get());
                int code=mf::unknown;
                mega::MegaHandle handle=mega::INVALID_HANDLE;
                bool overridden=true;
                if(!folders_.back()->wait(code,handle,overridden)){poisoned_=true;return Result::Fatal;}
                if(code==mf::ok&&!overridden&&confirmNode(handle,parent->getHandle(),item.name,false,
                        std::uint64_t(item.authorized->getSize())))result=Result::Complete;
            }
            if(result!=Result::Complete)return i?Result::Fatal:result;
        }
        return Result::Complete;
    }

    static int shareLevel(const std::string& role)
    {
        if (role=="READ") return mega::MegaShare::ACCESS_READ;
        if (role=="WRITE") return mega::MegaShare::ACCESS_READWRITE;
        if (role=="FULL") return mega::MegaShare::ACCESS_FULL;
        return mega::MegaShare::ACCESS_UNKNOWN;
    }

    static mf::download::Result cloudResult(const mf::Result& result)
    {
        using mf::download::Result;
        if (!result.completed) return Result::Fatal;
        return result.code == mf::ok ? Result::Complete : Result::Refused;
    }

public:
