#pragma once
#include "session.h"
#include <megaapi.h>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <vector>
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
    Result wait() {
        std::unique_lock<std::mutex> lock(mutex_);
        changed_.wait_for(lock, std::chrono::seconds(25), [this]{return result_.completed;});
        return result_;
    }
};
class MegaBackend final : public Backend {
    // Listener storage must outlive the SDK, including timed-out operations.
    std::vector<std::unique_ptr<Request>> listeners_;
    std::unique_ptr<mega::MegaApi> api_;
    bool poisoned_ = false;
public:
    explicit MegaBackend(const char* volatileRoot);
    ~MegaBackend() override;
    Result perform(Operation, const char* = nullptr, const char* = nullptr, const char* = nullptr) override;
    bool loggedIn() override;
    SessionSecret session() override;
};
}
