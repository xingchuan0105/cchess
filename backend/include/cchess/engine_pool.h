#pragma once

#include "cchess/ucci.h"

#include <condition_variable>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace cchess {

// 引擎池: 预热 N 个 UCI 引擎子进程, 并发请求各取一个, 用完归还。
// 子进程崩溃时自动重建。acquire 带超时, 防止池耗尽时永久阻塞。
class EnginePool {
public:
    EnginePool(size_t n, std::string engine_path, std::string variant);
    ~EnginePool();

    // 获取一个可用引擎 (超时返回 nullptr)。
    // 返回的 shared_ptr 归还后通过 PooledHandle 自动 release。
    std::shared_ptr<UcciEngine> acquire(int timeout_ms = 30000);

    // 归还 (引擎若已关闭则重建)。
    void release(std::shared_ptr<UcciEngine> eng);

    size_t size() const { return engines_.size(); }

private:
    std::shared_ptr<UcciEngine> create();

    std::string engine_path_;
    std::string variant_;
    std::vector<std::shared_ptr<UcciEngine>> engines_;
    std::vector<std::shared_ptr<UcciEngine>> idle_;
    mutable std::mutex mtx_;
    std::condition_variable cv_;
};

// RAII 句柄: 析构自动归还
class PooledHandle {
public:
    PooledHandle(EnginePool* pool, std::shared_ptr<UcciEngine> eng)
        : pool_(pool), eng_(std::move(eng)) {}
    ~PooledHandle() {
        if (pool_ && eng_) pool_->release(eng_);
    }
    PooledHandle(const PooledHandle&) = delete;
    PooledHandle& operator=(const PooledHandle&) = delete;
    PooledHandle(PooledHandle&& o) noexcept : pool_(o.pool_), eng_(std::move(o.eng_)) {
        o.pool_ = nullptr;
    }

    UcciEngine* operator->() { return eng_.get(); }
    const UcciEngine* operator->() const { return eng_.get(); }
    explicit operator bool() const { return eng_ && eng_->is_open(); }

private:
    EnginePool* pool_;
    std::shared_ptr<UcciEngine> eng_;
};

}  // namespace cchess