// server: HTTP + SSE 残局分析服务 (引擎池版, 支持并发)
//   ./server [--port 8080] [--engine <path>] [--variant xiangqi] [--pool 2] [--max-depth 25]
//   GET  /api/moves?fen=...        -> 合法着法 (引擎坐标)
//   POST /api/analyze {fen,depth}  -> text/event-stream: info 行 + bestmove
#include "cchess/board.h"
#include "cchess/engine_pool.h"
#include "cchess/movegen.h"
#include "cchess/notation.h"
#include "cchess/ucci.h"

#include <httplib.h>
#include <nlohmann/json.hpp>

#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <string>

using json = nlohmann::json;
using namespace cchess;

static json info_to_json(const InfoLine& info) {
    json j;
    j["type"] = "info";
    j["depth"] = info.depth;
    j["seldepth"] = info.seldepth;
    j["nodes"] = info.nodes;
    j["nps"] = info.nps;
    j["time"] = info.time_ms;
    json score = json::object();
    if (info.has_cp) score["cp"] = info.score_cp;
    if (info.has_mate) score["mate"] = info.score_mate;
    j["score"] = score;
    j["pv"] = info.pv;
    return j;
}

static void set_cors(httplib::Response& res) {
    res.set_header("Access-Control-Allow-Origin", "*");
    res.set_header("Access-Control-Allow-Headers", "Content-Type");
    res.set_header("Access-Control-Allow-Methods", "GET, POST, OPTIONS");
}

int main(int argc, char** argv) {
    std::string engine_path = "./engine/pikafish";
    std::string variant = "xiangqi";
    int port = 8080;
    int rank_base = 1;
    size_t pool_size = 2;
    int max_depth = 25;

    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--port" && i + 1 < argc) port = std::atoi(argv[++i]);
        else if (a == "--engine" && i + 1 < argc) engine_path = argv[++i];
        else if (a == "--variant" && i + 1 < argc) {
            variant = argv[++i];
            if (variant == "none") variant.clear();
        }
        else if (a == "--pool" && i + 1 < argc) pool_size = static_cast<size_t>(std::atoi(argv[++i]));
        else if (a == "--max-depth" && i + 1 < argc) max_depth = std::atoi(argv[++i]);
        else if (a == "--rank-base" && i + 1 < argc) rank_base = std::atoi(argv[++i]);
    }
    if (pool_size == 0) pool_size = 1;

    // 引擎路径回退
    {
        std::ifstream test(engine_path);
        if (!test.good() && std::ifstream("/usr/games/fairy-stockfish").good()) {
            engine_path = "/usr/games/fairy-stockfish";
            variant = "xiangqi";
            rank_base = 1;
        }
    }

    EnginePool pool(pool_size, engine_path, variant);
    if (pool.size() == 0) {
        std::fprintf(stderr, "无法启动任何引擎实例, 退出\n");
        return 1;
    }

    httplib::Server svr;
    svr.set_payload_max_length(64 * 1024);

    svr.Options(R"(.*)", [](const httplib::Request&, httplib::Response& res) { set_cors(res); });

    svr.Get("/api/moves", [rank_base](const httplib::Request& req, httplib::Response& res) {
        set_cors(res);
        if (!req.has_param("fen")) {
            res.status = 400;
            res.set_content(R"({"error":"missing fen"})", "application/json");
            return;
        }
        Board b;
        if (!b.set_fen(req.get_param_value("fen"))) {
            res.status = 400;
            res.set_content(R"({"error":"bad fen"})", "application/json");
            return;
        }
        std::vector<Move> moves;
        generate_legal(b, b.side_to_move(), moves);
        json arr = json::array();
        for (auto& m : moves) {
            arr.push_back({{"from", square_to_uci(m.from, rank_base)},
                           {"to", square_to_uci(m.to, rank_base)}});
        }
        res.set_content(arr.dump(), "application/json");
    });

    svr.Post("/api/analyze",
             [&pool, max_depth, rank_base](const httplib::Request& req, httplib::Response& res) {
                 set_cors(res);
                 json body = json::parse(req.body, nullptr, false);
                 if (body.is_discarded() || !body.contains("fen")) {
                     res.status = 400;
                     res.set_content(R"({"error":"missing fen"})", "application/json");
                     return;
                 }
                 std::string fen = body["fen"].get<std::string>();
                 int depth = body.value("depth", 14);
                 if (depth > max_depth) depth = max_depth;

                 auto send_chunk = [](httplib::DataSink& sink, const json& j) {
                     std::string chunk = "data: " + j.dump() + "\n\n";
                     return sink.write(chunk.data(), chunk.size()) > 0;
                 };

                 auto raw = pool.acquire(30000);
                 auto handle = std::make_shared<PooledHandle>(&pool, std::move(raw));
                 if (!*handle) {
                     set_cors(res);
                     res.status = 503;
                     res.set_content(R"({"error":"engine pool busy"})", "application/json");
                     return;
                 }

                 res.set_header("Cache-Control", "no-cache");
                 res.set_header("X-Accel-Buffering", "no");  // nginx 不缓冲
                 res.set_chunked_content_provider(
                     "text/event-stream",
                     [handle, fen, depth, send_chunk, rank_base](
                         size_t, httplib::DataSink& sink) -> bool {
                         std::string bestmove;
                         handle->operator->()->analyze(
                             fen, depth,
                             [&](const InfoLine& info) { send_chunk(sink, info_to_json(info)); },
                             bestmove);
                         (void)rank_base;
                         send_chunk(sink, {{"type", "bestmove"}, {"move", bestmove}});
                         sink.done();
                         return true;
                     });
             });

    std::fprintf(stderr, "cchess server : http://localhost:%d\n", port);
    std::fprintf(stderr, "  engine: %s (variant=%s) pool=%zu max-depth=%d\n",
                 engine_path.c_str(), variant.empty() ? "default" : variant.c_str(),
                 pool.size(), max_depth);
    svr.listen("0.0.0.0", port);
    return 0;
}