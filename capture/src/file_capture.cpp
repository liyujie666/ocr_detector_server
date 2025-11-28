#include "file_capture.h"
#include "logger.h"
#include <algorithm>
#include <errno.h>

const std::vector<std::string> SUPPORTED_IMAGE_EXTS = {
    ".jpg", ".jpeg", ".png", ".bmp", ".ppm", ".pgm", ".tif", ".tiff"
}; 

FileCapture::FileCapture(const std::string& path)
    : m_path(path), 
    m_current_image_idx(0), 
    m_is_video_mode(false),
    m_frame_id(0)
{
}

bool FileCapture::init(std::shared_ptr<AsyncQueue<BgrFrame>> encode_bgr_queue,
    std::shared_ptr<AsyncQueue<BgrFrame>> ocr_bgr_queue,
    std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> nv12_queue) 
{
    m_encode_bgr_queue = encode_bgr_queue;
    m_ocr_bgr_queue = ocr_bgr_queue;
    m_nv12_queue = nv12_queue;

    m_is_running = false;
    if(isFile()){
        if(!initVideoMode()) return false;
    }else if (isDirectory()){
        if(!initImageMode()) return false;
    }else{
        LOG_ERROR("无效路径（非文件/文件夹）：%s", m_path.string().c_str());
        return false;
    }
    m_is_running = true;
    return true;
}

// bool FileCapture::captureFrame(cv::Mat& frame_bgr,std::vector<uint8_t>& frame_nv12) {
//     if (!m_is_running) {
//         LOG_WARN("采集已停止");
//         return false;
//     }

//     // 视频模式
//     if (m_is_video_mode) {
//         if (!m_cap.read(m_video_frame_bgr)) {
//             m_cap.set(cv::CAP_PROP_POS_FRAMES, 0); // 循环播放
//             if (!m_cap.read(m_video_frame_bgr)) {
//                 LOG_ERROR("视频读取失败");
//                 return false;
//             }
//         }
//         cv::Mat video_nv12;
//         if (!bgrToNV12(m_video_frame_bgr, video_nv12)) {  // 调用手动转换函数
//             LOG_ERROR("视频帧转 NV12 失败");
//             return false;
//         }
//         frame_bgr = m_video_frame_bgr.clone();
//         frame_nv12.assign(video_nv12.data, video_nv12.data + video_nv12.total());
//         return true;
//     }

//     // 图片模式
//     std::lock_guard<std::mutex> lock(m_load_mutex);
//     if (m_nv12_cache.empty()) {
//         LOG_ERROR("图片列表为空");
//         return false;
//     }
//     // 获取当前图片并循环索引
//     // cv::Mat current_bgr = m_bgr_cache[m_current_image_idx];
//     cv::Mat current_nv12 = m_nv12_cache[m_current_image_idx];
//     // frame_bgr = current_bgr.clone();
//     frame_nv12.assign(current_nv12.data, current_nv12.data + current_nv12.total());
//     m_current_image_idx = (m_current_image_idx + 1) % m_nv12_cache.size();
//     return true;
// }


bool FileCapture::start(){
    std::lock_guard<std::mutex> locker(m_thread_mutex);
    if(!m_is_running.load()) return false;
    m_is_running.store(true);
    m_capture_thread = std::thread(&FileCapture::captureFrame,this);
    return true;
}

void FileCapture::captureFrame(){
    BgrFrame bgrFrameEncode,bgrFrameOcr;
    std::vector<uint8_t> frame_nv12;

    if (m_is_video_mode) {
        while(m_is_running.load(std::memory_order_acquire)){
            if (!m_cap.read(m_video_frame_bgr)) {
                m_cap.set(cv::CAP_PROP_POS_FRAMES, 0); // 循环播放
                if (!m_cap.read(m_video_frame_bgr)) {
                    LOG_ERROR("视频读取失败");
                    break;
                }
            }
            cv::Mat video_nv12;
            if (!bgrToNV12(m_video_frame_bgr, video_nv12)) {  // 调用手动转换函数
                LOG_ERROR("视频帧转 NV12 失败");
                break;
            }
            frame_nv12.assign(video_nv12.data, video_nv12.data + video_nv12.total());

            BgrFrame bgrFrame;
            bgrFrame.id = m_frame_id++;
            bgrFrame.data = m_video_frame_bgr.clone();

            if(!m_video_frame_bgr.empty()) m_encode_bgr_queue->push(std::move(bgrFrame));
            if(!frame_nv12.empty())m_nv12_queue->push(std::move(frame_nv12));
            frame_nv12.clear();

        }
    }else{
        // 图片模式
        while(m_is_running.load(std::memory_order_acquire)){
            auto frame_start = std::chrono::steady_clock::now();
            { 
                std::unique_lock<std::mutex> lock(m_load_mutex);
                if (m_bgr_cache.empty()) {
                    LOG_ERROR("图片列表为空");
                    break;
                }
                
                bgrFrameEncode.id = m_frame_id;
                bgrFrameEncode.data = m_bgr_cache[m_current_image_idx];

                bgrFrameOcr.id = m_frame_id;
                bgrFrameOcr.data = m_bgr_cache[m_current_image_idx];

                m_current_image_idx = (m_current_image_idx + 1) % m_bgr_cache.size();
            } 

            m_encode_bgr_queue->push(std::move(bgrFrameEncode));
            m_ocr_bgr_queue->push(std::move(bgrFrameOcr));
            m_frame_id++;
            //std::cout << "m_frame_id : " << m_frame_id << std::endl;

            auto frame_end = std::chrono::steady_clock::now();
            auto frame_duration = std::chrono::duration_cast<std::chrono::milliseconds>(frame_end - frame_start).count();
            int sleep_ms = m_interval_ms - frame_duration;
            if (sleep_ms > 0) {
                std::this_thread::sleep_for(std::chrono::milliseconds(sleep_ms));
            }
        }

    }

    
}
void FileCapture::stop(){
    m_is_running = false;
    m_is_load_running = false;

    if(m_load_thread.joinable()) m_load_thread.join();
    if(m_capture_thread.joinable()) m_capture_thread.join();
    if (m_cap.isOpened()) m_cap.release();

    std::lock_guard<std::mutex> lock(m_load_mutex);
    m_bgr_cache.clear();
    m_nv12_cache.clear();
    m_image_paths.clear();
    m_frame_id = 0;
    LOG_INFO("采集停止（%s模式）", m_is_video_mode ? "视频" : "图片");
}

