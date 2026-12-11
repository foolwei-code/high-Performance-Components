#pragma once

// 基于 std::set（红黑树）的定时器实现
// 参考 README 第五章《红黑树定时器的C++实现》：
//  - TimerNodeBase：对外暴露的节点基类，比较 key 为 (expire, id)
//  - TimerNode    ：内部节点，额外持有回调函数
//  - Timer        ：使用 std::set + 透明比较器（C++14 等价 key）管理任务

#include <chrono>
#include <cstdint>
#include <functional>
#include <set>

namespace timer {

using Clock     = std::chrono::steady_clock;
using TimePoint = Clock::time_point;

// ---------------------------------------------------------------------------
// 节点基类：暴露给用户，隐藏具体实现细节
// ---------------------------------------------------------------------------
class TimerNodeBase {
public:
    TimerNodeBase() = default;

    TimerNodeBase(uint64_t id, TimePoint expire)
        : id(id), expire(expire) {}

    // 排序规则：先比较过期时间，再比较 id，保证 expire 相同时 key 依然唯一
    bool operator<(const TimerNodeBase& rhs) const {
        if (expire < rhs.expire) return true;
        if (rhs.expire < expire) return false;
        return id < rhs.id;
    }

    uint64_t  id = 0;
    TimePoint expire{};
};

// ---------------------------------------------------------------------------
// 透明比较器（C++14 等价 key / 多态比较）
// 通过基类引用进行比较，从而支持：
//   TimerNode vs TimerNode
//   TimerNode vs TimerNodeBase
//   TimerNodeBase vs TimerNode
//   TimerNodeBase vs TimerNodeBase
// ---------------------------------------------------------------------------
struct TimerNodeCompare {
    using is_transparent = void;

    bool operator()(const TimerNodeBase& lhs, const TimerNodeBase& rhs) const {
        return lhs < rhs;
    }
};

// ---------------------------------------------------------------------------
// 内部节点：继承基类，额外持有回调函数（对用户隐藏）
// ---------------------------------------------------------------------------
class TimerNode : public TimerNodeBase {
public:
    using Callback = std::function<void()>;

    TimerNode(uint64_t id, TimePoint expire, Callback func)
        : TimerNodeBase(id, expire), func(std::move(func)) {}

private:
    friend class Timer;

    // mutable：std::set 中的元素为 const，但回调函数不参与排序，
    // 允许在触发时 move 出去，避免拷贝 std::function 带来的开销。
    mutable Callback func;
};

// ---------------------------------------------------------------------------
// 定时器
// ---------------------------------------------------------------------------
class Timer {
public:
    using Callback = std::function<void()>;

    Timer() = default;

    // 定时器内部持有 set，禁止拷贝，避免所有权混乱
    Timer(const Timer&)            = delete;
    Timer& operator=(const Timer&) = delete;

    // 添加定时任务：delay 毫秒后执行 func，返回可用于删除的节点句柄
    TimerNodeBase AddTimer(int msec, Callback func);

    // 删除定时任务：通过 AddTimer 返回的节点查找并删除
    bool DelTimer(const TimerNodeBase& node);

    // 处理所有已到期任务：从 begin()（最小节点）开始检查并触发
    void HandleTimer(const TimePoint& now);

    // 使用当前时间处理到期任务
    void Tick();

    // 距最近一次到期还剩多少毫秒；无任务时返回 -1
    int64_t GetNextTimeoutMs() const;

    size_t Size()  const { return timeouts_.size(); }
    bool   Empty() const { return timeouts_.empty(); }

private:
    static uint64_t NextId();

    std::set<TimerNode, TimerNodeCompare> timeouts_;
};

} // namespace timer
