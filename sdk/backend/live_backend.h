#pragma once
#include "session_support.h"
#include "account_details.h"
#include "../auth/request.h"
#include "../drive/mega_drive.h"
#include "../drive/mega_views.h"
#include "../drive/download.h"
#include "../drive/upload.h"
#include "../drive/progress.h"
#include "../worker/sharing.h"
#include "../worker/cloud_actions.h"
#include "../worker/device_centre.h"
#include "../worker/plans.h"
#include "../worker/media_wire.h"
#include "../worker/mirror_wire.h"
#include "../worker/transfer_batch.h"
#include "../worker/upload_checkpoint.h"
#include "../worker/file_requests.h"
#include "../worker/session_list.h"
#ifdef DRIVEFISH_FILE_REQUESTS
#include <megaapi_impl.h>
#include <mega/transfer.h>
#include <future>
#endif
#ifdef DRIVEFISH_VERIFY_RESUME
#include <mega/posix/megafs.h>
#include <mega/utils.h>
#endif
#include <functional>
#include <thread>
#include <ctime>
#include <cstdio>
#include <sys/statvfs.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <stdexcept>
namespace mf { namespace live {
inline void reconnectActiveTransfer(mega::MegaApi& api,const std::string& cache)
{
    if(!unlink(mf::progress::path(cache,mf::progress::reconnect).c_str()))
        api.retryPendingConnections(false,true);
}
#include "live_file_requests.inc"
// The SDK owns the callback thread. Retain both listener and cancellation
// token until the API has been destroyed, even on a timeout.
class FileTransfer final:public mega::MegaTransferListener {
    std::mutex mutex_;
    std::condition_variable changed_;
    bool done_=false;
    int code_=mf::unknown;
    mega::MegaHandle handle_=mega::INVALID_HANDLE;
    const std::string cache_;
    const std::uint64_t bytes_;
    const bool publish_;
    std::uint64_t current_=0;
    std::chrono::steady_clock::time_point last_{};
public:
    FileTransfer(const std::string& cache,std::uint64_t bytes,bool publish=true):
        cache_(cache),bytes_(bytes),publish_(publish){}
    void onTransferUpdate(mega::MegaApi*,mega::MegaTransfer* transfer)override{
        if(!transfer)return;
        std::lock_guard<std::mutex> lock(mutex_);
        if(done_)return;
        const auto now=std::chrono::steady_clock::now();
        if(now-last_<std::chrono::milliseconds(300))return;
        last_=now;
        const auto transferred=transfer->getTransferredBytes(),total=transfer->getTotalBytes(),speed=transfer->getSpeed();
        if(transferred<0||total<0||speed<0||std::uint64_t(total)!=bytes_||std::uint64_t(transferred)>bytes_)return;
        mf::progress::Sample s;s.bytes=std::uint64_t(transferred);s.total=bytes_;s.speed=std::uint64_t(speed);
        current_=s.bytes;
        if(publish_)mf::progress::publish(cache_,s);
    }
    void onTransferFinish(mega::MegaApi*,mega::MegaTransfer* transfer,mega::MegaError* error)override{
        std::lock_guard<std::mutex> lock(mutex_);
        if(!done_){code_=error?error->getErrorCode():mf::unknown;handle_=transfer?transfer->getNodeHandle():mega::INVALID_HANDLE;done_=true;changed_.notify_one();}
    }
    enum class Outcome { Complete, Cancelled, Failed };
    Outcome wait(mega::MegaApi& api,mega::MegaCancelToken& cancellation,int direction,
                 const std::function<void()>& checkpoint={})
    {
        using Clock = std::chrono::steady_clock;
        const auto marker = cache_ + "/" + mf::progress::cancellation;
        auto limit = Clock::now() + std::chrono::seconds(bytes_ > mf::download::maxBytes ? 3600 : 600);
        const auto pause=cache_+"/"+mf::progress::pauseRequest;
        const auto paused=cache_+"/"+mf::progress::pauseConfirmed;
        bool requested=false,pauseIssued=false,pausePublished=false;
        auto nextCheckpoint=Clock::now();
        std::unique_lock<std::mutex> lock(mutex_);
        while(!done_){
            if(Clock::now()>=limit){
                lock.unlock();
                if(pauseIssued)api.pauseTransfers(false,direction);
                mf::progress::marker(paused,false);
                return Outcome::Failed;
            }
            const bool cancelNow=!requested&&!access(marker.c_str(),F_OK);
            if(cancelNow){
                requested=true;
                limit=std::min(limit,Clock::now()+std::chrono::seconds(25));
            }
            const bool wantPause=!requested&&!access(pause.c_str(),F_OK);
            lock.unlock();
            if(!wantPause&&!requested)reconnectActiveTransfer(api,cache_);
            if(checkpoint&&!requested&&Clock::now()>=nextCheckpoint){
                checkpoint();
                nextCheckpoint=Clock::now()+std::chrono::seconds(3);
            }
            if(wantPause!=pauseIssued){
                api.pauseTransfers(wantPause,direction);
                pauseIssued=wantPause;
            }
            if(cancelNow)cancellation.cancel();
            const bool confirmed=api.areTransfersPaused(direction);
            if(confirmed!=pausePublished&&mf::progress::marker(paused,confirmed))
                pausePublished=confirmed;
            lock.lock();
            changed_.wait_for(lock,std::chrono::milliseconds(200),[this]{return done_;});
        }
        lock.unlock();
        if(pauseIssued)api.pauseTransfers(false,direction);
        mf::progress::marker(paused,false);
        if (code_ == mf::ok) return Outcome::Complete;
        return requested && code_ == mega::MegaError::API_EINCOMPLETE ? Outcome::Cancelled : Outcome::Failed;
    }
    mega::MegaHandle handle(){std::lock_guard<std::mutex> lock(mutex_);return handle_;}
    bool status(std::uint64_t& current,bool& ok){
        std::lock_guard<std::mutex> lock(mutex_);
        ok=done_&&code_==mf::ok;
        current=ok?bytes_:current_;
        return done_;
    }
};
// A successful create callback must also identify the intended new node and
// must not report that the SDK overrode the destination.
class FolderRequest final:public mega::MegaRequestListener {
    std::mutex mutex_;
    std::condition_variable changed_;
    bool done_=false,overridden_=true;
    const bool capturePublicNode_;
    std::unique_ptr<mega::MegaNode> publicNode_;
    int code_=mf::unknown;
    mega::MegaHandle handle_=mega::INVALID_HANDLE;
public:
    explicit FolderRequest(bool capturePublicNode = false) : capturePublicNode_(capturePublicNode) {}
    std::unique_ptr<mega::MegaNode> takePublicNode() {
        std::lock_guard<std::mutex> lock(mutex_);
        return std::move(publicNode_);
    }
    void onRequestFinish(mega::MegaApi*,mega::MegaRequest* request,mega::MegaError* error)override{
        std::lock_guard<std::mutex> lock(mutex_);if(done_)return;
        code_=error?error->getErrorCode():mf::unknown;
        if(request){
            overridden_=request->getFlag();handle_=request->getNodeHandle();
            if(capturePublicNode_ && code_==mf::ok) publicNode_.reset(request->getPublicMegaNode());
        }
        done_=true;changed_.notify_one();
    }
    bool wait(int& code,mega::MegaHandle& handle,bool& overridden){
        std::unique_lock<std::mutex> lock(mutex_);
        if(!changed_.wait_for(lock,std::chrono::seconds(25),[this]{return done_;}))return false;
        code=code_;handle=handle_;overridden=overridden_;return true;
    }
};

class ExportRequest final : public mega::MegaRequestListener {
    std::mutex mutex_;
    std::condition_variable changed_;
    bool done_ = false;
    std::string link_;
public:
    enum class Value { Link, Text, Password };
    explicit ExportRequest(Value value=Value::Link):value_(value){}
private:
    const Value value_;
public:
    void onRequestFinish(mega::MegaApi*, mega::MegaRequest* request, mega::MegaError* error) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (done_) return;
        if (request && error && error->getErrorCode() == mega::MegaError::API_OK) {
            const auto* value=value_==Value::Password?request->getPassword():
                value_==Value::Text?request->getText():request->getLink();
            if(value)link_=value;
        }
        done_ = true;
        changed_.notify_one();
    }

