#pragma once
#include <thread>
#include <mutex>
#include <atomic>
#include <vector>
#include <memory>
#include <opencv2/opencv.hpp>

class OcrDetector;
struct DetectionObject;
struct BgrFrame;
struct RecognitionResult;
template<typename T>
class AsyncQueue;

class DetectThread{
public:
    DetectThread();
    ~DetectThread();

    bool init(std::shared_ptr<AsyncQueue<BgrFrame>> bgr_queue,std::shared_ptr<AsyncQueue<RecognitionResult>> dectec_result);
    bool start();
    void stop();

private:
    void run();
    
    std::unique_ptr<OcrDetector> m_ocr_dectector;
    std::shared_ptr<AsyncQueue<BgrFrame>> m_bgr_queue;
    std::shared_ptr<AsyncQueue<RecognitionResult>> m_dectec_result;
    std::thread m_detect_thread;
    std::atomic<bool> m_is_running;
    std::atomic<bool> m_is_initialized;
    std::mutex m_mutex;

    const std::string SCRIPT_PATH = "/home/cat/ocr";
    const std::string MODEL_PATH = "/root/MyProjects/model/best_1014.rknn";
    const std::string DET_MODEL_PATH = "/home/cat/projects/ocr_detector/model/ppocrv4_det.rknn";
    const std::string REC_MODEL_PATH = "/home/cat/projects/ocr_detector/model/ppocrv4_rec.rknn";
    std::vector<DetectionObject> m_res_640x640;


};
