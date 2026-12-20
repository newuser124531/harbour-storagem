    bool listActivity(const std::string& kind,std::size_t offset,mf::drive::Page& out,bool notificationPoll=false)
    {
        if(!loggedIn())return false;
        mf::drive::Page page;
        page.id=mf::views::virtualId();
        page.parent="-";
        page.name=kind;
        page.offset=offset;
        const auto append=[&](mega::MegaHandle id,const std::string& name){
            if(id==mega::INVALID_HANDLE||id==0xfffffffffffffffeULL||!mf::drive::name(name))return;
            if(page.total>=offset&&page.entries.size()<mf::drive::pageSize)
                page.entries.emplace_back(mf::drive::handle(id),name,false,0);
            ++page.total;
        };
        if(kind=="CONTACTS"){
            const std::unique_ptr<mega::MegaUserList> users(api_->getContacts());
            if(!users||users->size()<0||std::size_t(users->size())>mf::drive::maxCount)return false;
            for(int i=0;i<users->size();++i){
                auto* user=users->get(i);
                if(user&&user->getVisibility()==mega::MegaUser::VISIBILITY_VISIBLE&&user->getEmail()&&
                   mf::cloud::shareEmail(user->getEmail()))append(user->getHandle(),user->getEmail());
            }
        }else if(kind=="ALERTS"){
            const std::unique_ptr<mega::MegaUserAlertList> alerts(api_->getUserAlerts());
            if(!alerts||alerts->size()<0||std::size_t(alerts->size())>mf::drive::maxCount)return false;
            std::vector<mega::MegaUserAlert*> ordered;
            for(int i=0;i<alerts->size();++i){
                auto* alert=alerts->get(i);
                if(!alert||!alert->getRelevant()||!alert->getTitle()||!mf::drive::name(alert->getTitle()))continue;
                if(notificationPoll&&alert->getType()!=mega::MegaUserAlert::TYPE_NEWSHARE&&
                   alert->getType()!=mega::MegaUserAlert::TYPE_INCOMINGPENDINGCONTACT_REQUEST)continue;
                ordered.push_back(alert);
            }
            std::sort(ordered.begin(),ordered.end(),[](const auto* left,const auto* right){
                const auto a=left->getTimestamp(0),b=right->getTimestamp(0);
                return a!=b?a>b:left->getId()>right->getId();
            });
            for(const auto* alert:ordered){
                const auto previous=page.entries.size();
                append(alert->getId(),notificationPoll?"Activity":alert->getTitle());
                if(page.entries.size()==previous)continue;
                const auto time=alert->getTimestamp(0);
                auto& row=page.entries.back();
                row.modified=time>0&&time<=253402300799LL?std::uint64_t(time):0;
                row.metadata=true;
                row.favourite=alert->getSeen();
            }
        }else{
            const bool sent=kind=="SENT";
            if(!sent&&kind!="REQUESTS")return false;
            const std::unique_ptr<mega::MegaContactRequestList> requests(
                sent?api_->getOutgoingContactRequests():api_->getIncomingContactRequests());
            if(!requests||requests->size()<0||std::size_t(requests->size())>mf::drive::maxCount)return false;
            for(int i=0;i<requests->size();++i){
                const auto* request=requests->get(i);
                if(!pendingContact(request,sent))continue;
                const auto email=contactAddress(*request,sent);
                if(mf::cloud::shareEmail(email))append(request->getHandle(),email);
            }
        }
        if(!mf::drive::valid(page))return false;
        out=std::move(page);
        return true;
    }

    mf::download::Result changeActivity(const std::string& action,const std::string& argument,
                                       const mf::drive::Page& page)
    {
        using mf::download::Result;
        using Request=mega::MegaContactRequest;
        if(!loggedIn())return Result::Refused;
        if(action=="INVITE")return cloudResult(call([&](mf::Request* listener){
            api_->inviteContact(argument.c_str(),nullptr,Request::INVITE_ACTION_ADD,listener);
        }));
        if(action=="READ")return cloudResult(call([&](mf::Request* listener){
            api_->acknowledgeUserAlerts(listener);
        }));
        const auto* row=mf::manage::entry(page,argument);
        std::uint64_t handle=0;
        if(!row||!mf::drive::id(argument,&handle))return Result::Refused;
        if(action=="REMOVE"){
            const std::unique_ptr<mega::MegaUser> user(api_->getContact(row->name.c_str()));
            if(!user||user->getHandle()!=handle||user->getVisibility()!=mega::MegaUser::VISIBILITY_VISIBLE)
                return Result::Refused;
            return cloudResult(call([&](mf::Request* listener){api_->removeContact(user.get(),listener);}));
        }
        const bool sent=action=="WITHDRAW"||action=="REMIND";
        const std::unique_ptr<Request> request(api_->getContactRequestByHandle(handle));
        if(!pendingContact(request.get(),sent)||contactAddress(*request,sent)!=row->name)return Result::Refused;
        if(sent){
            const auto operation=action=="WITHDRAW"?Request::INVITE_ACTION_DELETE:Request::INVITE_ACTION_REMIND;
            return cloudResult(call([&](mf::Request* listener){
                api_->inviteContact(row->name.c_str(),nullptr,operation,listener);
            }));
        }
        if(action!="ACCEPT"&&action!="DECLINE"&&action!="IGNORE")return Result::Refused;
        const auto operation=action=="ACCEPT"?Request::REPLY_ACTION_ACCEPT:
            action=="DECLINE"?Request::REPLY_ACTION_DENY:Request::REPLY_ACTION_IGNORE;
        return cloudResult(call([&](mf::Request* listener){
            api_->replyContactRequest(request.get(),operation,listener);
        }));
    }

    std::string contactFingerprint(const mf::drive::Page& page, const std::string& id, bool& verified)
    {
        const auto user=visibleContact(page,id);
        if (!user || exports_.size()>=32) return {};
        exports_.push_back(std::make_unique<ExportRequest>(ExportRequest::Value::Password));
        api_->getUserCredentials(user.get(),exports_.back().get());
        auto fingerprint=exports_.back()->wait();
        std::transform(fingerprint.begin(),fingerprint.end(),fingerprint.begin(),
            [](unsigned char ch){return char(ch>='A'&&ch<='F'?ch+('a'-'A'):ch);});
        if (!mf::cloud::fingerprint(fingerprint)) return {};
        verified=api_->areCredentialsVerified(user.get());
        return fingerprint;
    }

    mf::download::Result verifyContact(const mf::drive::Page& page, const std::string& id, const std::string& expected)
    {
        using mf::download::Result;
        const auto user=visibleContact(page,id);
        bool verified=false;
        if (!user || !mf::cloud::fingerprint(expected) || contactFingerprint(page,id,verified)!=expected)
            return Result::Refused;
        if (verified) return Result::Complete;
        return cloudResult(call([&](mf::Request* listener){api_->verifyCredentials(user.get(),listener);}));
    }

private:
    std::unique_ptr<mega::MegaUser> visibleContact(const mf::drive::Page& page, const std::string& id)
    {
        if (!loggedIn() || page.name!="CONTACTS") return {};
        const auto* row=mf::manage::entry(page,id);
        std::uint64_t handle=0;
        if (!row || !mf::drive::id(id,&handle)) return {};
        std::unique_ptr<mega::MegaUser> user(api_->getContact(row->name.c_str()));
        if (!user || user->getHandle()!=handle || user->getVisibility()!=mega::MegaUser::VISIBILITY_VISIBLE)
            return {};
        return user;
    }

    static bool pendingContact(const mega::MegaContactRequest* request,bool sent)
    {
        return request&&request->isOutgoing()==sent&&
            (request->getStatus()==mega::MegaContactRequest::STATUS_UNRESOLVED||
             request->getStatus()==mega::MegaContactRequest::STATUS_REMINDED);
    }

    static std::string contactAddress(const mega::MegaContactRequest& request,bool sent)
    {
        const auto* email=sent?request.getTargetEmail():request.getSourceEmail();
        return email?email:std::string{};
    }

public:
