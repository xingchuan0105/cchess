#pragma once

#include <string>
#include <vector>

namespace cchess {

// 极简子进程封装: 用 fork/exec + 双管道与子进程交互 (POSIX)。
class Subprocess {
public:
    Subprocess() = default;
    ~Subprocess();
    Subprocess(const Subprocess&) = delete;
    Subprocess& operator=(const Subprocess&) = delete;

    // argv[0] 为程序路径。成功返回 true。
    bool spawn(const std::vector<std::string>& argv);
    bool is_open() const { return pid_ > 0; }

    // 向子进程 stdin 写一行 (自动补 \n)。
    bool write_line(const std::string& s);
    void close_stdin();

    // 读一行 (不含换行)。timeout_ms: <0 阻塞, 0 立即, >0 超时毫秒。
    // EOF/超时/出错返回 false。
    bool read_line(std::string& line, int timeout_ms = -1);

    void terminate();

private:
    long pid_ = -1;       // 子进程 pid (-1 表示未启动)
    int in_fd_ = -1;      // 写入子进程 stdin
    int out_fd_ = -1;     // 读子进程 stdout
    std::string buf_;     // 行缓冲
};

}  // namespace cchess
