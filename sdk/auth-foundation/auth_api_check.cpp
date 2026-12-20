// Compile only against the exact SDK header. Never executes account operations.
#include <megaapi.h>
#include <memory>
void check(mega::MegaApi& api, mega::MegaRequestListener* listener,
           const char* email, const char* password, const char* pin, const char* session)
{
    api.login(email, password, listener);
    api.multiFactorAuthLogin(email, password, pin, listener);
    api.fastLogin(session, listener);
    std::unique_ptr<char[]> result(api.dumpSession());
    api.localLogout(listener);
    api.logout(listener);
    api.setPublicKeyPinning(true);
    api.retrySSLerrors(false);
    mega::MegaApi::setLogToConsole(false);
    static_assert(mega::MegaError::API_EMFAREQUIRED == -26);
}
