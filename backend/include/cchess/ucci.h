#pragma once

#include "cchess/subprocess.h"

#include <functional>
#include <string>
#include <vector>

namespace cchess {

// 引擎输出的 info 行 (UCI/UCCI)
struct InfoLine {
    int depth = 0;
    int seldepth = 0;
    int score_cp = 0;        // 厘兵 (从行棋方视角); 仅当 has_cp
    int score_mate = 0;      // 杀棋步数 (带符号); 仅当 has_mate
    bool has_cp = false;
    bool has_mate = false;
    long long nodes = 0;
    int nps = 0;
    int time_ms = 0;
    std::vector<std::string> pv;  // 主变 (坐标着法, 如 h2e2)
};

// UCI/UCCI 引擎网关: 以子进程方式驱动 Pikafish 等 UCI 引擎。
class UcciEngine {
public:
    ~UcciEngine() { close(); }

    // 启动引擎并完成 uci/isready 握手。engine_path 为引擎可执行文件路径。
    // variant 非空时, 在握手期间发送 "setoption name UCI_Variant value <variant>"
    //   (fairy-stockfish 需 "xiangqi"; Pikafish 可留空)。
    bool open(const std::string& engine_path, const std::string& variant = "");
    void close();
    bool is_open() const { return proc_.is_open(); }

    // 分析局面: position fen <fen> + go depth <depth>。
    // 每收到一条 info 行回调 cb; 最终 bestmove 写入 out_bestmove。
    bool analyze(const std::string& fen, int depth,
                 const std::function<void(const InfoLine&)>& cb,
                 std::string& out_bestmove);

    static void parse_info(const std::string& line, InfoLine& out);

private:
    bool wait_token(const std::string& token, int timeout_ms = 10000);

    Subprocess proc_;
};

}  // namespace cchess
