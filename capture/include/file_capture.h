#pragma once

#include "capture_base.h"
#include <chrono>
#include <string>
#include <vector>
#include <queue>
#include <mutex>
#include <atomic>
#include <thread>
#include <condition_variable>
#include <opencv2/opencv.hpp>
#include <filesystem>

#if __cplusplus < 201703L && defined(__linux__)
#include <experimental/filesystem>  
namespace std { namespace filesystem = experimental::filesystem; }
#endif

class FileCapture : public CaptureBase {
public:
    explicit FileCapture(const std::string& path);
    
    virtual ~FileCapture() noexcept override = default;

    bool init(std::shared_ptr<AsyncQueue<BgrFrame>> encode_bgr_queue,
            std::shared_ptr<AsyncQueue<BgrFrame>> ocr_bgr_queue,
            std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> nv12_queue) override;
    // bool captureFrame(cv::Mat& frame_bgr, std::vector<uint8_t>& frame_nv12) override;
    bool start() override;
    void captureFrame() override;
    void stop() override;
    void reset() override;

private:
    // 路径判断辅助函数
    bool isFile() const { return std::filesystem::is_regular_file(m_path); }
    bool isDirectory() const { return std::filesystem::is_directory(m_path); }
    
    // 辅助函数声明
    bool collectAllImagesInDir(std::vector<std::filesystem::path>& out_image_paths);
    bool initVideoMode();
    bool initImageMode();
    bool bgrToNV12(const cv::Mat& bgr, cv::Mat& nv12);
    void loadImgToCache();


private:
    std::filesystem::path m_path;          // 存储文件/文件夹路径
    std::shared_ptr<AsyncQueue<BgrFrame>> m_encode_bgr_queue;
    std::shared_ptr<AsyncQueue<BgrFrame>> m_ocr_bgr_queue;
    std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> m_nv12_queue;
    std::atomic<bool> m_is_running;  
    std::thread m_capture_thread; 
    std::mutex m_thread_mutex; 
    
    // 视频模式
    cv::VideoCapture m_cap;                // OpenCV 视频读取器
    cv::Mat m_video_frame_bgr;             // BGR 数据
    bool m_is_video_mode = false;          // 否为视频模式

    // 图片模式
    std::vector<std::filesystem::path> m_image_paths;
    std::vector<cv::Mat> m_bgr_cache;       // BGR 数据
    std::vector<cv::Mat> m_nv12_cache;      // NV12 数据
    size_t m_current_image_idx = 0;        // 当前图片索引
    std::mutex m_load_mutex;
    std::condition_variable m_cache_cv;
    std::atomic<bool> m_is_load_running;
    std::thread m_load_thread;
    const int CACHE_MAX = 60;
    const int CACHE_THRESHOLD = 20;
    int m_total_image_count;
    int m_load_image_idx;

    std::atomic<int> m_frame_id;
    
};