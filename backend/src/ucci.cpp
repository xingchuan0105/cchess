#include "cchess/ucci.h"

#include <algorithm>
#include <sstream>

namespace cchess {

bool UcciEngine::open(const std::string& engine_path, const std::string& variant) {
    if (!proc_.spawn({engine_path})) return false;

    proc_.write_line("uci");
    if (!wait_token("uciok", 15000)) {
        close();
        return false;
    }
    if (!variant.empty()) {
        proc_.write_line("setoption name UCI_Variant value " + variant);
    }
    proc_.write_line("isready");
    if (!wait_token("readyok", 15000)) {
        close();
        return false;
    }
    return true;
}

void UcciEngine::close() { proc_.terminate(); }

bool UcciEngine::wait_token(const std::string& token, int timeout_ms) {
    std::string line;
    while (proc_.read_line(line, timeout_ms)) {
        if (line.rfind(token, 0) == 0) return true;
    }
    return false;
}

void UcciEngine::parse_info(const std::string& line, InfoLine& out) {
    out = InfoLine{};
    std::istringstream iss(line);
    std::string tok;
    iss >> tok;  // "info"
    bool in_pv = false;
    while (iss >> tok) {
        if (in_pv) {
            out.pv.push_back(tok);
            continue;
        }
        if (tok == "depth") iss >> out.depth;
        else if (tok == "seldepth") iss >> out.seldepth;
        else if (tok == "nodes") iss >> out.nodes;
        else if (tok == "nps") iss >> out.nps;
        else if (tok == "time") iss >> out.time_ms;
        else if (tok == "score") {
            std::string kind;
            iss >> kind;
            if (kind == "cp") { iss >> out.score_cp; out.has_cp = true; }
            else if (kind == "mate") { iss >> out.score_mate; out.has_mate = true; }
        } else if (tok == "pv") {
            in_pv = true;
        }
    }
}

bool UcciEngine::analyze(const std::string& fen, int depth,
                         const std::function<void(const InfoLine&)>& cb,
                         std::string& out_bestmove) {
    if (!is_open()) return false;
    proc_.write_line("position fen " + fen);
    proc_.write_line("go depth " + std::to_string(depth));

    std::string line;
    while (proc_.read_line(line, 60000)) {
        if (line.rfind("info", 0) == 0 && line.find(" pv ") != std::string::npos) {
            InfoLine info;
            parse_info(line, info);
            if (cb) cb(info);
        } else if (line.rfind("bestmove", 0) == 0) {
            std::istringstream iss(line);
            std::string head, mv;
            iss >> head >> mv;
            out_bestmove = mv;
            return true;
        }
    }
    return false;
}

}  // namespace cchess
