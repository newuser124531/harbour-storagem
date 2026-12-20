#ifdef DRIVEFISH_FILE_REQUESTS
// Request-specific MEGA commands used by the official web client. They run
// on the SDK thread and use its authenticated, pinned HTTPS connection.
class FileRequestResult {
    std::mutex mutex_;
    std::condition_variable changed_;
    bool finished_=false;
    int error_=mega::API_EINTERNAL;
    mf::fileRequest::Receipt receipt_;
    bool current_=false;
public:
    std::vector<mf::fileRequest::Receipt> rows;
    mf::fileRequest::Settings settings;
    mega::MegaHandle folder=mega::INVALID_HANDLE;
    void finish(int error,const mf::fileRequest::Receipt& receipt={},bool current=false){
        std::lock_guard<std::mutex> lock(mutex_);
        error_=error;receipt_=receipt;current_=current;finished_=true;
        changed_.notify_one();
    }
    bool wait(int& error,mf::fileRequest::Receipt& receipt,bool& current){
        std::unique_lock<std::mutex> lock(mutex_);
        if(!changed_.wait_for(lock,std::chrono::seconds(30),[this]{return finished_;}))return false;
        error=error_;receipt=receipt_;current=current_;return true;
    }
};

class FileRequestCommand final:public mega::Command {
public:
    enum class Action { Create, List, Stop, Details, Update, FindFolder };
    FileRequestCommand(Action action,mega::MegaHandle folder,mf::fileRequest::Receipt expected,
                       const std::string& title,const std::string& description,const std::string& name,
                       const std::string& email,std::shared_ptr<FileRequestResult> result,
                       const mf::fileRequest::Settings& settings={}):
        action_(action),expected_(std::move(expected)),result_(std::move(result))
    {
        if(action==Action::List){cmd("pl");return;}
        if(action==Action::Details){cmd("pg");arg("p",expected_.page.c_str());return;}
        if(action==Action::FindFolder){
            cmd("f");
            arg("c",m_off_t(1));
            arg("r",m_off_t(1));
            batchSeparately=true;
            return;
        }
        mSeqtagArray=true;
        if(action==Action::Update){
            cmd("ps");
            arg("p",expected_.page.c_str());
            beginobject("d");
            argument("name",settings.name);
            argument("email",email);
            argument("msg",settings.title);
            argument("description",settings.description);
            arg("f",m_off_t(settings.filesOnly?1:0));
            endobject();
            arg("mfs",m_off_t(settings.bytes));
            arg("ets",m_off_t(settings.expiry));
            return;
        }
        cmd("ul");
        arg("n",reinterpret_cast<const mega::byte*>(&folder),std::size_t(mega::MegaClient::NODEHANDLE));
        arg("d",m_off_t(action==Action::Stop?1:0));
        if(action==Action::Create){
            arg("s",m_off_t(2));
            beginobject("data");
            argument("name",name);
            argument("email",email);
            argument("msg",title);
            argument("description",description);
            endobject();
        }
    }

