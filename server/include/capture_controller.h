#pragma once

#include "capture_base.h"
#include "face_def.h"
#include "ffmpeg_codec.h"
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include "zmq_helper.h"
class FPSUtils;
class EncodeThread;
class DetectThread;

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
    void runFrame();
    void runResult();

    CaptureMode m_cur_mode;
    zmq::socket_t m_pub_socket;
    std::unique_ptr<CaptureBase> m_capture;
    std::unique_ptr<FPSUtils> m_fpsutils;
    std::unique_ptr<EncodeThread> m_encode_thread;              // 数据帧编码线程
    std::unique_ptr<DetectThread> m_detect_thread;              // 算法检测线程
    std::shared_ptr<AsyncQueue<BgrFrame>> m_encode_bgr_queue;    // 用于编码的帧队列
    std::shared_ptr<AsyncQueue<BgrFrame>> m_ocr_bgr_queue;       // 用于检测的帧队列
    std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> m_nv12_queue;
    std::shared_ptr<AsyncQueue<AVPacket>> m_pkt_queue;          // ffmpeg编码帧队列
    std::shared_ptr<AsyncQueue<RecognitionResult>> m_dectec_result;  // 检测结果队列 
    std::shared_ptr<AsyncQueue<BgrPacket>> m_compressed_queue;       // 压缩后的视频帧队列


    std::atomic<bool> m_isRunning;
    std::thread m_send_frame_thread;
    std::thread m_send_result_thread;
    std::mutex m_mutex;

    std::string m_dev_node;
    std::string m_file_path;
    int m_width;
    int m_height;
    int m_fps;

    


};