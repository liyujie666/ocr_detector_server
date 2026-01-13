#include "detect_thread.h"
#include "ocr_detector.h"
#include "async_queue.h"
#include "logger.h"
DetectThread::DetectThread():
    m_is_running(false),
    m_is_initialized(false)
{
    m_ocr_dectector = std::make_unique<OcrDetector>(DET_MODEL_PATH,REC_MODEL_PATH,3);
    
    m_res_640x640 = {
        {298, 1, 379, 115, "X"},
        {126, 316, 182, 399, "2"},
        {214, 2, 299, 115, "6"},
        {384, 316, 423, 370, "X"},
        {66, 165, 117, 230, "Z"},
        {435, 2, 499, 114, "h"},
        {552, 316, 606, 398, "h"},
        {291, 165, 338, 229, "X"},
        {54, 3, 101, 128, "("},
        {400, 165, 479, 268, "U"},
        {496, 2, 559, 114, "U"},
        {378, 3, 438, 112, "*"},
        {2, 2, 57, 101, "k"},
        {193, 165, 228, 239, "f"},
        {340, 165, 392, 269, "J"},
        {419, 434, 518, 624, "k"},
        {180, 316, 242, 399, "U"},
        {260, 316, 304, 394, "*"},
        {547, 2, 606, 113, "U"},
        {422, 316, 468, 398, "U"},
        {224, 164, 291, 267, "E"},
        {421, 317, 487, 399, "U"},
        {100, 3, 217, 135, "Q"},
        {288, 166, 342, 266, "^"},
        {116, 164, 195, 237, "O"},
        {455, 316, 505, 399, "U"},
        {266, 434, 438, 635, "Q"},
        {496, 2, 588, 114, "U"},
        {504, 316, 553, 398, "Y"},
        {495, 165, 603, 270, "O"},
        {323, 316, 384, 387, "O"},
        {224, 316, 261, 398, "U"},
        {304, 317, 324, 396, "l"},
        {385, 165, 403, 220, "'"}
    };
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
        result.objects = res;         // 暂时改用正确数据
        result.inference_time_ms = inferTime;
        m_dectec_result->push(std::move(result));
    }

}