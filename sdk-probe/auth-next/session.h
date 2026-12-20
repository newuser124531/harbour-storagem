#pragma once
// Internal single-threaded auth controller. No credential entry point, storage
// or IPC is exposed by the qualification executable. Backend callbacks may run
// on SDK threads; only their bounded results cross into this state machine.
#include <cstring>
#include <memory>
#include <utility>

namespace mf {
constexpr int ok = 0, mfaRequired = -26, invalidSession = -15;
constexpr int unknown = -10000;
enum class Operation { Login, Mfa, Restore, Suspend, Revoke, Public };
enum class State { SignedOut, Mfa, SignedIn, Suspended, RevocationPending, Uncertain };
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
class Session {
    Backend& backend_;
    State state_ = State::SignedOut;
    bool exported_ = false;
    bool issued_ = false;
    static bool bounded(const char* p, size_t max) { return p && *p && std::strlen(p) <= max; }
    bool signIn(Result r, bool allowMfa) {
        exported_ = false; issued_ = false;
        if (!r.completed) { state_ = State::Uncertain; return false; }
        const bool logged = backend_.loggedIn();
        if (r.code == ok && logged) { state_ = State::SignedIn; return true; }
        if (logged || r.code == ok) state_ = State::Uncertain;
        else state_ = allowMfa && r.code == mfaRequired ? State::Mfa : State::SignedOut;
        return false;
    }
public:
    explicit Session(Backend& backend) : backend_(backend) {}
    State state() const noexcept { return state_; }
    bool login(const char* email, const char* password) {
        if ((state_ != State::SignedOut && state_ != State::Mfa) || !bounded(email, 1024) || !bounded(password, 4096)) return false;
        return signIn(backend_.perform(Operation::Login, email, password), true);
    }
    bool mfa(const char* email, const char* password, const char* code) {
        if (state_ != State::Mfa || !bounded(email, 1024) || !bounded(password, 4096) || !bounded(code, 64)) return false;
        return signIn(backend_.perform(Operation::Mfa, email, password, code), true);
    }
    bool restore(const char* token) {
        if ((state_ != State::SignedOut && state_ != State::Suspended) || !bounded(token, 16384)) return false;
        return signIn(backend_.perform(Operation::Restore, token), false);
    }
    SessionSecret exportSession() {
        if (state_ != State::SignedIn || !backend_.loggedIn()) return SessionSecret();
        auto token = backend_.session();
        issued_ = token.valid();
        return token;
    }
    // Caller must confirm successful encrypted persistence before suspending.
    // Export alone is NOT evidence that the token was securely stored.
    bool confirmPersisted() {
        if (state_ != State::SignedIn || !issued_ || !backend_.loggedIn()) return false;
        exported_ = true; return true;
    }
    bool suspend() {
        if (state_ != State::SignedIn || !exported_) return false;
        const auto r = backend_.perform(Operation::Suspend);
        if (r.completed && r.code == ok && !backend_.loggedIn()) { state_ = State::Suspended; return true; }
        state_ = State::Uncertain; return false;
    }
    bool revoke() {
        if (state_ != State::SignedIn && state_ != State::RevocationPending) return false;
        if (!backend_.loggedIn()) { state_ = State::RevocationPending; return false; }
        const auto r = backend_.perform(Operation::Revoke);
        if (r.completed && (r.code == ok || r.code == invalidSession) && !backend_.loggedIn()) {
            state_ = State::SignedOut; exported_ = false; issued_ = false; return true;
        }
        state_ = r.completed ? State::RevocationPending : State::Uncertain;
        return false; // caller must retain the encrypted token/revocation record
    }
};
} // namespace mf
