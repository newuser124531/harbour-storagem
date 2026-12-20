#include <megaapi.h>
#include <cstring>
#include <iostream>
#include <memory>

int main()
{
    // Offline public SDK API test. No app key, account, network calls, or file access.
    const char *input = "AQIDBAUG";
    const auto handle = mega::MegaApi::base64ToHandle(input);
    std::unique_ptr<char[]> encoded(mega::MegaApi::handleToBase64(handle));
    if (!encoded || std::strcmp(input, encoded.get()) != 0) {
        std::cerr << "MEGA SDK handle round trip: FAIL\n";
        return 1;
    }
    std::cout << "MEGA SDK handle round trip: PASS (offline SDK API only)\n";
    return 0;
}
