    bool restoreUploadCheckpoint(const std::string& path,std::uint64_t bytes,int slot=-1)
    {
#ifdef DRIVEFISH_FILE_REQUESTS
        const auto input=root_+"/"+mf::uploadCheckpoint::leaf(mf::uploadCheckpoint::input,slot);
        std::string data;
        if(!mf::uploadCheckpoint::read(input,data)){
            unlink(input.c_str());
            return true;
        }
        if(unlink(input.c_str()))return false;
        auto result=std::make_shared<std::promise<void>>();
        auto ready=result->get_future();
        auto record=std::make_shared<std::string>(data.substr(6));
        mf::wipe(&data[0],data.size());
        if(!api_->onClient([path,bytes,record,result](mega::MegaClient& client){
            // Only a sealed record from this queue item can reach this path.
            if(!record->empty()&&(*record)[0]==char(mega::PUT)){
                mega::transfer_multimap decoded[2];
                std::unique_ptr<mega::Transfer> transfer(mega::Transfer::unserialize(&client,record.get(),decoded));
                if(transfer&&transfer->type==mega::PUT&&transfer->size>=0&&
                   std::uint64_t(transfer->size)==bytes&&transfer->progresscompleted>0&&
                   std::uint64_t(transfer->progresscompleted)<=bytes){
                    transfer->localfilename=mega::LocalPath::fromAbsolutePath(path);
                    transfer->state=mega::TRANSFERSTATE_QUEUED;
                    auto* value=transfer.get();
                    client.multi_cachedtransfers[mega::PUT].emplace(value,value);
                    transfer.release();
                }
            }
            if(!record->empty())mf::wipe(&(*record)[0],record->size());
            result->set_value();
        }))return false;
        return ready.wait_for(std::chrono::seconds(5))==std::future_status::ready;
#else
        static_cast<void>(path);static_cast<void>(bytes);
        static_cast<void>(slot);
        return false;
#endif
    }

    void saveUploadCheckpoint(const std::string& path,std::uint64_t bytes,int slot=-1)
    {
#ifdef DRIVEFISH_FILE_REQUESTS
        const auto root=root_;
        struct stat source{};
        if(stat(path.c_str(),&source))return;
        api_->onClient([root,source,bytes,slot](mega::MegaClient& client){
            for(const auto& item:client.multi_transfers[mega::PUT]){
                const auto* transfer=item.second;
                if(!transfer||transfer->localfilename.empty()||transfer->size<0||
                   std::uint64_t(transfer->size)!=bytes||transfer->progresscompleted<=0||
                   std::uint64_t(transfer->progresscompleted)>bytes||transfer->tempurls.empty())continue;
                struct stat current{};
                if(stat(transfer->localfilename.toPath(false).c_str(),&current)||
                   !mf::upload::sameSource(source,current))continue;
                std::string serialized;
                if(transfer->serialize(&serialized)){
                    auto record=std::string(mf::uploadCheckpoint::magic)+serialized;
                    mf::uploadCheckpoint::write(root,record,slot);
                    mf::wipe(&record[0],record.size());
                }
                if(!serialized.empty())mf::wipe(&serialized[0],serialized.size());
                return;
            }
        });
#else
        static_cast<void>(path);static_cast<void>(bytes);
        static_cast<void>(slot);
#endif
    }
