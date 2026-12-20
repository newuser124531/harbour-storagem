    std::string publicLink(const mf::drive::Page& page, const std::string& id, bool create)
    {
        auto node = selectedCloudNode(page, id);
        if (!node) return {};
        if (!node->isExported()) {
            if (!create || exports_.size() >= 32) return {};
            exports_.push_back(std::make_unique<ExportRequest>());
            api_->exportNode(node.get(), 0, false, false, exports_.back().get());
            const auto link = exports_.back()->wait();
            return mf::sharing::publicLink(link) ? link : std::string{};
        }
        const std::unique_ptr<char[]> raw(node->getPublicLink());
        const std::string link = raw ? raw.get() : "";
        return mf::sharing::publicLink(link) ? link : std::string{};
    }

    bool removeLink(const mf::drive::Page& page, const std::string& id)
    {
        const auto node = selectedCloudNode(page, id);
        if (!node) return false;
        if (!node->isExported()) return true;
        return mf::session::success(call([&](mf::Request* listener) {
            api_->disableExport(node.get(), listener);
        }));
    }

    std::string protectLink(const mf::drive::Page& page,const std::string& id,const char* password)
    {
        const auto link=publicLink(page,id,false);
        if(link.empty()||!password||!*password||exports_.size()>=32)return {};
        exports_.push_back(std::make_unique<ExportRequest>(ExportRequest::Value::Text));
        api_->encryptLinkWithPassword(link.c_str(),password,exports_.back().get());
        const auto protectedUrl=exports_.back()->wait();
        return mf::sharing::protectedLink(protectedUrl)?protectedUrl:std::string{};
    }

    mf::download::Result expireLink(const mf::drive::Page& page,const std::string& id,std::uint64_t time)
    {
        using mf::download::Result;
        const auto node=selectedCloudNode(page,id);
        if(!node||!node->isExported())return Result::Refused;
        const auto current=std::chrono::system_clock::to_time_t(std::chrono::system_clock::now());
        if(time&&time<=std::uint64_t(current))return Result::Refused;
        return cloudResult(call([&](mf::Request* r){api_->exportNode(node.get(),std::int64_t(time),false,false,r);}));
    }

    bool thumbnail(const mf::drive::Page& page, const std::string& id)
    {
        if (!loggedIn()) return false;
        const auto node = selectedCloudNode(page, id);
        if (!node || node->getType() != mega::MegaNode::TYPE_FILE || !node->hasThumbnail())
            return false;

        const auto path = root_ + "/" + mf::sharing::thumbnailFile;
        struct stat existing{};
        if (!lstat(path.c_str(), &existing) || errno != ENOENT) return false;
        if (!thumbnailRequest_) thumbnailRequest_ = std::make_unique<mf::Request>();
        api_->getThumbnail(node.get(), path.c_str(), thumbnailRequest_.get());
        const auto result = thumbnailRequest_->wait();
        if (!result.completed) {
            // The SDK still owns the callback. The RAM directory is cleared on shutdown.
            poisoned_ = true;
            return false;
        }
        thumbnailRequest_.reset();
        const auto fd = open(path.c_str(), O_RDONLY | O_CLOEXEC | O_NOFOLLOW | O_NONBLOCK);
        struct stat photo{};
        const bool valid = mf::session::success(result) && fd >= 0 && !fstat(fd, &photo) &&
            photo.st_size > 0 && std::uint64_t(photo.st_size) <= mf::sharing::thumbnailLimit &&
            mf::download::checkedFile(fd, std::uint64_t(photo.st_size));
        if (fd >= 0) close(fd);
        if (!valid) unlink(path.c_str());
        return valid;
    }

private:
    std::unique_ptr<mega::MegaNode> selectedCloudNode(const mf::drive::Page& page, const std::string& id)
    {
        if (!loggedIn()) return {};
        const auto* shown = mf::manage::entry(page, id);
        std::uint64_t handle = 0;
        if (!shown || !mf::drive::id(id, &handle)) return {};
        std::unique_ptr<mega::MegaNode> node(api_->getNodeByHandle(handle));
        if (!mf::views::matches(node.get(), *shown) ||
            (!mf::views::virtualPage(page) && mf::drive::handle(node->getParentHandle()) != page.id) ||
            !destination(mf::drive::handle(node->getParentHandle()))) return {};
        return node;
    }

    std::unique_ptr<mf::Request> thumbnailRequest_;
    std::vector<std::unique_ptr<ExportRequest>> exports_;

public:
