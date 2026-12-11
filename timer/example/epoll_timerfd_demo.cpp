#include "timer/timer.h"

#include <sys/epoll.h>
#include <sys/timerfd.h>
#include <unistd.h>

#include <cerrno>
#include <cstring>
#include <iostream>

// 参考 README 5.7 触发机制：timerfd + epoll
// 将定时器的最近触发时间设置到 timerfd，再由 epoll 统一监听，
// 定时事件到达后读取 timerfd 并调用 Timer::Tick() 处理到期任务。

namespace {

void UpdateTimerfd(int tfd, timer::Timer& timer) {
    int64_t waitMs = timer.GetNextTimeoutMs();

    struct itimerspec its;
    std::memset(&its, 0, sizeof(its));

    if (waitMs >= 0) {
        its.it_value.tv_sec  = waitMs / 1000;
        its.it_value.tv_nsec = (waitMs % 1000) * 1000000L;
    }
    // waitMs == -1 时 its.it_value 保持 0，即解除 timerfd 定时

    if (timerfd_settime(tfd, 0, &its, nullptr) < 0) {
        std::perror("timerfd_settime");
    }
}

} // namespace

int main() {
    timer::Timer timer;

    int efd = epoll_create1(0);
    if (efd < 0) {
        std::perror("epoll_create1");
        return 1;
    }

    int tfd = timerfd_create(CLOCK_MONOTONIC, TFD_NONBLOCK | TFD_CLOEXEC);
    if (tfd < 0) {
        std::perror("timerfd_create");
        close(efd);
        return 1;
    }

    struct epoll_event ev;
    std::memset(&ev, 0, sizeof(ev));
    ev.events   = EPOLLIN;
    ev.data.fd  = tfd;

    if (epoll_ctl(efd, EPOLL_CTL_ADD, tfd, &ev) < 0) {
        std::perror("epoll_ctl");
        close(tfd);
        close(efd);
        return 1;
    }

    // 模拟几个不同时间触发的任务
    timer.AddTimer(1000, [] { std::cout << "[timerfd] 1s 任务触发\n"; });
    timer.AddTimer(2500, [] { std::cout << "[timerfd] 2.5s 任务触发\n"; });
    timer.AddTimer(4000, [] { std::cout << "[timerfd] 4s 任务触发\n"; });

    UpdateTimerfd(tfd, timer);

    while (!timer.Empty()) {
        // 最近任务已到期则直接处理，避免 timerfd 超时为 0 时被 disarm
        if (timer.GetNextTimeoutMs() == 0) {
            timer.Tick();
            UpdateTimerfd(tfd, timer);
            continue;
        }

        struct epoll_event events[8];
        int n = epoll_wait(efd, events, 8, -1);
        if (n < 0) {
            if (errno == EINTR) {
                continue;
            }
            std::perror("epoll_wait");
            break;
        }

        for (int i = 0; i < n; ++i) {
            if (events[i].data.fd == tfd) {
                uint64_t expirations = 0;
                ssize_t  s = read(tfd, &expirations, sizeof(expirations));
                (void)s; // 读取后清除可读事件
            }
        }

        timer.Tick();
        UpdateTimerfd(tfd, timer);
    }

    std::cout << "所有任务执行完毕\n";

    close(tfd);
    close(efd);
    return 0;
}