    std::string wait()
    {
        std::unique_lock<std::mutex> lock(mutex_);
        if (!changed_.wait_for(lock,std::chrono::seconds(25),[this] { return done_; })) return {};
        return std::move(link_);
    }
};
class CloudChangeListener final : public mega::MegaGlobalListener {
    std::string marker_;
    std::string treeMarker_;
    bool trackCatchUp_ = false;
public:
    explicit CloudChangeListener(const std::string& root)
        : marker_(mf::progress::path(root,mf::progress::remoteChanges)),
          treeMarker_(mf::progress::path(root,mf::progress::cachedTreeCurrent)) {}
    void trackCachedTree(bool restored) { trackCatchUp_ = restored; }
    void onEvent(mega::MegaApi*, mega::MegaEvent* event) override
    {
        if (trackCatchUp_ && event && event->getType() == mega::MegaEvent::EVENT_NODES_CURRENT)
            mf::progress::marker(treeMarker_, true);
    }
    void onNodesUpdate(mega::MegaApi*,mega::MegaNodeList* nodes) override
    {
        if(!nodes){mf::progress::marker(marker_,true);return;}
        const auto flags=mega::MegaNode::CHANGE_TYPE_NEW|mega::MegaNode::CHANGE_TYPE_REMOVED|
            mega::MegaNode::CHANGE_TYPE_PARENT|mega::MegaNode::CHANGE_TYPE_ATTRIBUTES;
        for(int i=0;i<nodes->size();++i){
            auto* node=nodes->get(i);
            if(node&&(node->getChanges()&flags)){mf::progress::marker(marker_,true);return;}
        }
    }
};

class Live final:public mf::session::BackendWithCache, public mf::drive::Backend {
    std::string root_;
    unsigned generation_=0;
    std::vector<std::unique_ptr<mf::Request>> listeners_;
    std::vector<std::unique_ptr<AccountRequest>> accounts_;
    AccountRequest* pendingAccount_ = nullptr;
    std::chrono::steady_clock::time_point accountDeadline_;
    std::vector<std::unique_ptr<FileTransfer>> transfers_;
    std::vector<std::unique_ptr<FolderRequest>> folders_, versionRequests_;
    std::vector<std::unique_ptr<mega::MegaCancelToken>> cancellations_;
    std::unique_ptr<LiveMegaApi> api_;
    CloudChangeListener changes_;
    bool poisoned_=false;
    bool versioningEnabled(){
        if (versionRequests_.size() >= 128) return false;
        versionRequests_.push_back(std::make_unique<FolderRequest>());
        api_->getFileVersionsOption(versionRequests_.back().get());
        int code = mf::unknown;
        mega::MegaHandle unused = mega::INVALID_HANDLE;
        bool disabled = true;
        if (!versionRequests_.back()->wait(code,unused,disabled)) return false;
        return code == mega::MegaError::API_ENOENT || (code == mf::ok && !disabled);
    }
    std::string rootId_;
    std::unique_ptr<mega::MegaNode> destination(const std::string& folder){
        if(!loggedIn()||!api_->isFilesystemAvailable())return {};
        std::uint64_t id=0;if(!mf::drive::id(folder,&id))return {};
        std::unique_ptr<mega::MegaNode> root(api_->getRootNode()),node(api_->getNodeByHandle(id));
        if(!root||!node||(id!=root->getHandle()&&node->getType()!=mega::MegaNode::TYPE_FOLDER))return {};
        std::set<std::uint64_t> seen;
        for(unsigned depth=0;id!=root->getHandle();++depth){
            if(depth>=256||id==mega::INVALID_HANDLE||!seen.insert(id).second)return {};
            std::unique_ptr<mega::MegaNode> n(api_->getNodeByHandle(id));
            if(!n||n->getType()!=mega::MegaNode::TYPE_FOLDER)return {};
            id=n->getParentHandle();
        }
        return node;
    }
    std::unique_ptr<mega::MegaNode> writableShare(const std::string& folder,bool full=false)
    {
        std::uint64_t id=0;
        if(!loggedIn()||!mf::drive::id(folder,&id)||!mf::views::readableShare(*api_,id))return {};
        std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(id));
        if(!node||node->getType()!=mega::MegaNode::TYPE_FOLDER)return {};
        const auto access=api_->getAccess(node.get());
        if(access!=mega::MegaShare::ACCESS_FULL&&(full||access!=mega::MegaShare::ACCESS_READWRITE))return {};
        return node;
    }
    bool noCollision(mega::MegaNode* parent,const std::string& name){
        std::unique_ptr<mega::MegaNode> existing(api_->getChildNode(parent,name.c_str()));return !existing;
    }
    bool confirmNode(mega::MegaHandle handle,mega::MegaHandle parent,const std::string& name,bool folder,std::uint64_t bytes){
        if(handle==mega::INVALID_HANDLE)return false;
        auto until=std::chrono::steady_clock::now()+std::chrono::seconds(5);
        do {
            if(!loggedIn())return false;
            std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
            if(node&&node->getParentHandle()==parent&&node->getName()&&name==node->getName()&&
                (folder?node->getType()==mega::MegaNode::TYPE_FOLDER:node->getType()==mega::MegaNode::TYPE_FILE&&node->getSize()>=0&&std::uint64_t(node->getSize())==bytes))return true;
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }while(std::chrono::steady_clock::now()<until);
        return false;
    }
    template<class Start> mf::Result call(Start start, std::chrono::seconds timeout = std::chrono::seconds(25)){
        if(!api_||poisoned_||listeners_.size()>=128)return {false,mf::unknown};
        try{
            listeners_.push_back(std::make_unique<mf::Request>());
            start(listeners_.back().get());
            auto result=listeners_.back()->wait(timeout);
            if(!result.completed)poisoned_=true;
            return result;
        }catch(...){poisoned_=true;return {false,mf::unknown};}
    }
public:
    explicit Live(const char* root):root_(root),changes_(root_){}
    ~Live()override{api_.reset();}
    bool fresh()override{
        if(poisoned_||generation_>=3||loggedIn())return false;
        api_.reset();pendingAccount_=nullptr;accounts_.clear();listeners_.clear();transfers_.clear();folders_.clear();versionRequests_.clear();cancellations_.clear();exports_.clear();
        try{
            const auto path=root_+"/sdk-"+std::to_string(++generation_);
            const auto seed=root_+"/resume-node-cache";
            struct stat staged{};
            // The launcher authenticates and stages the cache inside this private RAM directory.
            const bool restored=generation_==1 && !lstat(seed.c_str(),&staged) &&
                S_ISDIR(staged.st_mode) && staged.st_uid==geteuid() && (staged.st_mode&0777)==0700 &&
                !std::rename(seed.c_str(),path.c_str());
            if(!restored && mkdir(path.c_str(),0700))return false;
            mega::MegaApi::setLogToConsole(false);
            mega::MegaApi::setLogLevel(mega::MegaApi::LOG_LEVEL_FATAL);
            api_=std::make_unique<LiveMegaApi>("",path.c_str(),"Newuser Storage M");
            changes_.trackCachedTree(restored);
            api_->addGlobalListener(&changes_);
            api_->setAutoResumeTransfers(false);
            api_->setPublicKeyPinning(true);api_->retrySSLerrors(false);
            api_->setDefaultFilePermissions(0600);api_->setDefaultFolderPermissions(0700);
            if(api_->getDefaultFilePermissions()!=0600||api_->getDefaultFolderPermissions()!=0700)return false;
            return !loggedIn();
        }catch(...){poisoned_=true;return false;}
    }
    bool loggedIn()override{return api_&&!poisoned_&&api_->isLoggedIn()>0;}
    std::string accountIdentity()
    {
        if (!loggedIn()) return {};
        const std::unique_ptr<char[]> handle(api_->getMyUserHandle());
        return handle ? std::string(handle.get()) : std::string();
    }
    mf::account::DetailsState accountDetails(mf::account::Details& out){
        using State = mf::account::DetailsState;
        if (!loggedIn()) return State::Unavailable;
        const auto now = std::chrono::steady_clock::now();
        if (pendingAccount_) {
            const auto state = pendingAccount_->poll(out);
            if (state == State::Pending && now < accountDeadline_) return State::Pending;
            pendingAccount_ = nullptr;
            return state == State::Pending ? State::Unavailable : state;
        }
        if (accounts_.size() >= 16) return State::Unavailable;
        try{
            accounts_.push_back(std::make_unique<AccountRequest>());
            api_->getAccountDetails(accounts_.back().get());
            pendingAccount_ = accounts_.back().get();
            accountDeadline_ = now + std::chrono::seconds(25);
            return State::Pending;
        }catch(...){return State::Unavailable;}
    }
    mf::SessionSecret session()override{return mf::SessionSecret(loggedIn()?api_->dumpSession():nullptr);}
    mf::Result perform(mf::Operation op,const char* a=nullptr,const char* b=nullptr,const char* c=nullptr)override{
        return call([&](mf::Request* r){
            switch(op){
            case mf::Operation::Login: if(!a||!b)throw std::invalid_argument("input");api_->login(a,b,r);break;
            case mf::Operation::Mfa: if(!a||!b||!c)throw std::invalid_argument("input");api_->multiFactorAuthLogin(a,b,c,r);break;
            case mf::Operation::Restore: if(!a)throw std::invalid_argument("input");api_->fastLogin(a,r);break;
            case mf::Operation::Suspend: api_->localLogout(r);break;
            case mf::Operation::Revoke: api_->logout(r);break;
            }
        });
    }
    bool fetch(std::chrono::seconds timeout){
        if(!loggedIn())return false;
        mf::drive::MegaDrive drive(*api_);
        return mf::session::success(call([&](mf::Request* listener){
            if(!drive.requestFetch(*listener))throw std::runtime_error("fetch");
        }, timeout));
    }
    bool list(const std::string& folder,std::size_t offset,mf::drive::Page& page)override{
        if(!loggedIn())return false;
        mf::drive::MegaDrive drive(*api_);return drive.list(folder,offset,page);
    }
    mf::download::Result download(const std::string& folder,const std::string& handle,std::uint64_t bytes,
                                  const std::string& expectedName = {}, bool shared = false){
        if(bytes>mf::download::maxBytes)return mf::download::Result::Refused;
        auto node=verifiedDownload(folder,handle,bytes,expectedName,shared);
        return node?downloadNode(node.get(),bytes):mf::download::Result::Refused;
    }

