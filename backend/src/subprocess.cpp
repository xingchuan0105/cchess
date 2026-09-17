#include "cchess/subprocess.h"

#include <poll.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstring>
#include <sys/wait.h>

namespace cchess {

Subprocess::~Subprocess() { terminate(); }

bool Subprocess::spawn(const std::vector<std::string>& argv) {
    int in_pipe[2] = {-1, -1};
    int out_pipe[2] = {-1, -1};
    if (pipe(in_pipe) != 0) return false;
    if (pipe(out_pipe) != 0) {
        close(in_pipe[0]);
        close(in_pipe[1]);
        return false;
    }

    pid_t pid = fork();
    if (pid < 0) {
        close(in_pipe[0]); close(in_pipe[1]);
        close(out_pipe[0]); close(out_pipe[1]);
        return false;
    }

    if (pid == 0) {
        // 子进程
        dup2(in_pipe[0], STDIN_FILENO);
        dup2(out_pipe[1], STDOUT_FILENO);
        dup2(out_pipe[1], STDERR_FILENO);
        close(in_pipe[0]); close(in_pipe[1]);
        close(out_pipe[0]); close(out_pipe[1]);

        std::vector<char*> args;
        args.reserve(argv.size() + 1);
        for (auto& a : argv) args.push_back(const_cast<char*>(a.c_str()));
        args.push_back(nullptr);
        execvp(args[0], args.data());
        _exit(127);
    }

    // 父进程
    close(in_pipe[0]);
    close(out_pipe[1]);
    pid_ = pid;
    in_fd_ = in_pipe[1];
    out_fd_ = out_pipe[0];
    return true;
}

bool Subprocess::write_line(const std::string& s) {
    if (in_fd_ < 0) return false;
    std::string line = s;
    line.push_back('\n');
    const char* p = line.data();
    size_t left = line.size();
    while (left > 0) {
        ssize_t n = write(in_fd_, p, left);
        if (n <= 0) {
            if (errno == EINTR) continue;
            return false;
        }
        p += n;
        left -= static_cast<size_t>(n);
    }
    return true;
}

void Subprocess::close_stdin() {
    if (in_fd_ >= 0) {
        close(in_fd_);
        in_fd_ = -1;
    }
}

bool Subprocess::read_line(std::string& line, int timeout_ms) {
    while (true) {
        auto pos = buf_.find('\n');
        if (pos != std::string::npos) {
            line.assign(buf_, 0, pos);
            buf_.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            return true;
        }
        if (out_fd_ < 0) return false;

        struct pollfd pfd{};
        pfd.fd = out_fd_;
        pfd.events = POLLIN;
        int rc = poll(&pfd, 1, timeout_ms);
        if (rc <= 0) return false;  // 超时或出错

        char tmp[4096];
        ssize_t n = read(out_fd_, tmp, sizeof(tmp));
        if (n < 0) {
            if (errno == EINTR) continue;
            out_fd_ = -1;
            return false;
        }
        if (n == 0) {  // EOF
            out_fd_ = -1;
            if (buf_.empty()) return false;
            // 把残留缓冲作为最后一行返回
            line = buf_;
            buf_.clear();
            return true;
        }
        buf_.append(tmp, static_cast<size_t>(n));
    }
}

void Subprocess::terminate() {
    close_stdin();
    if (pid_ > 0) {
        kill(pid_, SIGTERM);
        int status = 0;
        // 给点时间优雅退出
        for (int i = 0; i < 20; ++i) {
            if (waitpid(pid_, &status, WNOHANG) != 0) break;
            usleep(50 * 1000);
        }
        kill(pid_, SIGKILL);
        waitpid(pid_, &status, 0);
        pid_ = -1;
    }
    if (out_fd_ >= 0) { close(out_fd_); out_fd_ = -1; }
}

}  // namespace cchess
