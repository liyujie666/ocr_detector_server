#pragma once
#include "capture_base.h"
#include "v4l2_capture.h"
#include "cv_capture.h"
#include <string>
#include <vector>
#include <mutex>
#include <memory>
#include <thread>
#include <linux/videodev2.h>
#include <opencv2/core/core.hpp>

enum CameraType{
    NONE = 0,
    OPENCV,
    V4L2
};

class CameraCapture : public CaptureBase {
public:
    CameraCapture(const std::string& dev_path, int width, int height,CameraType type);
    ~CameraCapture() override;
    bool init(std::shared_ptr<AsyncQueue<BgrFrame>> encode_bgr_queue,
            std::shared_ptr<AsyncQueue<BgrFrame>> ocr_bgr_queue,
            std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> nv12_queue);
    // bool captureFrame(cv::Mat& frame_bgr,std::vector<uint8_t>& frame_nv12) override;
    void captureFrame();
    bool start() override;
    void stop() override;
    void reset() override;

private:
    std::string m_dev_path;
    int m_width;
    int m_height;
    std::thread m_capture_thread;
    CameraType m_cur_type;
    std::shared_ptr<AsyncQueue<BgrFrame>> m_encode_bgr_queue;
    std::shared_ptr<AsyncQueue<BgrFrame>> m_ocr_bgr_queue;
    std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> m_nv12_queue;
    std::unique_ptr<V4L2Capture> m_v4l2_capture;
    std::unique_ptr<CVCapture> m_cv_capture;
    std::atomic<bool> m_is_running;  
    std::mutex m_thread_mutex; 
    std::atomic<int> m_frame_id;
};
