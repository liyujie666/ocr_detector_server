#pragma once

#include <opencv2/opencv.hpp>
#include <vector>
#include <string>

class CaptureBase {
public:
    virtual ~CaptureBase() = default;
    virtual bool init() = 0;
    virtual bool captureFrame(cv::Mat& frame_bgr,std::vector<uint8_t>& frame_nv12) = 0;
    virtual void stop() = 0;
    virtual void reset() = 0;
    void setFps(int fps) { m_fps = fps; m_interval_ms = 1000 / fps; }

protected:
    int m_fps = 30;
    int m_interval_ms = 33;  // 帧间隔（毫秒）
    bool m_is_running = false;
};