void FileCapture::reset(){
     m_current_image_idx = 0;
    if (m_is_video_mode && m_cap.isOpened()) {
        m_cap.set(cv::CAP_PROP_POS_FRAMES, 0);
        LOG_INFO("视频模式重置到第一帧");
    } else {
        initImageMode(); // 图片模式重新扫描文件夹
    }
}

static bool isSupportedImage(const std::filesystem::path& file_path){
    std::string ext = file_path.extension().string();
    std::transform(ext.begin(),ext.end(),ext.begin(),::tolower);
    return std::find(SUPPORTED_IMAGE_EXTS.begin(), SUPPORTED_IMAGE_EXTS.end(), ext) != SUPPORTED_IMAGE_EXTS.end();
}

bool FileCapture::collectAllImagesInDir(std::vector<std::filesystem::path>& out_image_paths){
    out_image_paths.clear();
    try
    {
        if(!std::filesystem::exists(m_path)){
            LOG_ERROR("路径不存在：%s",m_path.string().c_str());
            return false;
        }

        // 遍历文件夹
        for (const auto& entry : std::experimental::filesystem::directory_iterator(m_path)) {
            if (std::experimental::filesystem::is_regular_file(entry) &&
                isSupportedImage(entry.path())) {
                out_image_paths.emplace_back(entry.path());
            }
        }

        if(out_image_paths.empty()){
            LOG_ERROR("文件夹内无有效图片：%s", m_path.string().c_str());
            return false;
        }

        // 按文件名排序
        std::sort(out_image_paths.begin(),out_image_paths.end(),[](const auto& a,const auto& b){
            return a.filename().string() < b.filename().string();
        });

        LOG_INFO("找到 %d 张有效图片", out_image_paths.size());
        return true;
        
    }
    catch (const std::filesystem::filesystem_error& e) {
        LOG_ERROR("遍历文件夹失败：%s(错误：{})", m_path.string().c_str(), e.what());
        return false;
    }
    
}
bool FileCapture::initVideoMode(){
    m_cap.open(m_path.string());
    if(!m_cap.isOpened()){
        LOG_ERROR("无法打开视频：%s", m_path.string().c_str());
        return false;
    }

    m_is_video_mode = true;
    LOG_INFO("视频模式初始化成功：{}（{}x{}）",
             m_path.string(),
             static_cast<int>(m_cap.get(cv::CAP_PROP_FRAME_WIDTH)),
             static_cast<int>(m_cap.get(cv::CAP_PROP_FRAME_HEIGHT)));
    return true;

}
bool FileCapture::initImageMode(){
    if(!collectAllImagesInDir(m_image_paths)){
        return false;
    }

    // 预加载第一批图片
    m_bgr_cache.clear();
    m_total_image_count = m_image_paths.size();
    m_current_image_idx = 0;
    m_load_image_idx = 0;

    int first_cache_batch = std::min(CACHE_THRESHOLD,m_total_image_count);
    
    for(int i=0;i < first_cache_batch;++i){
        cv::Mat img_bgr = cv::imread(m_image_paths[i].string(),cv::IMREAD_COLOR);
        if(img_bgr.empty()){
            LOG_WARN("跳过无效图片：%s", m_image_paths[i].string().c_str());
            continue;
        }
        std::lock_guard<std::mutex> locker(m_load_mutex);
        m_bgr_cache.emplace_back(img_bgr);
        m_load_image_idx++;
    }

    if (m_bgr_cache.empty()) {
        LOG_ERROR("无可用图片");
        return false;
    }

    // 启动异步加载
    m_is_load_running = true;
    m_load_thread = std::thread(&FileCapture::loadImgToCache,this);

    LOG_INFO("图片模式预加载成功：%d 张图片", m_bgr_cache.size());

    return true;

}

bool FileCapture::bgrToNV12(const cv::Mat& bgr, cv::Mat& nv12) {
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
    #pragma omp parallel for num_threads(2)  // RK3576双核A72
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


void FileCapture::loadImgToCache(){
    
    for(int i = m_load_image_idx;i < m_total_image_count && m_is_load_running;++i){
        cv::Mat img_bgr = cv::imread(m_image_paths[i].string(),cv::IMREAD_COLOR);
        if(img_bgr.empty()){
            LOG_WARN("跳过无效图片：%s", m_image_paths[i].string().c_str());
            continue;
        }

        std::lock_guard<std::mutex> locker(m_load_mutex);
        m_bgr_cache.emplace_back(img_bgr);
        m_load_image_idx++;

        //std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    m_is_load_running = false;
    LOG_INFO("所有图片加载完成（共加载%d张），后台线程退出", m_load_image_idx);

}