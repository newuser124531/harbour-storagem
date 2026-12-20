#pragma once

#include "../auth/session.h"
#include "../drive/drive.h"
#include <array>
#include <cerrno>
#include <unistd.h>

namespace mf { namespace live {

// Reads bounded commands from the parent. Wipe consumed bytes because an
// input block may contain sign-in data as well as ordinary drive commands.
class CommandPipe {
public:
    CommandPipe(int input, int output) : input_(input), output_(output) {}
    ~CommandPipe() { wipe(buffer_.data(), buffer_.size()); }
    CommandPipe(const CommandPipe&) = delete;
    CommandPipe& operator=(const CommandPipe&) = delete;

    bool read(char* data, std::size_t capacity)
    {
        std::size_t length = 0;
        for (;;) {
            if (next_ == size_ && !fill()) return false;
            const auto byte = static_cast<unsigned char>(buffer_[next_]);
            wipe(&buffer_[next_], 1);
            ++next_;
            if (byte == '\n') {
                data[length] = '\0';
                return length != 0;
            }
            if (length == capacity || byte < 32 || byte == 127) return false;
            data[length++] = static_cast<char>(byte);
        }
    }

    bool reply(const std::string& value) const
    {
        if (value.empty() || value.size() > drive::maxFrame) return false;
        std::size_t written = 0;
        while (written < value.size()) {
            const auto size = ::write(output_, value.data() + written, value.size() - written);
            if (size < 0 && errno == EINTR) continue;
            if (size <= 0) return false;
            written += static_cast<std::size_t>(size);
        }
        return true;
    }

private:
    bool fill()
    {
        ssize_t size;
        do { size = ::read(input_, buffer_.data(), buffer_.size()); }
        while (size < 0 && errno == EINTR);
        if (size <= 0) return false;
        next_ = 0;
        size_ = static_cast<std::size_t>(size);
        return true;
    }

    const int input_, output_;
    std::array<char, 512> buffer_{};
    std::size_t next_ = 0, size_ = 0;
};

}}
