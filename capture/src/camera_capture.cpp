#include "camera_capture.h"
#include "async_queue.h"
#include "logger.h"

CameraCapture::CameraCapture(const std::string& dev_path, int width, int height,CameraType type) 
        : m_dev_path(dev_path), 
        m_width(width), 
        m_height(height),
        m_cur_type(type),
        m_is_running(false),
        m_frame_id(0)
{

}

CameraCapture::~CameraCapture() {
    stop();
    LOG_INFO("CameraCapture 析构完成");
}
bool CameraCapture::init(std::shared_ptr<AsyncQueue<BgrFrame>> encode_bgr_queue,
            std::shared_ptr<AsyncQueue<BgrFrame>> ocr_bgr_queue,
            std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> nv12_queue)
{
    if (!encode_bgr_queue || !ocr_bgr_queue || !nv12_queue) {
        LOG_ERROR("CameraCapture 初始化失败：队列指针为空");
        return false;
    }

    m_encode_bgr_queue = encode_bgr_queue;
    m_ocr_bgr_queue = ocr_bgr_queue;
    m_nv12_queue = nv12_queue;

    if(m_cur_type == CameraType::V4L2){
        m_v4l2_capture = std::make_unique<V4L2Capture>(m_dev_path,m_width,m_height);
        return m_v4l2_capture->init();
    }else if(m_cur_type == CameraType::OPENCV){
        m_cv_capture = std::make_unique<CVCapture>(m_dev_path,m_width,m_height);
        return m_cv_capture->init();
    }

    return false;
}

void CameraCapture::captureFrame(){
    BgrFrame bgrFrame;
    std::vector<uint8_t> frame_nv12;
    
    while(m_is_running.load(std::memory_order_acquire)){
        bool ok = m_v4l2_capture->captureFrame(bgrFrame.data,frame_nv12);
        if(ok){
            
            bgrFrame.id = m_frame_id;
            if(!bgrFrame.data.empty()) {
                //ocrFrame = bgrFrame;
                //m_encode_bgr_queue->push(std::move(bgrFrame));
                m_ocr_bgr_queue->push(std::move(bgrFrame));
            }
            // TODO m_ocr_bgr_queue

            if(!frame_nv12.empty())m_nv12_queue->push(std::move(frame_nv12));
            m_frame_id++;
        }  
    }
    LOG_INFO("CameraCapture 生产线程退出");
}

bool CameraCapture::start(){
    std::lock_guard<std::mutex> locker(m_thread_mutex);
    if(m_is_running.load()) return false;
    m_is_running.store(true);
    m_capture_thread = std::thread(&CameraCapture::captureFrame,this);
    return true;
}

void CameraCapture::stop(){
    std::lock_guard<std::mutex> locker(m_thread_mutex);
    if(!m_is_running.load()) return;
    m_is_running.store(false, std::memory_order_release);
    if (m_capture_thread.joinable()) {
        m_capture_thread.join();
    }
    if(m_v4l2_capture) m_v4l2_capture->close();
    if(m_cv_capture) m_cv_capture->close();
}

void CameraCapture::reset(){
    stop();
    if(m_v4l2_capture) m_v4l2_capture.reset();
    if(m_cv_capture) m_cv_capture.reset();
    m_dev_path.clear();
    m_width = 0;
    m_height = 0;
    m_cur_type = CameraType::NONE;  
}