    bool procresult(Result response,mega::JSON& json)override
    {
        if(response.wasErrorOrOK()){
            result_->finish(int(mega::error(response.errorOrOK())));
            return true;
        }
        if(action_==Action::Details&&response.hasJsonObject())return processDetails(json);
        if(action_==Action::FindFolder&&response.hasJsonObject())return findFolder(json);
        if(!response.hasJsonArray()){
            result_->finish(mega::API_EINTERNAL);
            return false;
        }
        if(action_==Action::Create){
            mf::fileRequest::Receipt receipt;
            if(!json.storeobject(&receipt.upload)||!json.storeobject(&receipt.page)||!receipt.valid()){
                result_->finish(mega::API_EINTERNAL);
                return false;
            }
            result_->finish(mega::API_OK,receipt);
            return true;
        }
        if(action_!=Action::List){
            result_->finish(mega::API_EINTERNAL);
            return false;
        }
        bool current=false;
        while(json.enterobject()){
            std::string page,upload;
            std::uint64_t state=0;
            for(;;){
                const auto key=json.getname();
                if(key.empty())break;
                std::string value;
                if(!json.storeobject(&value)){
                    result_->finish(mega::API_EINTERNAL);
                    return false;
                }
                if(key=="p")page=std::move(value);
                if(key=="ph")upload=std::move(value);
                if(key=="s"&&!mf::drive::number(value,255,state)){
                    result_->finish(mega::API_EINTERNAL);
                    return false;
                }
            }
            if(!json.leaveobject()){
                result_->finish(mega::API_EINTERNAL);
                return false;
            }
            const mf::fileRequest::Receipt receipt{std::move(page),std::move(upload)};
            if(state==2&&receipt.valid()){
                if(receipt==expected_)current=true;
                if(result_->rows.size()<mf::fileRequest::limit)result_->rows.push_back(receipt);
            }
        }
        result_->finish(mega::API_OK,{},current);
        return true;
    }

private:
    bool findFolder(mega::JSON& json)
    {
        mega::MegaHandle found=mega::INVALID_HANDLE;
        for(;;){
            const auto key=json.getname();
            if(key.empty())break;
            if(key!="uph"){
                if(!json.skipnullvalue()&&!json.storeobject())return detailsFailure();
                continue;
            }
            if(!json.enterarray())return detailsFailure();
            while(json.enterobject()){
                std::string publicHandle;
                mega::MegaHandle folder=mega::INVALID_HANDLE;
                for(;;){
                    const auto field=json.getname();
                    if(field.empty())break;
                    if(field=="h")folder=json.gethandle(mega::MegaClient::NODEHANDLE);
                    else if(field=="ph"){
                        if(!json.storeobject(&publicHandle))return detailsFailure();
                    }else if(!json.skipnullvalue()&&!json.storeobject())return detailsFailure();
                }
                if(!json.leaveobject())return detailsFailure();
                if(publicHandle!=expected_.upload)continue;
                if(folder==mega::INVALID_HANDLE||found!=mega::INVALID_HANDLE)return detailsFailure();
                found=folder;
            }
            if(!json.leavearray())return detailsFailure();
        }
        result_->folder=found;
        result_->finish(found==mega::INVALID_HANDLE?mega::API_ENOENT:mega::API_OK);
        return true;
    }

    bool processDetails(mega::JSON& json)
    {
        mf::fileRequest::Receipt receipt;
        mf::fileRequest::Settings settings;
        std::uint64_t state=0;
        for(;;){
            const auto key=json.getname();
            if(key.empty())break;
            if(key=="d"){
                if(!json.enterobject())return detailsFailure();
                for(;;){
                    const auto name=json.getname();
                    if(name.empty())break;
                    std::string value;
                    if(!json.storeobject(&value))return detailsFailure();
                    if(name=="f"){settings.filesOnly=value=="1";continue;}
                    if(name!="msg"&&name!="description"&&name!="name")continue;
                    mega::JSON::unescape(&value);
                    if(name=="msg")settings.title=std::move(value);
                    if(name=="description")settings.description=std::move(value);
                    if(name=="name")settings.name=std::move(value);
                }
                if(!json.leaveobject())return detailsFailure();
                continue;
            }
            std::string value;
            if(!json.storeobject(&value))return detailsFailure();
            if(key=="p")receipt.page=std::move(value);
            if(key=="ph")receipt.upload=std::move(value);
            if(key=="s"&&!mf::drive::number(value,255,state))return detailsFailure();
            if(key=="mfs"&&!mf::drive::number(value,mf::fileRequest::maxFileSize,settings.bytes))return detailsFailure();
            if(key=="ets"&&!mf::drive::number(value,mf::fileRequest::maxExpiry,settings.expiry))return detailsFailure();
        }
        if(!(receipt==expected_)||state!=2){
            result_->finish(mega::API_ENOENT);
            return true;
        }
        result_->settings=std::move(settings);
        result_->finish(mega::API_OK);
        return true;
    }

    bool detailsFailure(){result_->finish(mega::API_EINTERNAL);return false;}

    void argument(const char* key,const std::string& value){
        const auto escaped=mega::JSON::escape(value.data(),value.size());
        arg(key,escaped.c_str());
    }

    const Action action_;
    const mf::fileRequest::Receipt expected_;
    const std::shared_ptr<FileRequestResult> result_;
};

class LiveMegaApi final:public mega::MegaApi {
public:
    using mega::MegaApi::MegaApi;
    bool onClient(std::function<void(mega::MegaClient&)> action)
    {
        auto* client=pImpl?pImpl->getMegaClient():nullptr;
        if(!client)return false;
        pImpl->executeOnThreadForTesting(std::make_shared<mega::ExecuteOnce>(
            [client,action=std::move(action)]{action(*client);}));
        return true;
    }
    bool submitFileRequest(std::unique_ptr<FileRequestCommand> command)
    {
        // The pinned SDK owns both the queued closure and the transmitted command.
        auto queued=std::make_shared<std::unique_ptr<FileRequestCommand>>(std::move(command));
        return onClient([queued](mega::MegaClient& client){client.queueCommand(queued->release());});
    }
};
#else
using LiveMegaApi=mega::MegaApi;
#endif
