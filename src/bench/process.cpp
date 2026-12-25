#include "process.hpp"

#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <cstdio>
#include <exception>
#include <type_traits>

namespace lil::bench {
namespace {

static_assert(std::is_trivially_copyable_v<Result>);

template <class Transfer> bool transferResult(int fd, Result& result, Transfer transfer) {
    auto* bytes = reinterpret_cast<unsigned char*>(&result);
    std::size_t remaining = sizeof(result);
    while (remaining > 0) {
        const auto count = transfer(fd, bytes, remaining);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            return false;
        }
        bytes += count;
        remaining -= count;
    }
    return true;
}

} // namespace

std::optional<Result> runInChild(const std::function<Result()>& run) {
    int channel[2];
    if (::pipe(channel) == -1) {
        return std::nullopt;
    }

    const auto pid = ::fork();
    if (pid == -1) {
        ::close(channel[0]);
        ::close(channel[1]);
        return std::nullopt;
    }
    if (pid == 0) {
        ::close(channel[0]);
        bool sent;
        try {
            auto result = run();
            sent = transferResult(channel[1], result, ::write);
        } catch (const std::exception& error) {
            std::fprintf(stderr, "[ERROR] Index exception: %s\n", error.what());
            sent = false;
        } catch (...) {
            std::fprintf(stderr, "[ERROR] Unknown index exception\n");
            sent = false;
        }
        ::close(channel[1]);
        ::_exit(sent ? 0 : 1);
    }

    ::close(channel[1]);
    Result result;
    const bool received = transferResult(channel[0], result, ::read);
    ::close(channel[0]);

    int status;
    pid_t finished;
    do {
        finished = ::waitpid(pid, &status, 0);
    } while (finished == -1 && errno == EINTR);
    if (finished == pid && WIFSIGNALED(status)) {
        std::fprintf(stderr, "[ERROR] Benchmark process terminated by signal %d\n", WTERMSIG(status));
    }
    if (!received || finished != pid || !WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return std::nullopt;
    }
    return result;
}

} // namespace lil::bench
