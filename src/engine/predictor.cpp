#include "engine/predictor.h"
#include "core/personal.h"
#include "util/unicode.h"
#include <cerrno>
#include <fcitx-utils/standardpaths.h>
#include <filesystem>
#include <glib.h>
#include <poll.h>
#include <sys/socket.h>
#include <unistd.h>

namespace laren::engine {
using namespace std::chrono_literals;
Predictor::~Predictor() {
    stop();
}
void Predictor::stop() {
    if (fd_ >= 0)
        close(fd_);
    fd_ = -1;
    pending_ = false;
}

void Predictor::warm() {
    // An idle worker exits by itself. Notice the closed pipe even when no
    // prediction is pending, so the next activation can warm it again.
    if (fd_ >= 0) {
        struct pollfd fd{fd_, POLLIN, 0};
        if (poll(&fd, 1, 0) > 0 && (fd.revents & (POLLHUP | POLLERR | POLLNVAL)))
            stop();
    }
    if (fd_ >= 0 || Clock::now() < nextStart_)
        return;
    // A missing or failed model must not cause a spawn on every keystroke.
    nextStart_ = Clock::now() + 30s;
    auto& paths = fcitx::StandardPaths::global();
    auto directory =
        paths.userDirectory(fcitx::StandardPathsType::PkgData) / "arabizi/egyptian-ctc";
    std::error_code err;
    if (!std::filesystem::is_regular_file(directory / "arabizi-ctc", err) ||
        !std::filesystem::is_regular_file(directory / "egyptian.onnx", err))
        return;
    std::string program = (directory / "arabizi-ctc").string();
    std::string path = "PATH=/usr/bin:/bin", locale = "LANG=C.UTF-8";
    char* env[] = {path.data(), locale.data(), nullptr};
    char* args[] = {program.data(), nullptr};
    int pair[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET | SOCK_CLOEXEC, 0, pair))
        return;
    auto flags = static_cast<GSpawnFlags>(G_SPAWN_STDOUT_TO_DEV_NULL | G_SPAWN_STDERR_TO_DEV_NULL);
    bool ok = g_spawn_async_with_fds("/", args, env, flags, nullptr, nullptr, nullptr, pair[1], -1,
                                     -1, nullptr);
    close(pair[1]);
    if (!ok) {
        close(pair[0]);
        return;
    }
    fd_ = pair[0];
    pending_ = true; // Startup handshake; never wait for the cold model.
    sent_ = Clock::now();
}
bool Predictor::ready() {
    warm();
    if (fd_ < 0)
        return false;
    if (!pending_)
        return true;
    char discard[256];
    auto n = recv(fd_, discard, sizeof(discard), MSG_DONTWAIT);
    if (n > 0) {
        pending_ = false;
        return true;
    }
    if (n == 0 || (errno != EAGAIN && errno != EWOULDBLOCK) || Clock::now() - sent_ > 3s)
        stop();
    return false;
}

std::u32string Predictor::predict(std::string_view latin) {
    if (latin.size() < 3 || latin.size() > 24 || !ready())
        return {};
    if (send(fd_, latin.data(), latin.size(), MSG_NOSIGNAL | MSG_DONTWAIT) !=
        ssize_t(latin.size())) {
        stop();
        return {};
    }
    pending_ = true;
    sent_ = Clock::now();
    struct pollfd fd{fd_, POLLIN, 0};
    if (poll(&fd, 1, 12) <= 0)
        return {};
    char result[256];
    auto n = recv(fd_, result, sizeof(result), MSG_DONTWAIT);
    if (n <= 0) {
        stop();
        return {};
    }
    pending_ = false;
    std::string_view text(result, n);
    if (text == "=" || !core::PersonalWords::valid(text) || text.find(' ') != text.npos)
        return {};
    return util::utf8_to_utf32(text);
}
} // namespace laren::engine
