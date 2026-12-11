cmake_minimum_required(VERSION 3.14)

project(timer_set LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

# 定时器核心库（基于 std::set / 红黑树）
add_library(timer
    src/timer.cpp
)
target_include_directories(timer
    PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# 基础示例：按最近到期时间休眠并 Tick
add_executable(timer_demo
    example/demo.cpp
)
target_link_libraries(timer_demo PRIVATE timer)

# Linux 下的 timerfd + epoll 示例
if(UNIX)
    add_executable(timer_epoll_timerfd_demo
        example/epoll_timerfd_demo.cpp
    )
    target_link_libraries(timer_epoll_timerfd_demo PRIVATE timer)
endif()
