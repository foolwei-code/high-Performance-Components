#include "timer/timer.h"

#include <algorithm>
#include <atomic>

namespace timer {

uint64_t Timer::NextId() {
    // 唯一 id 生成：每次添加自增。
    // uint64_t 最大值为 2^64-1，即使每秒添加 1 亿次也需要约 5800 多年才会溢出。
    static std::atomic<uint64_t> gid{0};
    return ++gid;
}

TimerNodeBase Timer::AddTimer(int msec, Callback func) {
    if (msec < 0) {
        msec = 0;
    }

    TimePoint expire = Clock::now() + std::chrono::milliseconds(msec);
    uint64_t id      = NextId();

    // 使用 emplace 在 set 内部直接构造 TimerNode，避免先构造再拷贝。
    auto [it, inserted] = timeouts_.emplace(id, expire, std::move(func));
    (void)inserted; // 由于 id 唯一，正常情况下一定插入成功

    // 返回基类句柄，隐藏 TimerNode 中的回调等实现细节
    return TimerNodeBase(it->id, it->expire);
}

bool Timer::DelTimer(const TimerNodeBase& node) {
    // 借助透明比较器，直接用 TimerNodeBase 做异构查找
    auto it = timeouts_.find(node);
    if (it == timeouts_.end()) {
        return false;
    }

    timeouts_.erase(it);
    return true;
}

void Timer::HandleTimer(const TimePoint& now) {
    while (!timeouts_.empty()) {
        auto it = timeouts_.begin(); // 红黑树最左侧节点 = 最早到期任务

        if (it->expire > now) {
            break; // 当前时间早于最近任务，无到期任务
        }

        // 先把回调 move 出来再删除节点，避免拷贝 std::function
        Callback cb = std::move(it->func);
        timeouts_.erase(it);

        if (cb) {
            cb();
        }
    }
}

void Timer::Tick() {
    HandleTimer(Clock::now());
}

int64_t Timer::GetNextTimeoutMs() const {
    if (timeouts_.empty()) {
        return -1;
    }

    auto delta = std::chrono::duration_cast<std::chrono::milliseconds>(
        timeouts_.begin()->expire - Clock::now());

    // 若最近任务已到期，则返回 0，调用方应尽快 Tick
    return std::max<int64_t>(0, delta.count());
}

} // namespace timer
