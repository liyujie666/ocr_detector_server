#include "detect_thread.h"
#include "ocr_detector.h"
#include "async_queue.h"
#include "logger.h"
DetectThread::DetectThread():
    m_is_running(false),
    m_is_initialized(false)
{
    m_ocr_dectector = std::make_unique<OcrDetector>(SCRIPT_PATH,MODEL_PATH);
}
DetectThread::~DetectThread(){
    stop();
}

bool DetectThread::init(std::shared_ptr<AsyncQueue<BgrFrame>> bgr_queue,
    std::shared_ptr<AsyncQueue<RecognitionResult>> dectec_result)
{
    if(!bgr_queue || !dectec_result){
        LOG_ERROR("队列未初始化");
        return false;
    }

    m_bgr_queue = bgr_queue;
    m_dectec_result = dectec_result;

    if(!m_ocr_dectector->init()){
        LOG_ERROR("OCR初始化失败");
        return false;
    }

    m_is_initialized = true;
    return true;
}
bool DetectThread::start(){
    if(m_is_running) return false;
    std::lock_guard<std::mutex> locker(m_mutex);

    m_is_running = true;
    m_detect_thread = std::thread(&DetectThread::run,this);
    return true;
}
void DetectThread::stop(){
    if(!m_is_running) return;
    std::lock_guard<std::mutex> locker(m_mutex);

    m_is_running = false;
    m_is_initialized = false;
    if(m_detect_thread.joinable()){
        m_detect_thread.join();
    }

    LOG_INFO("OCR线程已退出");
}

void DetectThread::run(){
    if(!m_is_initialized){
        LOG_WARN("线程未初始化");
        return;
    }

    LOG_INFO("OCR线程开始识别");

    BgrFrame bgrFrame;
    RecognitionResult result;
    uint32_t inferTime;
    while(m_is_running.load()){

        if(!m_bgr_queue->pop(bgrFrame)){
            LOG_WARN("出队失败");
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        std::vector<DetectionObject> res = m_ocr_dectector->detect(bgrFrame.data,inferTime);
        
        if(res.empty()){
            LOG_WARN("当前OCR识别结果为空");
            continue;
        }
        result.frame_id = bgrFrame.id;
        result.objects = res;
        result.inference_time_ms = inferTime;
        m_dectec_result->push(std::move(result));
    }

}