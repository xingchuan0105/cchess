#include "cchess/engine_pool.h"

#include <chrono>

namespace cchess {

EnginePool::EnginePool(size_t n, std::string engine_path, std::string variant)
    : engine_path_(std::move(engine_path)), variant_(std::move(variant)) {
    engines_.reserve(n);
    idle_.reserve(n);
    for (size_t i = 0; i < n; ++i) {
        auto eng = create();
        if (eng) {
            engines_.push_back(eng);
            idle_.push_back(eng);
        }
    }
}

EnginePool::~EnginePool() {
    std::lock_guard<std::mutex> lk(mtx_);
    idle_.clear();
    engines_.clear();
}

std::shared_ptr<UcciEngine> EnginePool::create() {
    auto eng = std::make_shared<UcciEngine>();
    if (eng->open(engine_path_, variant_)) return eng;
    return nullptr;
}

std::shared_ptr<UcciEngine> EnginePool::acquire(int timeout_ms) {
    std::unique_lock<std::mutex> lk(mtx_);
    if (cv_.wait_for(lk, std::chrono::milliseconds(timeout_ms),
                     [this] { return !idle_.empty(); })) {
        auto eng = idle_.back();
        idle_.pop_back();
        // 崩溃检测: 若已关闭则重建
        if (!eng->is_open()) eng = create();
        return eng;
    }
    return nullptr;  // 超时
}

void EnginePool::release(std::shared_ptr<UcciEngine> eng) {
    if (!eng) return;
    if (!eng->is_open()) eng = create();  // 重建坏掉的
    std::lock_guard<std::mutex> lk(mtx_);
    idle_.push_back(eng);
    cv_.notify_one();
}

}  // namespace cchess