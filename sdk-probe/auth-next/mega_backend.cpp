#include "mega_backend.h"
#include <stdexcept>
namespace mf {
static_assert(mega::MegaError::API_OK == ok && mega::MegaError::API_ESID == invalidSession && mega::MegaError::API_EMFAREQUIRED == mfaRequired);
MegaBackend::MegaBackend(const char* volatileRoot) {
    if (!volatileRoot || volatileRoot[0] != '/') throw std::invalid_argument("explicit cache required");
    mega::MegaApi::setLogToConsole(false);
    mega::MegaApi::setLogLevel(mega::MegaApi::LOG_LEVEL_FATAL);
    api_ = std::make_unique<mega::MegaApi>("", volatileRoot, "MegaFish/0.0.3-dev");
    api_->setPublicKeyPinning(true);
    api_->retrySSLerrors(false);
}
MegaBackend::~MegaBackend() { api_.reset(); }
bool MegaBackend::loggedIn() { return api_ && !poisoned_ && api_->isLoggedIn() > 0; }
SessionSecret MegaBackend::session() { return SessionSecret(loggedIn() ? api_->dumpSession() : nullptr); }
Result MegaBackend::perform(Operation op, const char* a, const char* b, const char* c) {
    if (!api_ || poisoned_ || listeners_.size() >= 32) return {false, unknown};
    listeners_.push_back(std::make_unique<Request>());
    auto* r = listeners_.back().get();
    try {
        switch(op) {
            case Operation::Login: if (!a || !b) return {false,unknown}; api_->login(a,b,r); break;
            case Operation::Mfa: if (!a || !b || !c) return {false,unknown}; api_->multiFactorAuthLogin(a,b,c,r); break;
            case Operation::Restore: if (!a) return {false,unknown}; api_->fastLogin(a,r); break;
            case Operation::Suspend: api_->localLogout(r); break;
            case Operation::Revoke: api_->logout(r); break;
            case Operation::Public: api_->getMiscFlags(r); break;
        }
        auto result = r->wait();
        if (!result.completed) poisoned_ = true;
        return result;
    } catch (...) { poisoned_ = true; return {false,unknown}; }
}
}
