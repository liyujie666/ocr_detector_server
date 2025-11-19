#pragma once
#include <chrono>
#include <deque>
#include <string>

class FPSUtils{

public:
    FPSUtils(uint32_t window_size = 1000, uint32_t print_interval = 1000);
    ~FPSUtils() = default;
    FPSUtils(const FPSUtils&) = delete;
    FPSUtils& operator=(const FPSUtils&) = delete;

    void tick();
    void tickFail();
    float calculate();
    void reset();
    void cleanExpiredFrame();
    uint32_t getWinTotalFrames() const;
    uint32_t getWinFailFrames() const;

private:
    uint32_t m_windowsize;
    uint32_t m_print_interval;
    std::deque<std::chrono::steady_clock::time_point> m_tsqueue;
    std::deque<bool> m_failedqueue;
    uint32_t m_totalframes;
    uint32_t m_failframes;
    std::chrono::steady_clock::time_point m_last_print_time; 
    
};