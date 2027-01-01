#pragma once
#include "session.h"
#include <megaapi.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
namespace mf {
class Request final : public mega::MegaRequestListener {
    std::mutex mutex_;
    std::condition_variable changed_;
    Result result_{false, unknown};
public:
    void onRequestFinish(mega::MegaApi*, mega::MegaRequest*, mega::MegaError* error) override {
        std::lock_guard<std::mutex> lock(mutex_);
        if (result_.completed) return;
        result_ = {true, error ? error->getErrorCode() : unknown};
        changed_.notify_one();
    }
    Result wait(std::chrono::seconds timeout = std::chrono::seconds(25)) {
        std::unique_lock<std::mutex> lock(mutex_);
        changed_.wait_for(lock, timeout, [this]{return result_.completed;});
        return result_;
    }
};
}
