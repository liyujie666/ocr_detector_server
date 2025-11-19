#pragma once
#include "capture_base.h"
#include "v4l2_capture.h"
#include <string>
#include <vector>
#include <mutex>
#include <memory>
#include <linux/videodev2.h>
#include <opencv2/core/core.hpp>

enum CameraType{
    NONE = 0,
    V4L2
};

class CameraCapture : public CaptureBase {
public:
    CameraCapture(const std::string& dev_path, int width, int height,CameraType type);
    bool init() override;
    bool captureFrame(cv::Mat& frame_bgr,std::vector<uint8_t>& frame_nv12) override;
    void stop() override;
    void reset() override;

private:
    std::string m_dev_path;
    int m_width;
    int m_height;
    CameraType m_cur_type;
    std::unique_ptr<V4L2Capture> m_v4l2_capture;
};
