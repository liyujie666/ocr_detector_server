#pragma once
#include "async_queue.h"
#include "face_def.h"
#include <vector>
#include <string>

class CaptureBase {
public:
    virtual ~CaptureBase() = default;
    virtual bool init(std::shared_ptr<AsyncQueue<BgrFrame>> encode_bgr_queue,
            std::shared_ptr<AsyncQueue<BgrFrame>> ocr_bgr_queue,
            std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> nv12_queue) = 0;
    // virtual bool captureFrame(cv::Mat& frame_bgr,std::vector<uint8_t>& frame_nv12) = 0;
    virtual void captureFrame() = 0;
    virtual bool start() = 0;
    virtual void stop() = 0;
    virtual void reset() = 0;
    void setFps(int fps) { m_fps = fps; m_interval_ms = 1000 / fps; }

protected:
    int m_fps = 30;
    int m_interval_ms = 33;  // 帧间隔（毫秒）
    bool m_is_running = false;
};