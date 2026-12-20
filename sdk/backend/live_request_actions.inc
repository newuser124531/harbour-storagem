    mf::download::Result fileRequest(const std::string& action,const std::string& folder,
                                     const std::string& title,const std::string& description,
                                     const std::string& name,mf::fileRequest::Receipt& receipt)
    {
        using mf::download::Result;
#ifdef DRIVEFISH_FILE_REQUESTS
        auto resolvedFolder=folder;
        if(action=="STOP"){
            if(!receipt.valid())return Result::Refused;
            bool matching=false;
            const auto listed=sendFileRequest(FileRequestCommand::Action::List,0,{},{},{},{},receipt,matching);
            if(listed!=Result::Complete)return listed;
            if(!matching){receipt={};return Result::Complete;}
            mega::MegaHandle remote=mega::INVALID_HANDLE;
            const auto found=sendFileRequest(FileRequestCommand::Action::FindFolder,0,{},{},{},{},
                                             receipt,matching,nullptr,nullptr,&remote);
            if(found!=Result::Complete)return found;
            resolvedFolder=mf::drive::handle(remote);
            if(folder!="-"&&resolvedFolder!=folder)return Result::Refused;
        }
        const auto node=destination(resolvedFolder);
        if(!node)return Result::Refused;
        if(action=="CREATE"){
            if(node->getType()!=mega::MegaNode::TYPE_FOLDER||node->isExported()||node->isOutShare()||
               api_->getAccess(node.get())!=mega::MegaShare::ACCESS_OWNER)return Result::Refused;
            const std::unique_ptr<char[]> email(api_->getMyEmail());
            if(!email||!mf::cloud::shareEmail(email.get()))return Result::Refused;
            bool exists=false;
            const auto code=sendFileRequest(FileRequestCommand::Action::Create,node->getHandle(),title,description,
                                            name,email.get(),receipt,exists);
            if(code!=Result::Complete)return code;
            if(!receipt.valid())return Result::Fatal;
        }else if(!receipt.valid())return Result::Refused;
        bool current=false;
        const auto listed=sendFileRequest(FileRequestCommand::Action::List,node->getHandle(),{},{},{},{},receipt,current);
        if(listed!=Result::Complete)return action=="CREATE"?Result::Fatal:listed;
        if(!current){
            if(action=="CREATE")return Result::Fatal;
            receipt={};
            return Result::Complete;
        }
        if(action=="CREATE"||action=="CHECK")return Result::Complete;
        if(action!="STOP")return Result::Refused;
        const auto stopped=sendFileRequest(FileRequestCommand::Action::Stop,node->getHandle(),{},{},{},{},receipt,current);
        if(stopped!=Result::Complete)return stopped;
        const auto verified=sendFileRequest(FileRequestCommand::Action::List,node->getHandle(),{},{},{},{},receipt,current);
        return verified==Result::Complete&&!current?Result::Complete:Result::Fatal;
#else
        static_cast<void>(action);
        static_cast<void>(folder);
        static_cast<void>(title);
        static_cast<void>(description);
        static_cast<void>(name);
        static_cast<void>(receipt);
        return Result::Refused;
#endif
    }

    bool fileRequestList(std::vector<mf::fileRequest::Receipt>& rows)
    {
#ifdef DRIVEFISH_FILE_REQUESTS
        bool current=false;
        mf::fileRequest::Receipt receipt;
        return sendFileRequest(FileRequestCommand::Action::List,0,{},{},{},{},receipt,current,&rows)==
            mf::download::Result::Complete;
#else
        static_cast<void>(rows);
        return false;
#endif
    }

    mf::download::Result fileRequestSettings(bool update,mf::fileRequest::Receipt receipt,
                                             mf::fileRequest::Settings& settings)
    {
        using mf::download::Result;
#ifdef DRIVEFISH_FILE_REQUESTS
        if(!receipt.valid())return Result::Refused;
        bool current=false;
        const auto listed=sendFileRequest(FileRequestCommand::Action::List,0,{},{},{},{},receipt,current);
        if(listed!=Result::Complete)return listed;
        if(!current)return Result::Refused;
        const auto requested=settings;
        if(update){
            const std::unique_ptr<char[]> email(api_->getMyEmail());
            if(!email||!mf::cloud::shareEmail(email.get()))return Result::Refused;
            const auto sent=sendFileRequest(FileRequestCommand::Action::Update,0,{},{},{},email.get(),
                                            receipt,current,nullptr,&settings);
            if(sent!=Result::Complete)return sent;
        }
        const auto read=sendFileRequest(FileRequestCommand::Action::Details,0,{},{},{},{},
                                        receipt,current,nullptr,&settings);
        return update&&(read!=Result::Complete||!(settings==requested))?Result::Fatal:read;
#else
        static_cast<void>(update);static_cast<void>(receipt);static_cast<void>(settings);
        return Result::Refused;
#endif
    }

private:
#ifdef DRIVEFISH_FILE_REQUESTS
    mf::download::Result sendFileRequest(FileRequestCommand::Action action,mega::MegaHandle folder,
                                        const std::string& title,const std::string& description,const std::string& name,
                                        const std::string& email,mf::fileRequest::Receipt& receipt,bool& current,
                                        std::vector<mf::fileRequest::Receipt>* rows=nullptr,
                                        mf::fileRequest::Settings* settings=nullptr,
                                        mega::MegaHandle* resolvedFolder=nullptr)
    {
        using mf::download::Result;
        try{
            const auto state=std::make_shared<FileRequestResult>();
            auto command=std::make_unique<FileRequestCommand>(action,folder,receipt,title,description,name,email,state,
                settings?*settings:mf::fileRequest::Settings{});
            if(!api_->submitFileRequest(std::move(command)))return Result::Refused;
            int error=mega::API_EINTERNAL;
            mf::fileRequest::Receipt created;
            if(!state->wait(error,created,current))return Result::Fatal;
            if(error==mega::API_EINTERNAL)return Result::Fatal;
            if(error!=mega::API_OK)return Result::Refused;
            if(action==FileRequestCommand::Action::Create)receipt=std::move(created);
            if(rows)*rows=std::move(state->rows);
            if(settings&&action==FileRequestCommand::Action::Details)*settings=std::move(state->settings);
            if(resolvedFolder)*resolvedFolder=state->folder;
            return Result::Complete;
        }catch(...){return Result::Fatal;}
    }
#endif

public:
