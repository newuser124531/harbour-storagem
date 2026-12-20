private:
    class BackupListRequest final : public mega::MegaRequestListener {
        std::mutex mutex_;
        std::condition_variable changed_;
        bool complete_=false, valid_=false, more_=false;
        const std::size_t offset_;
        const std::string target_;
        std::vector<mf::devices::Backup> rows_;
    public:
        BackupListRequest(std::size_t offset,const std::string& target):offset_(offset),target_(target){}
        void onRequestFinish(mega::MegaApi*, mega::MegaRequest* request, mega::MegaError* error) override
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (complete_) return;
            if (request && error && error->getErrorCode()==mega::MegaError::API_OK) {
                const auto* backups=request->getMegaBackupInfoList();
                if (backups && backups->size()<=mf::drive::maxCount) {
                    std::size_t eligible=0;
                    for (unsigned i=0;i<backups->size();++i) {
                        const auto* backup=backups->get(i);
                        if (!backup || backup->id()==mega::INVALID_HANDLE || backup->type()<0 ||
                            backup->type()>5 || backup->state()<0 || backup->state()>8) continue;
                        const auto id=mf::drive::handle(backup->id());
                        if(!target_.empty()&&id!=target_)continue;
                        if(eligible++<offset_)continue;
                        if(rows_.size()==mf::devices::limit){more_=true;break;}
                        const auto* name=backup->name();
                        const auto* agent=backup->deviceUserAgent();
                        rows_.push_back({id,
                            name && *name?std::string(name,strnlen(name,128)):"MEGA",
                            agent?std::string(agent,strnlen(agent,128)):std::string(),
                            std::uint64_t(backup->type()),std::uint64_t(backup->state()),
                            backup->activityTs()<=253402300799ULL?backup->activityTs():0});
                        if(!target_.empty())break;
                    }
                    valid_=true;
                }
            }
            complete_=true;
            changed_.notify_one();
        }

        bool wait(std::vector<mf::devices::Backup>& rows,bool& more)
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if (!changed_.wait_for(lock,std::chrono::seconds(25),[this]{return complete_;})||!valid_)
                return false;
            rows=std::move(rows_);
            more=more_;
            return true;
        }

    };
    std::vector<std::unique_ptr<BackupListRequest>> backupRequests_;

public:
    bool listDeviceBackups(std::vector<mf::devices::Backup>& rows,std::size_t offset,bool& more,const std::string& id={})
    {
        if (!loggedIn() || backupRequests_.size()>=256) return false;
        backupRequests_.push_back(std::make_unique<BackupListRequest>(offset,id));
        api_->getBackupInfo(backupRequests_.back().get());
        return backupRequests_.back()->wait(rows,more);
    }

    mf::download::Result changeDeviceBackup(const std::string& id,bool pause)
    {
        using mf::download::Result;
        std::uint64_t handle=0;
        std::vector<mf::devices::Backup> latest;
        bool more=false;
        if (!mf::drive::id(id,&handle) || !listDeviceBackups(latest,0,more,id)) return Result::Refused;
        const auto row=std::find_if(latest.begin(),latest.end(),[&](const auto& entry){return entry.id==id;});
        using Backup=mega::MegaBackupInfo;
        if (row==latest.end() || (pause?row->state!=Backup::BACKUP_STATE_ACTIVE:
            row->state<Backup::BACKUP_STATE_DISABLED||row->state>Backup::BACKUP_STATE_PAUSE_FULL))
            return Result::Refused;
        return cloudResult(call([&](mf::Request* listener){
            if (pause) api_->pauseFromBC(handle,listener);
            else api_->resumeFromBC(handle,listener);
        }));
    }
