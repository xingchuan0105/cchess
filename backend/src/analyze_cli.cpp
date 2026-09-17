// analyze: 残局分析命令行工具
//   ./analyze <FEN...> [--engine <path>] [--depth <N>]
//   例: ./analyze "rnbakabnr/9/1c5c1/p1p1p1p1p/9/9/P1P1P1P1P/1C5C1/9/RNBAKABNR w - - 0 1" --depth 12
#include "cchess/ucci.h"

#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    std::string engine = "./engine/pikafish";
    std::string variant = "xiangqi";  // fairy-stockfish 需要; pikafish 可传空
    int depth = 14;
    std::string fen;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--engine" && i + 1 < argc) engine = argv[++i];
        else if (a == "--variant" && i + 1 < argc) variant = argv[++i];
        else if (a == "--depth" && i + 1 < argc) depth = std::atoi(argv[++i]);
        else {
            if (!fen.empty()) fen.push_back(' ');
            fen += a;
        }
    }

    if (fen.empty()) {
        std::fprintf(stderr, "用法: analyze <FEN> [--engine <path>] [--variant <name>] [--depth <N>]\n");
        return 2;
    }

    cchess::UcciEngine eng;
    if (!eng.open(engine, variant)) {
        std::fprintf(stderr, "无法启动引擎: %s\n", engine.c_str());
        return 1;
    }
    std::fprintf(stderr, "引擎就绪: %s (variant=%s)\n分析局面: %s\n深度: %d\n",
                 engine.c_str(), variant.empty() ? "(default)" : variant.c_str(),
                 fen.c_str(), depth);

    std::string bestmove;
    bool ok = eng.analyze(fen, depth, [](const cchess::InfoLine& info) {
        std::string score;
        if (info.has_cp) score = "cp " + std::to_string(info.score_cp);
        else if (info.has_mate) score = "mate " + std::to_string(info.score_mate);
        std::printf("depth %-2d sel %-2d score %-10s nodes %-10lld  pv ",
                    info.depth, info.seldepth, score.c_str(), info.nodes);
        for (auto& m : info.pv) std::printf("%s ", m.c_str());
        std::printf("\n");
        std::fflush(stdout);
    }, bestmove);

    if (!ok) {
        std::fprintf(stderr, "分析失败\n");
        return 1;
    }
    std::printf("bestmove %s\n", bestmove.c_str());
    return 0;
}