    mf::download::Result downloadSaved(const mf::drive::Page& page,const std::string& id,
                                       std::uint64_t bytes,const std::string& stage,bool shared,bool resume)
    {
        using mf::download::Result;
        const auto* shown=mf::manage::entry(page,id);
        std::uint64_t handle=0;
        if(!shown||shown->directory||shown->size!=bytes||!mf::drive::id(id,&handle)||
           (resume?!bytes:bytes<=mf::download::maxBytes)||bytes>mf::download::maxSavedBytes)return Result::Refused;
        std::unique_ptr<mega::MegaNode> row(api_->getNodeByHandle(handle));
        if(!row)return Result::Refused;
        const auto parent=mf::drive::handle(row->getParentHandle());
        if(!mf::views::virtualPage(page)&&page.id!=parent)return Result::Refused;
        auto node=verifiedDownload(parent,id,bytes,shown->name,shared);
        if(!node)return Result::Refused;
        return resume?downloadWithCheckpoint(node.get(),bytes,stage):downloadToStage(node.get(),bytes,stage);
    }


    mf::download::Result downloadQueuedSaved(const std::string& folder,const std::string& id,
                                             std::uint64_t bytes,const std::string& stage,const std::string& name,
                                             bool resume=false)
    {
        const auto node=verifiedDownload(folder,id,bytes,name,false);
        if(!node)return mf::download::Result::Refused;
        return resume?downloadWithCheckpoint(node.get(),bytes,stage):downloadToStage(node.get(),bytes,stage);
    }

