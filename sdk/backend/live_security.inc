    bool twoFactorEnabled(bool& enabled)
    {
        if (!loggedIn() || folders_.size()>=256) return false;
        const std::unique_ptr<char[]> email(api_->getMyEmail());
        if (!email || !mf::cloud::shareEmail(email.get())) return false;
        folders_.push_back(std::make_unique<FolderRequest>());
        api_->multiFactorAuthCheck(email.get(),folders_.back().get());
        int code=mf::unknown;
        mega::MegaHandle unused=mega::INVALID_HANDLE;
        return folders_.back()->wait(code,unused,enabled) && code==mf::ok;
    }

    std::string twoFactorSetup()
    {
        if (!loggedIn() || exports_.size()>=32) return {};
        bool enabled=false;
        if (!twoFactorEnabled(enabled) || enabled) return {};
        exports_.push_back(std::make_unique<ExportRequest>(ExportRequest::Value::Text));
        api_->multiFactorAuthGetCode(exports_.back().get());
        auto seed=exports_.back()->wait();
        if (!mf::cloud::twoFactorSeed(seed)) return {};
        return seed;
    }

    mf::download::Result setTwoFactor(bool enable,const char* code)
    {
        if (!loggedIn()) return mf::download::Result::Refused;
        return cloudResult(call([&](mf::Request* listener){
            if (enable) api_->multiFactorAuthEnable(code,listener);
            else api_->multiFactorAuthDisable(code,listener);
        }));
    }

    mf::download::Result changeAccountPassword(const char* oldPassword,const char* newPassword,const char* pin)
    {
        if (!loggedIn()) return mf::download::Result::Refused;
        return cloudResult(call([&](mf::Request* listener){
            if (*pin) api_->multiFactorAuthChangePassword(oldPassword,newPassword,pin,listener);
            else api_->changePassword(oldPassword,newPassword,listener);
        }));
    }
    mf::download::Result createNewAccount(const char* email,const char* password,const char* first,const char* last)
    {
        using mf::download::Result;
        if(loggedIn()||!mf::cloud::shareEmail(email))return Result::Refused;
        const auto result=cloudResult(call([&](mf::Request* listener){
            api_->createAccount(email,password,first,last,listener);
        }));
        // A pending signup needs no retained session. Its confirmation arrives by email.
        if(result!=Result::Complete||!loggedIn())return result;
        if(!mf::session::success(perform(mf::Operation::Suspend))||
           !mf::session::awaitState(*this,false,std::chrono::seconds(5)))return Result::Fatal;
        return result;
    }

    mf::download::Result confirmNewAccount(const char* link)
    {
        if(loggedIn())return mf::download::Result::Refused;
        return cloudResult(call([&](mf::Request* listener){api_->confirmAccount(link,listener);}));
    }

    mf::download::Result sendRecoveryEmail(const char* email)
    {
        if(loggedIn()||!mf::cloud::shareEmail(email))return mf::download::Result::Refused;
        return cloudResult(call([&](mf::Request* listener){api_->resetPassword(email,true,listener);}));
    }

    mf::download::Result recoverWithKey(const char* link,const char* key,const char* password)
    {
        using mf::download::Result;
        if(loggedIn()||folders_.size()>=256)return Result::Refused;
        folders_.push_back(std::make_unique<FolderRequest>());
        api_->queryResetPasswordLink(link,folders_.back().get());
        int code=mf::unknown;
        mega::MegaHandle unused=mega::INVALID_HANDLE;
        bool wantsKey=false;
        if(!folders_.back()->wait(code,unused,wantsKey)){poisoned_=true;return Result::Fatal;}
        if(code!=mf::ok||!wantsKey)return Result::Refused;
        const auto checked=cloudResult(call([&](mf::Request* listener){api_->checkRecoveryKey(link,key,listener);}));
        if(checked!=Result::Complete)return checked;
        return cloudResult(call([&](mf::Request* listener){api_->confirmResetPassword(link,password,key,listener);}));
    }
    class PlansRequest final : public mega::MegaRequestListener {
        std::mutex mutex_;
        std::condition_variable ready_;
        bool finished_=false,ok_=false;
        std::vector<mf::plans::Plan> rows_;
    public:
        void onRequestFinish(mega::MegaApi*,mega::MegaRequest* request,mega::MegaError* error) override
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if(finished_)return;
            if(request&&error&&error->getErrorCode()==mega::MegaError::API_OK){
                const std::unique_ptr<mega::MegaPricing> prices(request->getPricing());
                const std::unique_ptr<mega::MegaCurrency> currency(request->getCurrency());
                if(prices&&currency&&currency->getCurrencyName()&&mf::plans::currency(currency->getCurrencyName())){
                    for(int i=0;i<prices->getNumProducts()&&rows_.size()<mf::plans::limit;++i){
                        const auto plan=prices->getProLevel(i),months=prices->getMonths(i);
                        const auto price=prices->getAmount(i),storage=prices->getGBStorage(i);
                        if(plan<0||plan>1024||months<1||months>120||price<0)continue;
                        rows_.push_back({std::uint64_t(plan),std::uint64_t(months),std::uint64_t(price),
                            std::uint64_t(std::max(0,storage)),currency->getCurrencyName()});
                    }
                    ok_=true;
                }
            }
            finished_=true;ready_.notify_one();
        }
        bool wait(std::vector<mf::plans::Plan>& rows)
        {
            std::unique_lock<std::mutex> lock(mutex_);
            if(!ready_.wait_for(lock,std::chrono::seconds(25),[this]{return finished_;})||!ok_)return false;
            rows=std::move(rows_);return true;
        }
    };
    std::vector<std::unique_ptr<PlansRequest>> plansRequests_;

    bool listPlans(std::vector<mf::plans::Plan>& rows)
    {
        if(!loggedIn()||plansRequests_.size()>=32)return false;
        plansRequests_.push_back(std::make_unique<PlansRequest>());
        api_->getPricing(plansRequests_.back().get());
        return plansRequests_.back()->wait(rows);
    }
