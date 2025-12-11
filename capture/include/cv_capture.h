#pragma once

#include <opencv2/opencv.hpp>
#include <mutex>


class CVCapture{

public:
    CVCapture(const std::string& dev_node = "/dev/video31",
                int width = 640,
                int height = 480);
    ~CVCapture();

    bool init();
    bool captureFrame(cv::Mat& bgr_frame,cv::Mat& nv12_frame);
    void close();
    bool bgrToNV12(const cv::Mat& bgr, cv::Mat& nv12);

    int width() const { return m_width;};
    int height() const { return m_height; }
    bool isInitialized() const { return m_is_initialized; }

private:
    cv::VideoCapture m_cap;
    std::string m_dev_node;
    int m_width;
    int m_height;
    bool m_is_initialized;
    std::mutex m_mutex;
};