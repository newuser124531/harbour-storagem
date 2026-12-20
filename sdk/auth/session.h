#pragma once
// The SDK worker owns session buffers and authentication commands.
#include <cstring>
#include <memory>
#include <utility>

namespace mf {
constexpr int ok = 0, mfaRequired = -26, invalidSession = -15;
constexpr int unknown = -10000;
enum class Operation { Login, Mfa, Restore, Suspend, Revoke };
struct Result { bool completed; int code; };
inline void wipe(char* data, size_t n) noexcept {
    volatile char* p = data;
    while (n--) *p++ = 0;
}
// Only owns buffers allocated with new[] and returned by the SDK. No copying.
class SessionSecret {
    std::unique_ptr<char[]> value_;
public:
    explicit SessionSecret(char* value = nullptr) noexcept : value_(value) {}
    ~SessionSecret() { if (value_) wipe(value_.get(), std::strlen(value_.get())); }
    SessionSecret(const SessionSecret&) = delete;
    SessionSecret& operator=(const SessionSecret&) = delete;
    SessionSecret(SessionSecret&&) noexcept = default;
    SessionSecret& operator=(SessionSecret&&) = delete;
    const char* get() const noexcept { return value_.get(); }
    bool valid() const noexcept { return value_ && value_[0] && std::strlen(value_.get()) <= 16384; }
};
class Backend {
public:
    virtual ~Backend() = default;
    virtual Result perform(Operation, const char* = nullptr, const char* = nullptr, const char* = nullptr) = 0;
    virtual bool loggedIn() = 0;
    virtual SessionSecret session() = 0;
};
} // namespace mf
