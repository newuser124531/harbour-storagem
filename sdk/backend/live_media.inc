    bool openMedia(const mf::drive::Page& page,const std::string& id,std::uint64_t bytes,bool shared)
    {
        streamItem_.clear();
        const auto* shown=mf::manage::entry(page,id);
        std::uint64_t handle=0;
        if(!shown||shown->directory||shown->size!=bytes||!bytes||
           bytes>mf::download::maxSavedBytes||!mf::drive::id(id,&handle))return false;
        const std::unique_ptr<mega::MegaNode> row(api_->getNodeByHandle(handle));
        if(!row)return false;
        const auto parent=mf::drive::handle(row->getParentHandle());
        if(!mf::views::virtualPage(page)&&parent!=page.id)return false;
        if(!verifiedDownload(parent,id,bytes,shown->name,shared))return false;
        streamItem_=id;
        streamParent_=parent;
        streamName_=shown->name;
        streamBytes_=bytes;
        streamShared_=shared;
        return true;
    }

    mf::download::Result mediaChunk(std::uint64_t offset,std::uint64_t bytes)
    {
        using mf::download::Result;
        if(streamItem_.empty()||!mf::media::chunk(offset,bytes,streamBytes_)||!applyTransferLimit(false))
            return Result::Refused;
        const auto node=verifiedDownload(streamParent_,streamItem_,streamBytes_,streamName_,streamShared_);
        if(!node)return Result::Refused;
        const auto path=root_+"/"+mf::media::payload;
        struct statvfs space{};
        if(statvfs(root_.c_str(),&space)||!space.f_frsize||
           space.f_bavail<(bytes+1024*1024+space.f_frsize-1)/space.f_frsize)return Result::Refused;
        const int file=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(file<0)return Result::Refused;
        const auto result=readRange(node.get(),file,0,offset,bytes);
        const bool valid=mf::download::checkedFile(file,bytes);
        const bool closed=!close(file);
        if(result==Result::Complete&&valid&&closed)return result;
        unlink(path.c_str());
        return result==Result::Fatal?result:Result::Refused;
    }

    bool openVaultStream(const mf::drive::Page& page,const std::string& id,std::uint64_t bytes)
    {
#ifdef DRIVEFISH_VERIFY_RESUME
        vaultMac_.reset();
        if(bytes<=mf::download::maxBytes||!openMedia(page,id,bytes,false))return false;
        const auto node=verifiedDownload(streamParent_,id,bytes,streamName_,false);
        const auto* key=node&&node->isNodeKeyDecrypted()?node->getNodeKey():nullptr;
        if(!key||key->size()!=mega::FILENODEKEYLENGTH)return false;
        vaultMac_=std::make_unique<VaultMac>(*key);
        return true;
#else
        static_cast<void>(page);static_cast<void>(id);static_cast<void>(bytes);
        return false;
#endif
    }

    mf::download::Result vaultChunk(std::uint64_t offset,std::uint64_t bytes)
    {
        using mf::download::Result;
#ifdef DRIVEFISH_VERIFY_RESUME
        if(!vaultMac_||offset!=vaultMac_->offset||bytes!=mf::media::vaultRange(offset,streamBytes_)||
           !bytes||!applyTransferLimit(false))return Result::Refused;
        const auto node=verifiedDownload(streamParent_,streamItem_,streamBytes_,streamName_,false);
        if(!node)return Result::Refused;
        const auto path=root_+"/"+mf::media::vaultPayload;
        const int file=open(path.c_str(),O_RDWR|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(file<0)return Result::Refused;
        const auto result=readRange(node.get(),file,0,offset,bytes);
        const bool authenticated=result==Result::Complete&&mf::download::checkedFile(file,bytes)&&
            vaultMac_->consume(file,bytes,streamBytes_);
        const bool closed=!close(file);
        if(authenticated&&closed)return Result::Complete;
        vaultMac_.reset();
        unlink(path.c_str());
        return result==Result::Fatal?result:Result::Refused;
#else
        static_cast<void>(offset);static_cast<void>(bytes);
        return Result::Refused;
#endif
    }

private:
#ifdef DRIVEFISH_VERIFY_RESUME
    struct VaultMac {
        mega::SymmCipher cipher;
        mega::chunkmac_map chunks;
        std::uint64_t offset=0;
        const std::int64_t iv,expected;

        explicit VaultMac(const std::string& key):
            iv(mega::MemAccess::get<std::int64_t>(key.data()+mega::SymmCipher::KEYLENGTH)),
            expected(mega::MemAccess::get<std::int64_t>(key.data()+mega::SymmCipher::KEYLENGTH+sizeof(iv)))
        {
            std::string copy(key);
            cipher.setkey(reinterpret_cast<mega::byte*>(&copy[0]),mega::FILENODE);
            mf::wipe(&copy[0],copy.size());
        }

        bool consume(int file,std::uint64_t bytes,std::uint64_t total){
            std::vector<mega::byte> data(mf::media::vaultMacChunk+mega::SymmCipher::BLOCKSIZE);
            std::uint64_t position=0;
            while(position<bytes){
                const auto end=std::uint64_t(mega::ChunkedHash::chunkceil(m_off_t(offset),m_off_t(total)));
                const auto count=end-offset;
                if(!count||count>mf::media::vaultMacChunk||count>bytes-position)return false;
                std::size_t done=0;
                while(done<count){
                    const auto read=pread(file,data.data()+done,std::size_t(count)-done,off_t(position+done));
                    if(read<0&&errno==EINTR)continue;
                    if(read<=0)return false;
                    done+=std::size_t(read);
                }
                std::fill_n(data.data()+done,mega::SymmCipher::BLOCKSIZE,0);
                chunks.ctr_encrypt(m_off_t(offset),&cipher,data.data(),unsigned(count),m_off_t(offset),iv,true);
                mf::wipe(reinterpret_cast<char*>(data.data()),done);
                offset=end;
                position+=count;
            }
            return offset!=total||chunks.macsmac(&cipher)==expected;
        }
    };
    std::unique_ptr<VaultMac> vaultMac_;
#endif

    class RangeTransfer final:public mega::MegaTransferListener {
        std::mutex mutex_;
        std::condition_variable changed_;
        int file_=-1;
        const std::uint64_t position_,length_;
        std::uint64_t written_=0;
        bool complete_=false,good_=true;
    public:
        RangeTransfer(int file,std::uint64_t position,std::uint64_t length):
            file_(fcntl(file,F_DUPFD_CLOEXEC,3)),position_(position),length_(length){}
        ~RangeTransfer() override {if(file_>=0)close(file_);}
        bool valid()const{return file_>=0;}
        bool onTransferData(mega::MegaApi*,mega::MegaTransfer*,char* data,std::size_t count)override
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if(complete_||!good_||!data||!count||count>length_-written_){good_=false;return false;}
            std::size_t copied=0;
            while(copied<count){
                const auto n=pwrite(file_,data+copied,count-copied,off_t(position_+written_+copied));
                if(n<0&&errno==EINTR)continue;
                if(n<=0){good_=false;return false;}
                copied+=std::size_t(n);
            }
            written_+=count;
            return true;
        }
        void onTransferFinish(mega::MegaApi*,mega::MegaTransfer*,mega::MegaError* error)override
        {
            std::lock_guard<std::mutex> lock(mutex_);
            good_=good_&&error&&error->getErrorCode()==mf::ok&&written_==length_;
            complete_=true;
            changed_.notify_one();
        }
        mf::download::Result finish()
        {
            using mf::download::Result;
            std::unique_lock<std::mutex> lock(mutex_);
            if(!changed_.wait_for(lock,std::chrono::seconds(35),[this]{return complete_;}))return Result::Fatal;
            if(file_>=0){close(file_);file_=-1;}
            return good_?Result::Complete:Result::Refused;
        }
    };

    mf::download::Result readRange(mega::MegaNode* node,int file,std::uint64_t writeAt,
                                   std::uint64_t offset,std::uint64_t bytes)
    {
        using mf::download::Result;
        auto transfer=std::make_unique<RangeTransfer>(file,writeAt,bytes);
        if(!transfer->valid())return Result::Refused;
        previousRange_=std::move(activeRange_);
        activeRange_=std::move(transfer);
        api_->setStreamingMinimumRate(0);
        api_->startStreaming(node,std::int64_t(offset),std::int64_t(bytes),activeRange_.get());
        return activeRange_->finish();
    }

    mf::download::Result downloadWithCheckpoint(mega::MegaNode* node,std::uint64_t bytes,
                                                 const std::string& stage)
    {
        using mf::download::Result;
#ifdef DRIVEFISH_VERIFY_RESUME
        if(!mf::download::stagePath(stage,mf::download::resumePrefix)||!bytes||
           bytes>mf::download::maxSavedBytes||!applyTransferLimit(false))return Result::Refused;
        int dir=open(stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        const auto closeFd=[](int* fd){if(*fd>=0)close(*fd);};
        const std::unique_ptr<int,decltype(closeFd)> directoryGuard(&dir,closeFd);
        if(!mf::download::privateDirectory(dir))return Result::Refused;
        int fd=openat(dir,mf::download::payload,O_RDWR|O_CREAT|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
        const std::unique_ptr<int,decltype(closeFd)> fileGuard(&fd,closeFd);
        struct stat st{};
        if(fd<0||flock(fd,LOCK_EX|LOCK_NB)||fstat(fd,&st)||st.st_size<0||!mf::download::checkedFile(fd,std::uint64_t(st.st_size),mf::download::maxSavedBytes))
            return Result::Refused;
        const auto offset=mf::download::resumeOffset(std::uint64_t(st.st_size),bytes);
        struct statvfs space{};
        if(fstatvfs(dir,&space)||!space.f_frsize||
           space.f_bavail<(bytes-offset+1024*1024+space.f_frsize-1)/space.f_frsize)return Result::Refused;
        rlimit previous{};
        if(getrlimit(RLIMIT_FSIZE,&previous))return Result::Refused;
        const rlimit limit{bytes,previous.rlim_max};
        if(setrlimit(RLIMIT_FSIZE,&limit))return Result::Refused;
        const auto result=fillCheckpoint(node,fd,bytes,offset);
        const bool restored=!setrlimit(RLIMIT_FSIZE,&previous);
        if(result!=Result::Complete)return restored?result:Result::Fatal;
        const auto verifying=mf::progress::path(root_,mf::progress::verifying);
        mf::progress::marker(verifying,true);
        const bool authenticated=verifyCheckpoint(node,fd,bytes);
        mf::progress::marker(verifying,false);
        if(!authenticated){
            struct stat state{};
            if(!fstat(fd,&state)&&mf::download::checkedFile(fd,std::uint64_t(state.st_size),mf::download::maxSavedBytes)&&
               ftruncate(fd,0))return Result::Fatal;
            return restored?Result::Refused:Result::Fatal;
        }
        if(!access(mf::progress::path(root_,mf::progress::cancellation).c_str(),F_OK))
            return restored?Result::Refused:Result::Fatal;
        return restored?Result::Complete:Result::Fatal;
#else
        static_cast<void>(node);
        static_cast<void>(bytes);
        static_cast<void>(stage);
        return Result::Refused;
#endif
    }

    bool downloadCheckpointBatch(const std::vector<mf::transferBatch::Item>& items,std::string& results)
    {
        results.assign(items.size(),'0');
#ifdef DRIVEFISH_VERIFY_RESUME
        using Clock=std::chrono::steady_clock;
        using mf::download::Result;
        struct Entry {
            std::unique_ptr<mega::MegaNode> node;
            int file=-1;
            std::uint64_t offset=0,length=0;
            bool usable=false;
            ~Entry(){if(file>=0)close(file);}
        };
        std::array<Entry,mf::transferBatch::limit> rows{};
        std::uint64_t total=0,needed=0,largest=0;
        struct statvfs space{};
        for(std::size_t i=0;i<items.size();++i){
            const auto& item=items[i];
            auto& row=rows[i];
            total+=item.bytes;
            row.node=verifiedDownload(item.folder,item.id,item.bytes,item.name,false);
            if(!row.node)continue;
            const int dir=open(item.stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
            if(mf::download::privateDirectory(dir)&&!fstatvfs(dir,&space))
                row.file=openat(dir,mf::download::payload,O_RDWR|O_CREAT|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC,0600);
            if(dir>=0)close(dir);
            struct stat state{};
            if(row.file<0||flock(row.file,LOCK_EX|LOCK_NB)||fstat(row.file,&state)||state.st_size<0||
               !mf::download::checkedFile(row.file,std::uint64_t(state.st_size),mf::download::maxSavedBytes))continue;
            row.offset=mf::download::resumeOffset(std::uint64_t(state.st_size),item.bytes);
            if(ftruncate(row.file,off_t(row.offset)))continue;
            row.usable=true;
            needed+=item.bytes-row.offset+1024*1024;
            largest=std::max(largest,item.bytes);
        }
        if(!largest||!space.f_frsize||space.f_bavail<(needed+space.f_frsize-1)/space.f_frsize)return true;
        rlimit previous{};
        if(getrlimit(RLIMIT_FSIZE,&previous))return false;
        const rlimit limit{largest,previous.rlim_max};
        if(setrlimit(RLIMIT_FSIZE,&limit))return false;
        const auto until=Clock::now()+std::chrono::seconds(3500);
        const auto cancel=mf::progress::path(root_,mf::progress::cancellation);
        const auto verifying=mf::progress::path(root_,mf::progress::verifying);
        api_->setStreamingMinimumRate(0);
        bool fatal=false;
        while(access(cancel.c_str(),F_OK)&&Clock::now()<until&&!fatal){
            mf::progress::Sample sample;
            sample.total=total;
            bool started=false;
            for(std::size_t i=0;i<items.size();++i){
                auto& row=rows[i];
                sample.bytes+=row.offset;
                if(!row.usable||row.offset==items[i].bytes)continue;
                const auto block=std::min(mf::download::resumeBlock,items[i].bytes-row.offset);
                auto range=std::make_unique<RangeTransfer>(row.file,row.offset,block);
                if(!range->valid()){row.usable=false;continue;}
                previousBatchRanges_[i]=std::move(activeBatchRanges_[i]);
                activeBatchRanges_[i]=std::move(range);
                row.length=block;
                api_->startStreaming(row.node.get(),std::int64_t(row.offset),std::int64_t(block),activeBatchRanges_[i].get());
                started=true;
            }
            mf::progress::publish(root_,sample);
            if(!started)break;
            for(std::size_t i=0;i<items.size();++i){
                auto& row=rows[i];
                if(!row.length)continue;
                const auto result=activeBatchRanges_[i]->finish();
                if(result==Result::Fatal){fatal=true;break;}
                if(result==Result::Complete&&!fdatasync(row.file))row.offset+=row.length;
                else {
                    if(ftruncate(row.file,off_t(row.offset)))fatal=true;
                    row.usable=false;
                }
                row.length=0;
            }
        }
        if(setrlimit(RLIMIT_FSIZE,&previous)||fatal)return false;
        if(!access(cancel.c_str(),F_OK))return true;
        mf::progress::marker(verifying,true);
        for(std::size_t i=0;i<items.size();++i){
            auto& row=rows[i];
            if(!row.usable||row.offset!=items[i].bytes||!access(cancel.c_str(),F_OK))continue;
            if(verifyCheckpoint(row.node.get(),row.file,items[i].bytes))results[i]='1';
            else if(ftruncate(row.file,0))fatal=true;
        }
        mf::progress::marker(verifying,false);
        return !fatal;
#else
        return false;
#endif
    }

#ifdef DRIVEFISH_VERIFY_RESUME
    mf::download::Result fillCheckpoint(mega::MegaNode* node,int fd,std::uint64_t bytes,std::uint64_t offset)
    {
        using mf::download::Result;
        if(ftruncate(fd,off_t(offset)))return Result::Refused;
        const auto until=std::chrono::steady_clock::now()+std::chrono::seconds(3500);
        const auto cancel=mf::progress::path(root_,mf::progress::cancellation);
        const auto pause=mf::progress::path(root_,mf::progress::pauseRequest);
        const auto paused=mf::progress::path(root_,mf::progress::pauseConfirmed);
        mf::progress::Sample sample;
        sample.total=bytes;
        sample.bytes=offset;
        mf::progress::publish(root_,sample);
        while(sample.bytes<bytes){
            if(!access(pause.c_str(),F_OK)&&access(cancel.c_str(),F_OK)){
                mf::progress::marker(paused,true);
                while(!access(pause.c_str(),F_OK)&&access(cancel.c_str(),F_OK)&&
                      std::chrono::steady_clock::now()<until)
                    std::this_thread::sleep_for(std::chrono::milliseconds(150));
                mf::progress::marker(paused,false);
            }
            if(!access(cancel.c_str(),F_OK)||std::chrono::steady_clock::now()>=until)return Result::Refused;
            const auto length=std::min(mf::download::resumeBlock,bytes-sample.bytes);
            const auto outcome=readRange(node,fd,sample.bytes,sample.bytes,length);
            if(outcome==Result::Fatal)return outcome;
            if(outcome!=Result::Complete||fdatasync(fd)){
                if(ftruncate(fd,off_t(sample.bytes)))return Result::Fatal;
                return Result::Refused;
            }
            sample.bytes+=length;
            mf::progress::publish(root_,sample);
        }
        return Result::Complete;
    }

    bool verifyCheckpoint(mega::MegaNode* node,int fd,std::uint64_t bytes)
    {
        struct stat before{};
        if(!mf::download::checkedFile(fd,bytes,mf::download::maxSavedBytes)||fstat(fd,&before))return false;
        return matchesNodeContents(node,fd,before);
    }

    bool matchesNodeContents(mega::MegaNode* node,int fd,const struct stat& before)
    {
        struct stat after{};
        const bool keyAvailable=node->isNodeKeyDecrypted();
        const auto* key=keyAvailable?node->getNodeKey():nullptr;
        if(!key)return false;
        mega::FSACCESS_CLASS files;
        const auto path=mega::LocalPath::fromAbsolutePath("/proc/self/fd/"+std::to_string(fd));
        auto file=files.newfileaccess(true);
        if(!file||!file->fopenForMacRead(path,mega::FSLogging::logOnError))return false;
        const auto verified=mega::CompareLocalFileMetaMacWithNodeKey(file.get(),*key,mega::FILENODE,
                                                                   std::nullopt,mega::CancelToken{});
        return verified.errorCode==0&&verified.areEqualMacs&&!fstat(fd,&after)&&
            mf::upload::sameSource(before,after);
    }
#endif

    std::unique_ptr<RangeTransfer> activeRange_,previousRange_;
    std::array<std::unique_ptr<RangeTransfer>,mf::transferBatch::limit> activeBatchRanges_,previousBatchRanges_;
    std::string streamItem_,streamParent_,streamName_;
    std::uint64_t streamBytes_=0;
    bool streamShared_=false;

public:
