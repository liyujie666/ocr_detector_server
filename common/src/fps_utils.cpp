#include "fps_utils.h"
#include <iomanip>
#include <iostream>
FPSUtils::FPSUtils(uint32_t window_size, uint32_t print_interval):
    m_windowsize(window_size),
    m_print_interval(print_interval),
    m_totalframes(0),
    m_failframes(0){


}

void FPSUtils::tick(){
    auto now = std::chrono::steady_clock::now();
    m_tsqueue.push_back(now);
    m_failedqueue.push_back(false);
    m_totalframes++;
}

void FPSUtils::tickFail(){
    auto now = std::chrono::steady_clock::now();
    m_tsqueue.push_back(now);
    m_failedqueue.push_back(true);
    m_totalframes++;
    m_failframes++;
}

float FPSUtils::calculate(){
    cleanExpiredFrame();
    if(m_totalframes < 3) return -1.0f;

    // 窗口内总时长
    auto winDurationMs = std::chrono::duration_cast<std::chrono::milliseconds>(m_tsqueue.back() - m_tsqueue.front()).count();

    if (winDurationMs < m_windowsize * 0.8) return -1.0f;
    if (winDurationMs == 0) winDurationMs = 1;
    if (m_totalframes == 0) return -1.0f;
    
    // 计算帧率
    float fps = static_cast<float>(m_totalframes) * 1000.0f / winDurationMs;
    // 失败率
    float failRate = static_cast<float>(m_failframes) / m_totalframes * 100.0f;

    // 控制打印间隔
    auto now = std::chrono::steady_clock::now();
    auto elapsed_since_print = std::chrono::duration_cast<std::chrono::milliseconds>(
        now - m_last_print_time
    ).count();

    if (elapsed_since_print >= m_print_interval) {
        std::cout << "[帧率统计] "
                  << m_windowsize << "ms窗口 | "
                  << "窗口内帧数：" << m_totalframes << " | "
                  << "总帧率：" << std::fixed << std::setprecision(1) << fps << " FPS | "
                  << "失败帧数：" << m_failframes << " | "
                  << "失败率：" << std::fixed << std::setprecision(1) << failRate << "%" << std::endl;

        m_last_print_time = now;
    }

    return fps;

}

void FPSUtils::reset(){
    m_tsqueue.clear();
    m_failedqueue.clear();
    m_totalframes = 0;
    m_failframes = 0;
}

void FPSUtils::cleanExpiredFrame(){
    if(m_tsqueue.empty()) return;

    auto now = std::chrono::steady_clock::now();

    while(!m_tsqueue.empty()){
        auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(now - m_tsqueue.front()).count();

        if(elapsed > m_windowsize){
            // 移除过期的帧和失败帧
            m_tsqueue.pop_front();
            bool isFail = m_failedqueue.front();
            m_failedqueue.pop_front();

            m_totalframes--;
            if(isFail) m_failframes--;
        }else{
            break;
        }
    }

    // // 更新窗口内帧数
    // m_windowsize = static_cast<uint32_t>(m_tsqueue.size());
    // m_failframes = 0;
    // for(bool isFail : m_failedqueue){
    //     if(isFail) m_failframes++;
    // }
}
uint32_t FPSUtils::getWinTotalFrames() const{
    return m_totalframes;
}
uint32_t FPSUtils::getWinFailFrames() const{
    return m_failframes;
}