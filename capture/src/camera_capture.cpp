#include "camera_capture.h"

CameraCapture::CameraCapture(const std::string& dev_path, int width, int height,CameraType type) 
        : m_dev_path(dev_path), 
        m_width(width), 
        m_height(height),
        m_cur_type(type) 
{}

bool CameraCapture::init(){
    if(m_cur_type == CameraType::V4L2){
        m_v4l2_capture = std::make_unique<V4L2Capture>(m_dev_path,m_width,m_height);
    } 
    if(m_v4l2_capture){
        return m_v4l2_capture->init();
    }
    return false;
}
bool CameraCapture::captureFrame(cv::Mat& frame_bgr,std::vector<uint8_t>& frame_nv12){
    if(m_v4l2_capture){
        return m_v4l2_capture->captureFrame(frame_bgr,frame_nv12);
    }
    return false;
}
void CameraCapture::stop(){
    if(m_v4l2_capture){
        m_v4l2_capture->stop();
    }
}

void CameraCapture::reset(){
    stop();
    m_v4l2_capture.reset();
    m_dev_path.clear();
    m_width = 0;
    m_height = 0;
    m_cur_type = CameraType::NONE;  
}