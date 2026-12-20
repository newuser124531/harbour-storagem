#pragma once
#include "drive.h"
#include <megaapi.h>
#include <memory>
namespace mf { namespace drive {
// The caller owns an authenticated MegaApi, and must keep the fetch listener
// alive until the SDK is destroyed or completes. Never fetch while signed out.
// Read-only adapter for the eventual real worker. Not linked into the preview.
class MegaDrive final : public Backend {
    mega::MegaApi& api_;
public:
    explicit MegaDrive(mega::MegaApi& api):api_(api) {}
    bool requestFetch(mega::MegaRequestListener& listener);
    bool list(const std::string& folder,std::size_t offset,Page& out) override;
    bool listOrdered(const std::string& folder,std::size_t offset,int order,Page& out);
};
} }
