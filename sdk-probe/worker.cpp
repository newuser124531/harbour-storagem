// Diagnostic-only native worker. No account credentials, session, local cache,
// arbitrary command, URL or path input. Compiled against the pinned SDK.
#include <megaapi.h>
#include <chrono>
#include <condition_variable>
#include <cstring>
#include <cstdio>
#include <fcntl.h>
#include <iostream>
#include <memory>
#include <mutex>
#include <sys/resource.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
// Reserve stdout for the fixed worker protocol. The SDK may log during
// construction, request processing or destruction. Do not expose raw logs.
class StatusChannel final
{
public:
    bool openChannel()
    {
        std::cout.flush();
        std::fflush(stdout);
        fd_ = fcntl(STDOUT_FILENO, F_DUPFD_CLOEXEC, 3);
        if (fd_ < 0) return false;
        const int sink = open("/dev/null", O_WRONLY | O_CLOEXEC);
        if (sink < 0) return false;
        const bool ok = dup2(sink, STDOUT_FILENO) >= 0;
        close(sink);
        return ok;
    }
    ~StatusChannel() { if (fd_ >= 0) close(fd_); }
    bool line(const char* text) const { return dprintf(fd_, "%s\n", text) >= 0; }
    bool error(int code) const { return dprintf(fd_, "MEGAFISH PUBLIC ERROR %d\n", code) >= 0; }
private:
    int fd_ = -1;
};
class PublicRequest final : public mega::MegaRequestListener
{
public:
    void onRequestFinish(mega::MegaApi*, mega::MegaRequest*, mega::MegaError* error) override
    {
        std::lock_guard<std::mutex> lock(mutex_);
        if (finished_) return;
        code_ = error ? error->getErrorCode() : -10000;
        finished_ = true;
        changed_.notify_one();
    }
    bool wait(int& result)
    {
        std::unique_lock<std::mutex> lock(mutex_);
        if (!changed_.wait_for(lock, std::chrono::seconds(20), [this] { return finished_; })) return false;
        result = code_;
        return true;
    }
private:
    std::mutex mutex_;
    std::condition_variable changed_;
    bool finished_ = false;
    int code_ = -10000;
};
int handleTest()
{
    const char* input = "AQIDBAUG";
    const auto handle = mega::MegaApi::base64ToHandle(input);
    std::unique_ptr<char[]> encoded(mega::MegaApi::handleToBase64(handle));
    if (!encoded || std::strcmp(input, encoded.get()) != 0) return 1;
    std::cout << "MEGA SDK handle round trip: PASS (offline SDK API only)\n";
    return 0;
}
}

int main(int argc, char** argv)
{
    // No core files, permissive cache or arbitrary SDK arguments. Root is
    // allowed only for offline build-container tests, never for network tests.
    const rlimit noCore = {0, 0};
    if (setrlimit(RLIMIT_CORE, &noCore) != 0) return 2;
    umask(077);
    if (argc == 1) return handleTest();
    if (argc != 2) return 2;
    const bool initialise = std::strcmp(argv[1], "--initialise") == 0;
    const bool publicRequest = std::strcmp(argv[1], "--public-request") == 0;
    if (!initialise && !publicRequest) return 2;
    if (publicRequest && (getuid() == 0 || geteuid() == 0)) return 2;
    StatusChannel channel;
    if (!channel.openChannel()) return 2;
    // Listener outlives MegaApi, even after timeout. No pointers to SDK-owned
    // request/error objects retained, no payload or server values printed.
    PublicRequest listener;
    int code = -10000;
    bool completed = false;
    try {
        {
            // App keys are reported no longer necessary by upstream. Do not
            // borrow another application's key. Null basePath disables cache.
            mega::MegaApi api("", static_cast<const char*>(nullptr), "MegaFish/0.0.2.1");
            if (api.isLoggedIn() != 0) return 3;
            if (publicRequest) {
                api.getMiscFlags(&listener);
                completed = listener.wait(code);
            }
        } // SDK destruction/join must complete before reporting success.
        if (initialise) {
            return channel.line("MEGAFISH INIT PASS") ? 0 : 6;
        }
        if (!completed) {
            return channel.line("MEGAFISH PUBLIC TIMEOUT") ? 4 : 6;
        }
        if (code != mega::MegaError::API_OK) {
            return channel.error(code) ? 5 : 6;
        }
        return channel.line("MEGAFISH PUBLIC PASS") ? 0 : 6;
    } catch (...) {
        // Exception messages might contain paths or diagnostic payloads.
        return 6;
    }
}
