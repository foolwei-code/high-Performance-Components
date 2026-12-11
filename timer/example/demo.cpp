#include "timer/timer.h"

#include <chrono>
#include <iostream>
#include <thread>

// 基础用法演示：
// 添加定时任务 -> 按最近到期时间休眠 -> Tick 触发到期回调
int main() {
    timer::Timer t;

    std::cout << "添加三个定时任务：1s / 2s / 3s\n";

    t.AddTimer(1000, [] { std::cout << "[1s] 定时任务触发\n"; });
    t.AddTimer(3000, [] { std::cout << "[3s] 定时任务触发\n"; });
    t.AddTimer(2000, [] { std::cout << "[2s] 定时任务触发\n"; });

    // 演示删除任务：这个任务会被取消，不会触发
    auto canceled = t.AddTimer(500, [] { std::cout << "[0.5s] 不应出现\n"; });
    t.DelTimer(canceled);

    while (!t.Empty()) {
        int64_t waitMs = t.GetNextTimeoutMs();
        if (waitMs > 0) {
            std::this_thread::sleep_for(std::chrono::milliseconds(waitMs));
        }
        t.Tick();
    }

    std::cout << "所有任务执行完毕\n";
    return 0;
}
