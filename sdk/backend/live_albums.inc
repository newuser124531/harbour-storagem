// Albums reference existing Drive nodes. Removing an album or an element
// never removes a Drive node.
    std::unique_ptr<mega::MegaSet> album(const std::string& id)
    {
        std::uint64_t handle=0;
        if(!loggedIn()||!mf::drive::id(id,&handle)||id==mf::views::virtualId())return {};
        std::unique_ptr<mega::MegaSet> set(api_->getSet(handle));
        if(!set||set->type()!=mega::MegaSet::SET_TYPE_ALBUM)return {};
        return set;
    }

    std::string exportAlbum(const std::string& id)
    {
        const auto set=album(id);
        if (!set || exports_.size()>=32) return {};
        exports_.push_back(std::make_unique<ExportRequest>());
        api_->exportSet(set->id(),exports_.back().get());
        const auto link=exports_.back()->wait();
        return mf::sharing::albumLink(link)?link:std::string{};
    }

    bool removeAlbumLink(const std::string& id)
    {
        const auto set=album(id);
        return set && (!set->isExported() || mf::session::success(call([&](mf::Request* listener){
            api_->disableExportSet(set->id(),listener);
        })));
    }

    bool listAlbums(std::size_t offset,mf::drive::Page& out)
    {
        if(!loggedIn())return false;
        const std::unique_ptr<mega::MegaSetList> sets(api_->getSets());
        if(!sets||sets->size()>mf::drive::maxCount)return false;
        std::vector<mf::drive::Entry> albums;
        for(unsigned i=0;i<sets->size();++i){
            const auto* set=sets->get(i);
            if(!set||set->type()!=mega::MegaSet::SET_TYPE_ALBUM||
               set->id()==mega::INVALID_HANDLE||!set->name()||!mf::drive::name(set->name()))continue;
            const auto id=mf::drive::handle(set->id());
            if(id==mf::views::virtualId())continue;
            auto& row=albums.emplace_back(id,set->name(),true,0);
            row.metadata=row.linked=set->isExported();
        }
        std::sort(albums.begin(),albums.end(),[](const mf::drive::Entry& a,const mf::drive::Entry& b){
            return a.name==b.name?a.id<b.id:a.name<b.name;
        });
        mf::drive::Page page;
        page.id=mf::views::virtualId();
        page.parent="-";
        page.name="Albums";
        page.offset=offset;
        page.total=albums.size();
        for(auto i=offset;i<std::min(page.total,offset+mf::drive::pageSize);++i)
            page.entries.push_back(albums[i]);
        if(!mf::drive::valid(page))return false;
        out=std::move(page);
        return true;
    }

    bool viewAlbum(const mf::views::Query& query,mf::drive::Page& out)
    {
        const auto set=album(query.term);
        const std::unique_ptr<mega::MegaNode> root(api_->getRootNode());
        if(!set||!root||!set->name()||!mf::drive::name(set->name()))return false;
        const std::unique_ptr<mega::MegaSetElementList> items(api_->getSetElements(set->id(),false));
        if(!items||items->size()>mf::drive::maxCount)return false;
        std::vector<std::pair<std::int64_t,mega::MegaHandle>> ordered;
        for(unsigned i=0;i<items->size();++i){
            const auto* item=items->get(i);
            if(item&&item->setId()==set->id()&&item->node()!=mega::INVALID_HANDLE)
                ordered.emplace_back(item->order(),item->node());
        }
        std::sort(ordered.begin(),ordered.end());
        mf::drive::Page page;
        page.id=mf::views::virtualId();
        page.parent="-";
        page.name=set->name();
        page.offset=query.offset;
        std::set<mega::MegaHandle> shown;
        for(const auto& item:ordered){
            if(!shown.insert(item.second).second)continue;
            const std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(item.second));
            if(!node||node->getType()!=mega::MegaNode::TYPE_FILE||node->getSize()<0||
               !node->getName()||!mf::drive::name(node->getName())||
               !mf::views::inCloud(*api_,node->getParentHandle(),root->getHandle()))continue;
            if(page.total>=page.offset&&page.entries.size()<mf::drive::pageSize){
                page.entries.emplace_back(mf::drive::handle(item.second),node->getName(),false,
                                          std::uint64_t(node->getSize()));
                mf::drive::enrich(*api_,node.get(),page.entries.back());
            }
            ++page.total;
        }
        if(!mf::drive::valid(page))return false;
        out=std::move(page);
        return true;
    }

    mf::download::Result changeAlbum(const std::string& action,const std::string& id,
                                    const std::string& value,const mf::drive::Page& files)
    {
        using mf::download::Result;
        if(action=="CREATE")
            return cloudResult(call([&](mf::Request* listener){
                api_->createSet(value.c_str(),mega::MegaSet::SET_TYPE_ALBUM,listener);
            }));
        const auto set=album(id);
        if(!set)return Result::Refused;
        if(action=="RENAME")
            return cloudResult(call([&](mf::Request* listener){api_->updateSetName(set->id(),value.c_str(),listener);}));
        if(action=="DELETE")
            return cloudResult(call([&](mf::Request* listener){api_->removeSet(set->id(),listener);}));

        std::uint64_t handle=0;
        const auto* selected=mf::manage::entry(files,value);
        if(!selected||selected->directory||!mf::drive::id(value,&handle))return Result::Refused;
        const std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
        if(!mf::views::matches(node.get(),*selected)||!destination(mf::drive::handle(node->getParentHandle()))||
           (!mf::views::virtualPage(files)&&files.id!=mf::drive::handle(node->getParentHandle())))return Result::Refused;
        if(action=="ADD"){
            const auto existing=albumElements(set->id(),handle);
            if(!existing.first)return Result::Refused;
            if(!existing.second.empty())return Result::Complete;
            return cloudResult(call([&](mf::Request* listener){
                api_->createSetElement(set->id(),handle,nullptr,listener);
            }));
        }
        const auto existing=albumElements(set->id(),handle);
        if(!existing.first||existing.second.empty())return Result::Refused;
        if(action=="COVER")
            return cloudResult(call([&](mf::Request* listener){
                api_->putSetCover(set->id(),existing.second.front(),listener);
            }));
        if(action!="REMOVE")return Result::Refused;
        for(const auto element:existing.second){
            const auto result=cloudResult(call([&](mf::Request* listener){
                api_->removeSetElement(set->id(),element,listener);
            }));
            if(result!=Result::Complete)return result;
        }
        return Result::Complete;
    }

private:
    std::pair<bool,std::vector<mega::MegaHandle>> albumElements(mega::MegaHandle set,mega::MegaHandle node)
    {
        const std::unique_ptr<mega::MegaSetElementList> items(api_->getSetElements(set,false));
        if(!items||items->size()>mf::drive::maxCount)return {false,{}};
        std::vector<mega::MegaHandle> handles;
        for(unsigned i=0;i<items->size();++i){
            const auto* item=items->get(i);
            if(item&&item->setId()==set&&item->node()==node&&item->id()!=mega::INVALID_HANDLE)
                handles.push_back(item->id());
        }
        return {true,std::move(handles)};
    }

public:
