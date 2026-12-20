#pragma once
#include "../live-next/account_wire.h"
#include <megaapi.h>
#include <mutex>
#include <condition_variable>
#include <memory>
#include <chrono>
namespace mf { namespace live {
class AccountRequest final:public mega::MegaRequestListener {
    std::mutex mutex_;
    std::condition_variable condition_;
    bool done_=false,ok_=false;
    mf::account::Details details_;
public:
    void onRequestFinish(mega::MegaApi* api,mega::MegaRequest* req,mega::MegaError* error)override{
        std::lock_guard<std::mutex> guard(mutex_);if(done_)return;
        if(api&&req&&error&&error->getErrorCode()==mega::MegaError::API_OK){
            std::unique_ptr<mega::MegaAccountDetails> data(req->getMegaAccountDetails());
            std::unique_ptr<char[]> email(api->getMyEmail()),identity(api->getMyUserHandle());
            std::unique_ptr<mega::MegaNode> rubbish(api->getRubbishNode());
            if(data&&email&&identity&&rubbish){
                const auto used=data->getStorageUsed(),capacity=data->getStorageMax(),tu=data->getTransferUsed(),tc=data->getTransferMax(),r=data->getStorageUsed(rubbish->getHandle());
                const auto plan=data->getProLevel();
                if(used>=0&&capacity>=0&&tu>=0&&tc>=0&&r>=0&&plan>=0){
                    details_.email=email.get();details_.identity=identity.get();details_.plan=std::uint64_t(plan);
                    details_.used=std::uint64_t(used);details_.capacity=std::uint64_t(capacity);details_.transferUsed=std::uint64_t(tu);
                    details_.transferCapacity=std::uint64_t(tc);details_.rubbish=std::uint64_t(r);
                    const auto expiration=data->getProExpiration();
                    if(expiration>0&&std::uint64_t(expiration)<=mf::account::maxTimestamp)details_.expiration=std::uint64_t(expiration);
                    for(int i=0;i<data->getNumSubscriptions()&&i<int(mf::account::maxSubscriptions);++i){
                        std::unique_ptr<mega::MegaAccountSubscription> product(data->getSubscription(i));
                        if(!product)continue;
                        mf::account::Subscription item;
                        item.plan=std::uint64_t(std::max(0,product->getAccountLevel()));
                        item.status=std::uint64_t(product->getStatus());
                        item.renewal=std::uint64_t(std::max<std::int64_t>(0,product->getRenewTime()));
                        item.gateway=std::uint64_t(std::max(0,product->getPaymentMethodId()));
                        const std::unique_ptr<char[]> method(product->getPaymentMethod()),cycle(product->getCycle());
                        if(method)item.method=method.get();
                        if(cycle)item.cycle=cycle.get();
                        item.trial=product->isTrial();
                        if(mf::account::validSubscription(item))details_.subscriptions.push_back(std::move(item));
                    }
                    ok_=mf::account::valid(details_);
                }
            }
        }
        done_=true;condition_.notify_one();
    }
    bool wait(mf::account::Details& out){
        std::unique_lock<std::mutex> lock(mutex_);
        if(!condition_.wait_for(lock,std::chrono::seconds(25),[this]{return done_;})||!ok_)return false;
        out=details_;return true;
    }
};
}}
