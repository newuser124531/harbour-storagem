private:
    class SessionRequest final:public mega::MegaRequestListener {
        std::mutex mutex_;
        std::condition_variable changed_;
        bool done_=false,ok_=false;
        std::vector<mf::sessions::Row> rows_;
    public:
        void onRequestFinish(mega::MegaApi*,mega::MegaRequest* request,mega::MegaError* error)override
        {
            std::lock_guard<std::mutex> hold(mutex_);
            if(done_)return;
            if(request&&error&&error->getErrorCode()==mega::MegaError::API_OK){
                const std::unique_ptr<mega::MegaAccountDetails> details(request->getMegaAccountDetails());
                if(details&&details->getNumSessions()>=0&&details->getNumSessions()<=4096){
                    for(int i=0;i<details->getNumSessions();++i){
                        const std::unique_ptr<mega::MegaAccountSession> entry(details->getSession(i));
                        if(!entry||!entry->isAlive()||entry->getHandle()==mega::INVALID_HANDLE)continue;
                        const std::unique_ptr<char[]> agent(entry->getUserAgent()),country(entry->getCountry());
                        const auto time=entry->getMostRecentUsage();
                        mf::sessions::Row row;
                        row.id=mf::drive::handle(entry->getHandle());
                        row.agent=agent&&agent[0]?std::string(agent.get(),strnlen(agent.get(),256)):"MEGA";
                        if(country&&strnlen(country.get(),9)<=8)row.country=country.get();
                        row.used=time>0&&time<=253402300799LL?std::uint64_t(time):0;
                        row.current=entry->isCurrent();
                        rows_.push_back(std::move(row));
                    }
                    std::sort(rows_.begin(),rows_.end(),[](const auto& a,const auto& b){
                        if(a.current!=b.current)return a.current;
                        if(a.used!=b.used)return a.used>b.used;
                        return a.id<b.id;
                    });
                    if(rows_.size()>mf::sessions::limit)rows_.resize(mf::sessions::limit);
                    ok_=true;
                }
            }
            done_=true;
            changed_.notify_one();
        }

        bool wait(std::vector<mf::sessions::Row>& rows){
            std::unique_lock<std::mutex> lock(mutex_);
            if(!changed_.wait_for(lock,std::chrono::seconds(25),[this]{return done_;})||!ok_)return false;
            rows=rows_;
            return true;
        }

        bool completed(){
            std::lock_guard<std::mutex> lock(mutex_);
            return done_;
        }
    };
    std::vector<std::unique_ptr<SessionRequest>> sessionRequests_;

public:
    bool listSessions(std::vector<mf::sessions::Row>& rows)
    {
        sessionRequests_.erase(std::remove_if(sessionRequests_.begin(),sessionRequests_.end(),
            [](const auto& request){return request->completed();}),sessionRequests_.end());
        if(!loggedIn()||sessionRequests_.size()>=32)return false;
        sessionRequests_.push_back(std::make_unique<SessionRequest>());
        api_->getExtendedAccountDetails(true,false,false,sessionRequests_.back().get());
        return sessionRequests_.back()->wait(rows);
    }

    mf::download::Result revokeSession(const std::string& id)
    {
        using mf::download::Result;
        std::uint64_t handle=0;
        std::vector<mf::sessions::Row> latest;
        if(!mf::drive::id(id,&handle)||!listSessions(latest))return Result::Refused;
        if(std::none_of(latest.begin(),latest.end(),[&](const mf::sessions::Row& row){
            return row.id==id&&!row.current;
        }))return Result::Refused;
        return cloudResult(call([&](mf::Request* listener){api_->killSession(handle,listener);}));
    }
