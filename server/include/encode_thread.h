#pragma once
#include "opencv2/opencv.hpp"
#include <memory>
#include <thread>
#include <atomic>
#include <mutex>
#include <vector>

class FFmpegCodec;
class AVPacket;
struct CodecParams;
struct BgrFrame;
struct BgrPacket;
template<typename T>
class AsyncQueue;

class EncodeThread{
public:
    EncodeThread();
    ~EncodeThread();

    bool init_camera_params(const CodecParams& codec_params,std::shared_ptr<AsyncQueue<AVPacket>> pkt_queue,
                std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> nv12_queue);
    bool init_file_params(std::shared_ptr<AsyncQueue<BgrFrame>> bgr_queue,
                std::shared_ptr<AsyncQueue<BgrPacket>> compressed_queue,
                const std::string& format = ".jpg",int quality = 80,int width = 2400,int height = 2000);
    bool start();
    void stop();
    void flush();
private:
    void run();
    void runCamera();
    void runFile();

private:
    std::unique_ptr<FFmpegCodec> m_ffmpeg_encoder;
    std::shared_ptr<AsyncQueue<AVPacket>> m_pkt_queue;
    std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> m_nv12_queue;
    std::shared_ptr<AsyncQueue<BgrFrame>> m_bgr_queue;
    std::shared_ptr<AsyncQueue<BgrPacket>> m_compressed_queue; 
    std::string m_compress_format;
    std::vector<int> m_file_encode_params;
    std::atomic<bool> m_is_running;
    std::thread m_encode_thread;
    std::mutex m_mutex;

    bool m_is_camera_type_inited;
    bool m_is_file_type_inited;
    int m_width;
    int m_height;
};