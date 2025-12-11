#include "cv_capture.h"
#include "logger.h"

CVCapture::CVCapture(const std::string& dev_node,int width,int height):
        m_dev_node(dev_node),
        m_width(width),
        m_height(height),
        m_is_initialized(false)
{

}
CVCapture::~CVCapture(){
    close();
}
bool CVCapture::init(){
    std::lock_guard<std::mutex> lock(m_mutex);

    m_cap.open(31, cv::CAP_V4L2);
    if (!m_cap.isOpened()) {
        LOG_ERROR("Failed to open the camera %s", m_dev_node);
        return false;
    }

    m_cap.set(cv::CAP_PROP_FRAME_WIDTH, m_width);
    m_cap.set(cv::CAP_PROP_FRAME_HEIGHT, m_height);

    m_is_initialized = true;
    return true;
}
bool CVCapture::captureFrame(cv::Mat& bgr_frame,cv::Mat& nv12_frame){
    std::lock_guard<std::mutex> lock(m_mutex);
    if (!m_is_initialized) return false;
    return m_cap.read(bgr_frame);  
}
void CVCapture::close(){
    std::lock_guard<std::mutex> lock(m_mutex);
    if (m_cap.isOpened())
        m_cap.release();
    m_is_initialized = false;
}

bool CVCapture::bgrToNV12(const cv::Mat& bgr, cv::Mat& nv12) {
    if (bgr.empty() || bgr.type() != CV_8UC3) return false;
    
    int width = bgr.cols, height = bgr.rows;
    int y_size = width * height;
    int uv_size = y_size / 4;
    
    nv12.create(height * 3 / 2, width, CV_8UC1);
    
    // 步骤1：BGR→I420
    cv::Mat yuv420p;
    cvtColor(bgr, yuv420p, cv::COLOR_BGR2YUV_I420);
    
    uint8_t* y_src = yuv420p.data;
    uint8_t* u_src = y_src + y_size;
    uint8_t* v_src = u_src + uv_size;
    uint8_t* dst_y = nv12.data;
    uint8_t* dst_uv = dst_y + y_size;
    
    // 步骤2：NEON加速 - 复制Y平面（已优化）
    memcpy(dst_y, y_src, y_size);
    
    // 步骤3：NEON加速UV交错
    #pragma omp parallel for num_threads(2)  
    for (int i = 0; i < uv_size; i += 16) {
        int remaining = uv_size - i;
        int process_len = std::min(16, remaining);
        
        // 加载16字节的U和V
        uint8x16_t u_vec = vld1q_u8(u_src + i);
        uint8x16_t v_vec = vld1q_u8(v_src + i);
        
        // 交错UV: [U0,V0,U1,V1,...]
        uint8x16x2_t uv_vec = vzipq_u8(u_vec, v_vec);
        
        // 存储交错结果
        if (process_len == 16) {
            vst1q_u8(dst_uv + i*2, uv_vec.val[0]);     // 前16字节
            vst1q_u8(dst_uv + i*2 + 16, uv_vec.val[1]); // 后16字节
        } else {
            // 处理剩余不足16字节
            for (int j = 0; j < process_len; ++j) {
                dst_uv[i*2 + j*2] = u_src[i + j];
                dst_uv[i*2 + j*2 + 1] = v_src[i + j];
            }
        }
    }
    
    return true;
}