    bool transferBatch(const std::vector<mf::transferBatch::Item>& items,std::string& results,bool upload)
    {
        struct Entry {
            std::unique_ptr<mega::MegaNode> node;
            int directory=-1;
            std::string path;
            FileTransfer* listener=nullptr;
            mega::MegaCancelToken* token=nullptr;
            ~Entry(){if(directory>=0)close(directory);}
        };
        if(items.size()<2||items.size()>mf::transferBatch::limit||!applyTransferLimit(upload)||
           transfers_.size()+items.size()>256)return false;
        const bool resume=items.front().resume;
        if(resume&&!upload)return downloadCheckpointBatch(items,results);
        results.assign(items.size(),'0');
        std::array<Entry,mf::transferBatch::limit> entries{};
        std::uint64_t total=0,maxSize=0;
        const auto payload=upload?mf::upload::payload:mf::download::payload;
        int first=-1;
        for(std::size_t i=0;i<items.size();++i){
            const auto& item=items[i];
            total+=item.bytes;
            auto& entry=entries[i];
            entry.node=upload?destination(item.folder):verifiedDownload(item.folder,item.id,item.bytes,item.name,false);
            if(!entry.node||(upload&&!noCollision(entry.node.get(),item.name))){entry.node.reset();continue;}
            entry.directory=open(item.stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
            if(!mf::download::privateDirectory(entry.directory)){entry.node.reset();continue;}
            struct stat existing{};
            if(!fstatat(entry.directory,payload,&existing,AT_SYMLINK_NOFOLLOW)||errno!=ENOENT){
                entry.node.reset();continue;
            }
            if(first<0)first=entry.directory;
            entry.path="/proc/self/fd/"+std::to_string(entry.directory)+"/"+payload;
            maxSize=std::max(maxSize,item.bytes);
        }
        struct statvfs space{};
        if(first<0||fstatvfs(first,&space)||!space.f_frsize||
           space.f_bavail<(total+8u*1024u*1024u*items.size()+space.f_frsize-1)/space.f_frsize)return true;
        rlimit previous{};
        if(getrlimit(RLIMIT_FSIZE,&previous))return false;
        const rlimit limit{std::max<std::uint64_t>(maxSize,mf::download::maxBytes),previous.rlim_max};
        if(setrlimit(RLIMIT_FSIZE,&limit))return false;
        const auto cancel=mf::progress::path(root_,mf::progress::cancellation);
        if(upload){
            const auto copying=mf::progress::path(root_,mf::progress::copying);
            if(!mf::progress::marker(copying,true))return false;
            std::uint64_t copied=0;
            auto last=std::chrono::steady_clock::time_point{};
            for(std::size_t i=0;i<items.size();++i){
                auto& entry=entries[i];
                const auto& item=items[i];
                const auto progress=[&](std::uint64_t bytes,std::uint64_t length){
                    const auto now=std::chrono::steady_clock::now();
                    if(bytes==length||now-last>=std::chrono::milliseconds(300)){
                        mf::progress::Sample sample;
                        sample.total=total;sample.bytes=copied+bytes;
                        mf::progress::publish(root_,sample);
                        last=now;
                    }
                    return access(cancel.c_str(),F_OK)!=0;
                };
                const auto split=item.source.rfind('/');
                std::uint64_t bytes=0;
                if(entry.node&&!mf::upload::stageFile(item.source.substr(0,split),item.source.substr(split+1),
                     entry.directory,bytes,mf::download::maxSavedBytes,item.bytes,item.stamp,true,progress,resume))
                    entry.node.reset();
                copied+=item.bytes;
            }
            if(!mf::progress::clearSamples(root_)||!mf::progress::marker(copying,false))return false;
        }
        for(std::size_t i=0;i<items.size();++i){
            auto& entry=entries[i];
            const auto& item=items[i];
            if(!entry.node||!access(cancel.c_str(),F_OK))continue;
            if(upload){
                entry.node=destination(item.folder);
                if(!entry.node||!noCollision(entry.node.get(),item.name))continue;
                if(resume&&!restoreUploadCheckpoint(entry.path,item.bytes,int(i))){
                    for(auto& active:entries)if(active.listener)active.directory=-1;
                    return false;
                }
            }
            transfers_.push_back(std::make_unique<FileTransfer>(root_,items[i].bytes,false));
            cancellations_.emplace_back(mega::MegaCancelToken::createInstance());
            entry.token=cancellations_.back().get();
            if(!entry.token)continue;
            if(upload&&uploadAdmission_&&!uploadAdmission_(i)){
                for(auto& active:entries)if(active.listener)active.directory=-1;
                return false;
            }
            entry.listener=transfers_.back().get();
            if(upload){
                mega::MegaUploadOptions options;
                options.fileName=item.name;
                options.isSourceTemporary=false;
                api_->startUpload(entry.path,entry.node.get(),entry.token,&options,entry.listener);
            }else{
                api_->startDownload(entry.node.get(),entry.path.c_str(),nullptr,nullptr,false,entry.token,
                    mega::MegaTransfer::COLLISION_CHECK_ALWAYSERROR,mega::MegaTransfer::COLLISION_RESOLUTION_NEW_WITH_N,
                    false,entry.listener);
            }
        }
        using Clock=std::chrono::steady_clock;
        auto deadline=Clock::now()+std::chrono::seconds(3600);
        std::uint64_t previousBytes=0;
        auto sampled=Clock::now();
        auto nextCheckpoint=sampled;
        bool cancelling=false;
        for(;;){
            if(!cancelling)reconnectActiveTransfer(*api_,root_);
            bool done=true;
            mf::progress::Sample sample;
            sample.total=total;
            for(std::size_t i=0;i<items.size();++i){
                const auto& entry=entries[i];
                if(!entry.listener)continue;
                bool ok=false;
                std::uint64_t current=0;
                const bool finished=entry.listener->status(current,ok);
                done=done&&finished;
                sample.bytes+=current;
                results[i]=ok?'1':upload&&finished?'2':'0';
            }
            const auto now=Clock::now();
            if(upload&&resume&&!cancelling&&now>=nextCheckpoint){
                for(std::size_t i=0;i<items.size();++i)
                    if(entries[i].listener&&results[i]=='0')saveUploadCheckpoint(entries[i].path,items[i].bytes,int(i));
                nextCheckpoint=now+std::chrono::seconds(3);
            }
            const auto elapsed=std::chrono::duration_cast<std::chrono::milliseconds>(now-sampled).count();
            if(elapsed>0&&sample.bytes>=previousBytes)
                sample.speed=(sample.bytes-previousBytes)*1000/std::uint64_t(elapsed);
            mf::progress::publish(root_,sample);
            previousBytes=sample.bytes;
            sampled=now;
            if(done)break;
            if(!cancelling&&(!access(cancel.c_str(),F_OK)||Clock::now()>=deadline)){
                cancelling=true;
                deadline=Clock::now()+std::chrono::seconds(25);
                for(auto& entry:entries)if(entry.token)entry.token->cancel();
            }else if(cancelling&&Clock::now()>=deadline){
                for(auto& entry:entries)entry.directory=-1;
                return false;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }
        for(std::size_t i=0;i<items.size();++i){
            if(results[i]!='1')continue;
            const auto& entry=entries[i];
            const auto& item=items[i];
            if(upload){
                if(!confirmNode(entry.listener->handle(),entry.node->getHandle(),item.name,false,item.bytes))
                    return false;
            }else{
                const int fd=openat(entry.directory,payload,O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
                if(!mf::download::checkedFile(fd,item.bytes,mf::download::maxSavedBytes))results[i]='0';
                if(fd>=0)close(fd);
            }
        }
        return setrlimit(RLIMIT_FSIZE,&previous)==0;
    }

private:
    mf::download::Result downloadToStage(mega::MegaNode* node,std::uint64_t bytes,const std::string& stage)
    {
        using mf::download::Result;
        if(!mf::download::stagePath(stage)||bytes<=mf::download::maxBytes||bytes>mf::download::maxSavedBytes)
            return Result::Refused;
        int dir=open(stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        const auto closeDir=[](int* fd){if(*fd>=0)close(*fd);};
        const std::unique_ptr<int,decltype(closeDir)> directoryGuard(&dir,closeDir);
        struct statvfs space{};
        if(!mf::download::privateDirectory(dir)||fstatvfs(dir,&space)||!space.f_frsize||
           space.f_bavail<(bytes+8u*1024u*1024u+space.f_frsize-1)/space.f_frsize)return Result::Refused;
        // Anchor SDK writes to the directory descriptor. Keep the higher
        // process limit scoped to this download and restore it before reading commands.
        const auto path="/proc/self/fd/"+std::to_string(dir)+"/"+mf::download::payload;
        rlimit previous{};
        if(getrlimit(RLIMIT_FSIZE,&previous))return Result::Refused;
        const rlimit limit{bytes,previous.rlim_max};
        if(setrlimit(RLIMIT_FSIZE,&limit))return Result::Refused;
        const auto result=downloadNode(node,bytes,path,mf::download::maxSavedBytes);
        return setrlimit(RLIMIT_FSIZE,&previous)==0?result:Result::Fatal;
    }

    std::unique_ptr<mega::MegaNode> verifiedDownload(const std::string& folder,const std::string& handle,
                                                    std::uint64_t bytes,const std::string& expectedName,bool shared)
    {
        std::uint64_t parent=0,requested=0;
        if(!loggedIn()||!api_->isFilesystemAvailable()||
           !mf::drive::id(folder,&parent)||!mf::drive::id(handle,&requested))return {};
        std::unique_ptr<mega::MegaNode> root(api_->getRootNode()),node(api_->getNodeByHandle(requested));
        if(!root||!node||node->getType()!=mega::MegaNode::TYPE_FILE||node->getParentHandle()!=parent||
           node->getSize()<0||std::uint64_t(node->getSize())!=bytes)return {};
        if(!expectedName.empty()&&(!node->getName()||expectedName!=node->getName()))return {};
        if(shared?!mf::views::readableShare(*api_,requested):
                  !mf::views::inCloud(*api_,parent,root->getHandle()))return {};
        return node;
    }

    bool applyTransferLimit(bool upload)
    {
        std::uint64_t down=0,up=0;
        if(!mf::progress::bandwidth(mf::progress::path(root_,mf::progress::limits),down,up))return false;
        auto& current=upload?currentUploadKiB_:currentDownloadKiB_;
        const auto requested=upload?up:down;
        if(current==requested)return true;
        const auto bytes=static_cast<long long>(1024*requested);
        if(!(upload?api_->setMaxUploadSpeed(bytes):api_->setMaxDownloadSpeed(bytes)))return false;
        current=requested;
        return true;
    }

    std::uint64_t currentDownloadKiB_=0,currentUploadKiB_=0;

    mf::download::Result downloadNode(mega::MegaNode* node,std::uint64_t bytes)
    {
        using mf::download::Result;
        struct statvfs fs{};
        if(bytes>mf::download::maxBytes||statvfs(root_.c_str(),&fs)||!fs.f_frsize||
           fs.f_bavail<(2*bytes+8u*1024u*1024u+fs.f_frsize-1)/fs.f_frsize)return Result::Refused;
        return downloadNode(node,bytes,root_+"/"+mf::download::payload,mf::download::maxBytes);
    }

    mf::download::Result downloadNode(mega::MegaNode* node,std::uint64_t bytes,
                                      const std::string& path,std::uint64_t limit)
    {
        using mf::download::Result;
        if(!loggedIn()||!node||bytes>limit||transfers_.size()>=256||!applyTransferLimit(false))return Result::Refused;
        struct stat st{};
        if(!lstat(path.c_str(),&st)||errno!=ENOENT)return Result::Refused;
        // Bound individual SDK writes even if the remote size changes during transfer.
        // The limit is applied by the process entry point before credentials arrive.
        try{
            transfers_.push_back(std::make_unique<FileTransfer>(root_,bytes));
            cancellations_.emplace_back(mega::MegaCancelToken::createInstance());
            if(!cancellations_.back())return Result::Fatal;
            api_->startDownload(node,path.c_str(),nullptr,nullptr,false,cancellations_.back().get(),
                mega::MegaTransfer::COLLISION_CHECK_ALWAYSERROR,mega::MegaTransfer::COLLISION_RESOLUTION_NEW_WITH_N,false,transfers_.back().get());
            const auto outcome = transfers_.back()->wait(*api_,*cancellations_.back(),mega::MegaTransfer::TYPE_DOWNLOAD);
            if (outcome == FileTransfer::Outcome::Cancelled) {
                if (unlink(path.c_str()) && errno != ENOENT) return Result::Fatal;
                return Result::Refused;
            }
            if (outcome != FileTransfer::Outcome::Complete) {
                cancellations_.back()->cancel(); poisoned_ = true; return Result::Fatal;
            }
            int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
            bool valid=mf::download::checkedFile(fd,bytes,limit);if(fd>=0)close(fd);
            return valid?Result::Complete:Result::Fatal;
        }catch(...){poisoned_=true;return Result::Fatal;}
    }

public:
    mf::download::Result upload(const std::string& folder,const std::string& name,std::uint64_t bytes,
                                const std::string& replacing = "-", std::string* resultId = nullptr,bool shared=false){
        using mf::download::Result;
        if(!mf::upload::name(name)||bytes>mf::download::maxBytes||transfers_.size()>=256)return Result::Refused;
        try{
            auto parent=shared?writableShare(folder):destination(folder);
            if (!parent) return Result::Refused;
            if (replacing == "-") {
                if (!noCollision(parent.get(),name)) return Result::Refused;
            } else {
                if (!versioningEnabled()) return Result::Refused;
                std::unique_ptr<mega::MegaNode> existing(api_->getChildNode(parent.get(),name.c_str()));
                if (!existing || existing->getType()!=mega::MegaNode::TYPE_FILE ||
                    mf::drive::handle(existing->getHandle())!=replacing) return Result::Refused;
            }
            const auto path=root_+"/"+mf::upload::payload;
            int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
            bool valid=mf::download::checkedFile(fd,bytes);if(fd>=0)close(fd);
            if(!valid)return Result::Refused;
            return uploadSnapshot(parent.get(),name,bytes,path,replacing,resultId);
        }catch(...){poisoned_=true;return Result::Fatal;}
    }

    mf::download::Result writeBackEdit(const mf::mirror::Request& request)
    {
        using mf::download::Result;
        std::uint64_t handle=0;
        if(!loggedIn()||!mf::drive::id(request.item,&handle))return Result::Refused;
        const std::unique_ptr<mega::MegaNode> original(api_->getNodeByHandle(handle));
        if(!original||original->getType()!=mega::MegaNode::TYPE_FILE||!original->getName()||
           request.name!=original->getName())return Result::Refused;
        const auto parent=mf::drive::handle(original->getParentHandle());
        if(request.source.empty()) return upload(parent,request.name,request.bytes,request.item);
        return uploadLarge(parent,request.name,request.bytes,request.source,request.stage,request.stamp,false,request.item);
    }

    mf::download::Result uploadSyncLarge(const mf::mirror::Request& request,std::string* resultId)
    {
        return uploadLarge(request.folder,request.name,request.bytes,request.source,request.stage,
                           request.stamp,false,request.item,resultId,request.resume);
    }

    mf::download::Result uploadLarge(const std::string& folder,const std::string& name,std::uint64_t bytes,
                                     const std::string& source,const std::string& stage,const std::string& stamp,
                                     bool shared,const std::string& replacing="-",std::string* resultId=nullptr,
                                     bool resume=false)
    {
        using mf::download::Result;
        const auto parent=shared?writableShare(folder):destination(folder);
        if(!parent||!mf::upload::name(name)||!syncUploadDestination(parent.get(),name,replacing)||
           !mf::download::stagePath(stage,mf::upload::stagePrefix)||
           (resume?!bytes:bytes<=mf::download::maxBytes)||bytes>mf::download::maxSavedBytes)return Result::Refused;
        int dir=open(stage.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);
        const auto closeDir=[](int* fd){if(*fd>=0)close(*fd);};
        const std::unique_ptr<int,decltype(closeDir)> directoryGuard(&dir,closeDir);
        if(!mf::download::privateDirectory(dir))return Result::Refused;
        rlimit previous{};
        if(getrlimit(RLIMIT_FSIZE,&previous))return Result::Refused;
        const rlimit limit{bytes,previous.rlim_max};
        if(setrlimit(RLIMIT_FSIZE,&limit))return Result::Refused;

        const auto copying=mf::progress::path(root_,mf::progress::copying);
        const auto cancel=mf::progress::path(root_,mf::progress::cancellation);
        const auto pause=mf::progress::path(root_,mf::progress::pauseRequest);
        const auto paused=mf::progress::path(root_,mf::progress::pauseConfirmed);
        auto last=std::chrono::steady_clock::time_point{};
        const auto progress=[&](std::uint64_t done,std::uint64_t total){
            const auto now=std::chrono::steady_clock::now();
            if(!done||done==total||now-last>=std::chrono::milliseconds(300)){
                mf::progress::Sample sample;
                sample.bytes=done;
                sample.total=total;
                mf::progress::publish(root_,sample);
                last=now;
            }
            if(!access(pause.c_str(),F_OK)&&access(cancel.c_str(),F_OK)){
                mf::progress::marker(paused,true);
                while(!access(pause.c_str(),F_OK)&&access(cancel.c_str(),F_OK))
                    std::this_thread::sleep_for(std::chrono::milliseconds(150));
                mf::progress::marker(paused,false);
            }
            return access(cancel.c_str(),F_OK)!=0;
        };
        const auto split=source.rfind('/');
        std::uint64_t staged=0;
        const auto prepared=split!=std::string::npos&&split>0&&
            mf::upload::stageFile(source.substr(0,split),source.substr(split+1),dir,staged,
                                  mf::download::maxSavedBytes,bytes,stamp,true,progress,resume);
        const bool restored=!setrlimit(RLIMIT_FSIZE,&previous);
        const bool cleared=mf::progress::clearSamples(root_)&&mf::progress::marker(copying,false);
        if(!restored||!cleared)return Result::Fatal;
        const auto current=shared?writableShare(folder):destination(folder);
        if(!prepared||staged!=bytes||!current||!syncUploadDestination(current.get(),name,replacing)||!access(cancel.c_str(),F_OK))
            return Result::Refused;
        const auto path="/proc/self/fd/"+std::to_string(dir)+"/"+mf::upload::payload;
        const auto result=uploadSnapshot(current.get(),name,bytes,path,replacing,resultId,resume);
        // Keep the staging descriptor valid until process exit if the SDK
        // has not confirmed transfer completion.
        if(result==Result::Fatal)dir=-1;
        return result;
    }

private:
#include "live_upload_checkpoint.inc"
    std::function<bool(std::size_t)> uploadAdmission_;
    bool syncUploadDestination(mega::MegaNode* parent,const std::string& name,const std::string& replacing)
    {
        if(replacing=="-")return noCollision(parent,name);
        if(!versioningEnabled())return false;
        const std::unique_ptr<mega::MegaNode> existing(api_->getChildNode(parent,name.c_str()));
        return existing&&existing->getType()==mega::MegaNode::TYPE_FILE&&
            mf::drive::handle(existing->getHandle())==replacing;
    }

    mf::download::Result uploadSnapshot(mega::MegaNode* parent,const std::string& name,std::uint64_t bytes,
                                       const std::string& path,const std::string& replacing,std::string* resultId,
                                       bool resume=false)
    {
        using mf::download::Result;
        if(transfers_.size()>=256||!applyTransferLimit(true))return Result::Refused;
        try{
            if(resume&&!restoreUploadCheckpoint(path,bytes))return Result::Fatal;
            transfers_.push_back(std::make_unique<FileTransfer>(root_,bytes));
            cancellations_.emplace_back(mega::MegaCancelToken::createInstance());
            if(!cancellations_.back())return Result::Fatal;
            mega::MegaUploadOptions options;options.fileName=name;
            // SDK must never delete the source; the GUI owns the staged copy.
            options.isSourceTemporary=false;
            if(uploadAdmission_&&!uploadAdmission_(0))return Result::Fatal;
            api_->startUpload(path,parent,cancellations_.back().get(),&options,transfers_.back().get());
            const auto checkpoint=resume?std::function<void()>([&]{saveUploadCheckpoint(path,bytes);}):
                std::function<void()>();
            const auto outcome = transfers_.back()->wait(*api_,*cancellations_.back(),mega::MegaTransfer::TYPE_UPLOAD,checkpoint);
            if (outcome == FileTransfer::Outcome::Cancelled) return Result::Refused;
            if (outcome != FileTransfer::Outcome::Complete) {
                cancellations_.back()->cancel(); poisoned_ = true; return Result::Fatal;
            }
            const auto handle = transfers_.back()->handle();
            if (!confirmNode(handle,parent->getHandle(),name,false,bytes) ||
                (replacing != "-" && mf::drive::handle(handle) == replacing)) return Result::Fatal;
            if (resultId) *resultId = mf::drive::handle(handle);
            return Result::Complete;
        }catch(...){poisoned_=true;return Result::Fatal;}
    }

public:
    void setUploadAdmission(std::function<bool(std::size_t)> admission){uploadAdmission_=std::move(admission);}

    bool checkQueuedUpload(const std::string& folder,const std::string& name,std::uint64_t bytes,
                           const std::string& path,const std::string& stamp)
    {
#ifdef DRIVEFISH_VERIFY_RESUME
        const auto parent=destination(folder);
        if(!parent)return false;
        const std::unique_ptr<mega::MegaNodeList> nodes(api_->getChildren(parent.get()));
        if(!nodes)return false;
        int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK);
        const auto closeFd=[](int* value){if(*value>=0)close(*value);};
        const std::unique_ptr<int,decltype(closeFd)> guard(&fd,closeFd);
        struct stat before{},after{};
        if(!mf::upload::sourceFile(fd,before,mf::download::maxSavedBytes)||
           std::uint64_t(before.st_size)!=bytes||mf::upload::sourceStamp(before)!=stamp)return false;
        unsigned candidates=0;
        for(int i=0;i<nodes->size();++i){
            auto* node=nodes->get(i);
            if(!node||node->getType()!=mega::MegaNode::TYPE_FILE||node->getParentHandle()!=parent->getHandle()||
               !node->getName()||name!=node->getName()||node->getSize()<0||std::uint64_t(node->getSize())!=bytes)continue;
            if(++candidates>4)return false;
            if((!bytes||matchesNodeContents(node,fd,before))&&!fstat(fd,&after)&&
               mf::upload::sameSource(before,after)&&confirmNode(node->getHandle(),parent->getHandle(),name,false,bytes))return true;
        }
        return false;
#else
        static_cast<void>(folder);
        static_cast<void>(name);
        static_cast<void>(bytes);
        static_cast<void>(path);
        static_cast<void>(stamp);
        return false;
#endif
    }

    mf::download::Result makeFolder(const std::string& folder,const std::string& name,std::string* resultId = nullptr,bool shared=false){
        using mf::download::Result;
        if(!mf::upload::name(name)||folders_.size()>=(resultId?256u:16u))return Result::Refused;
        try{
            auto parent=shared?writableShare(folder):destination(folder);if(!parent||!noCollision(parent.get(),name))return Result::Refused;
            folders_.push_back(std::make_unique<FolderRequest>());
            api_->createFolder(name.c_str(),parent.get(),folders_.back().get());
            int code=mf::unknown;mega::MegaHandle handle=mega::INVALID_HANDLE;bool overridden=true;
            if(!folders_.back()->wait(code,handle,overridden)){poisoned_=true;return Result::Fatal;}
            if(code==mega::MegaError::API_EEXIST)return Result::Refused;
            if(code!=mf::ok||overridden)return Result::Fatal;
            if (!confirmNode(handle,parent->getHandle(),name,true,0)) return Result::Fatal;
            if (resultId) *resultId = mf::drive::handle(handle);
            return Result::Complete;
        }catch(...){poisoned_=true;return Result::Fatal;}
    }
    std::string sharedMoveRoot(const std::string& folder)
    {
        auto current=writableShare(folder,true);
        for(unsigned depth=0;current&&depth<256;++depth){
            if(current->isInShare())return mf::drive::handle(current->getHandle());
            current.reset(api_->getNodeByHandle(current->getParentHandle()));
        }
        return {};
    }

    mf::download::Result manageShared(const mf::drive::Page& page,const std::string& folder,
                                      const mf::manage::Command& command,bool widerMove=false)
    {
        using mf::download::Result;
        const auto parent=writableShare(folder,true);
        const auto* shown=mf::manage::entry(page,command.source);
        std::uint64_t handle=0;
        using mf::manage::Action;
        if(!parent||!shown||!mf::drive::id(command.source,&handle))return Result::Refused;
        const std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
        if(!mf::views::matches(node.get(),*shown)||node->getParentHandle()!=parent->getHandle()||
           api_->getAccess(node.get())!=mega::MegaShare::ACCESS_FULL)return Result::Refused;
        if(command.action==Action::Trash){
            const auto result=cloudResult(call([&](mf::Request* listener){api_->remove(node.get(),listener);}));
            if(result!=Result::Complete)return result;
            return confirmRubbishChange(mega::INVALID_HANDLE,handle);
        }
        if(command.action==Action::Rename){
            if(!mf::upload::name(command.argument)||!noCollision(parent.get(),command.argument))return Result::Refused;
            const auto result=cloudResult(call([&](mf::Request* listener){
                api_->renameNode(node.get(),command.argument.c_str(),listener);
            }));
            if(result!=Result::Complete)return result;
            return confirmNode(handle,parent->getHandle(),command.argument,shown->directory,shown->size)?
                Result::Complete:Result::Fatal;
        }
        if(command.action!=Action::Move || command.argument==command.source || folders_.size()>=256)
            return Result::Refused;
        const auto target=writableShare(command.argument,true);
        if(!target||target->getHandle()==parent->getHandle()||!noCollision(target.get(),shown->name))
            return Result::Refused;
        if(widerMove){
            const auto root=sharedMoveRoot(folder);
            std::uint64_t rootHandle=0;
            if(!mf::drive::id(root,&rootHandle)||sharedMoveRoot(command.argument)!=root||!mf::views::inCloud(*api_,target->getHandle(),rootHandle)||
               (shown->directory&&mf::views::inCloud(*api_,target->getHandle(),handle)))return Result::Refused;
        }else if(target->getParentHandle()!=parent->getHandle())return Result::Refused;
        folders_.push_back(std::make_unique<FolderRequest>());
        api_->moveNode(node.get(),target.get(),shown->name.c_str(),folders_.back().get());
        int code=mf::unknown;mega::MegaHandle returned=mega::INVALID_HANDLE;bool overridden=true;
        if(!folders_.back()->wait(code,returned,overridden)){poisoned_=true;return Result::Fatal;}
        if(code!=mf::ok)return code==mega::MegaError::API_EEXIST?Result::Refused:Result::Fatal;
        return !overridden&&returned==handle&&confirmNode(handle,target->getHandle(),shown->name,shown->directory,shown->size)?
            Result::Complete:Result::Fatal;
    }
#include "live_management.inc"
#include "live_sharing.inc"
#include "live_cloud_actions.inc"
#include "live_albums.inc"
#include "live_activity.inc"
#include "live_media.inc"
#include "live_request_actions.inc"
#include "live_sessions.inc"
#include "live_devices.inc"
#include "live_security.inc"
};

}}
