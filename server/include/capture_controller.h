#pragma once

#include "capture_base.h"
#include "face_def.h"
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>

class FPSUtils;
class CaptureController{

public:
    CaptureController();


    ~CaptureController();

    bool init();
    bool start();
    void stop();
    void setParams(const CaptureMode& cur_mode,
            const std::string& dev_node = "/dev/video11",
            int width = 1920,
            int height = 1080,
            int fps = 30,
            const std::string& file_path = "");
    bool isRunning() const { return m_isRunning; }
private:
    void run();

    CaptureMode m_cur_mode;
    std::unique_ptr<CaptureBase> m_capture;
    std::unique_ptr<FPSUtils> m_fpsutils;
    std::atomic<bool> m_isRunning;
    std::thread m_capture_thread;
    std::mutex m_mutex;

    std::string m_dev_node;
    std::string m_file_path;
    int m_width;
    int m_height;
    int m_fps;



};