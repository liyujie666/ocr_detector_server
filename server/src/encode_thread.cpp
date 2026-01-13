#include "encode_thread.h"
#include "ffmpeg_codec.h"
#include "async_queue.h"
#include "ocr_detector.h"
#include "logger.h"
#include "face_def.h"
EncodeThread::EncodeThread():m_is_running(false),
    m_is_camera_type_inited(false),
    m_is_file_type_inited(false)
{
    m_ffmpeg_encoder = std::make_unique<FFmpegCodec>();
    // temp
    m_ocr_detector = std::make_unique<OcrDetector>(DET_MODEL_PATH,REC_MODEL_PATH,3);
}
EncodeThread::~EncodeThread(){
    stop();
}

bool EncodeThread::init_camera_params(const CodecParams& codec_params,std::shared_ptr<AsyncQueue<AVPacket>> pkt_queue,
                std::shared_ptr<AsyncQueue<std::vector<uint8_t>>> nv12_queue)
{
    LOG_DEBUG("");
    if(!pkt_queue || !nv12_queue){
        LOG_ERROR("队列未创建");
        return false;
    }

    m_pkt_queue = pkt_queue;
    m_nv12_queue = nv12_queue;

    if(!m_ffmpeg_encoder->initEncoder(codec_params)){
        LOG_ERROR("编码器初始化失败");
        return false;
    }
    m_is_camera_type_inited = true;
    return true;

}

bool EncodeThread::init_file_params(std::shared_ptr<AsyncQueue<BgrFrame>> bgr_queue,
                std::shared_ptr<AsyncQueue<BgrPacket>> compressed_queue,
                std::shared_ptr<AsyncQueue<RecognitionResult>> dectec_result,
                const std::string& format,int quality,int width,int height){
    if(!bgr_queue || !compressed_queue){
        LOG_ERROR("队列未创建");
        return false;
    }
    m_bgr_queue = bgr_queue;
    m_compressed_queue = compressed_queue;
    m_dectec_result = dectec_result;        // temp
    m_compress_format = format;
    m_width = width;
    m_height = height;
    m_file_encode_params.clear();


    if (format == ".jpg" || format == ".jpeg") {
        m_file_encode_params.push_back(cv::IMWRITE_JPEG_QUALITY);
        m_file_encode_params.push_back(quality);
    } else if (format == ".png") {
        m_file_encode_params.push_back(cv::IMWRITE_PNG_COMPRESSION);
        m_file_encode_params.push_back(quality); 
    } else {
        LOG_WARN("不支持的压缩格式: %s, 将使用默认的 JPG 格式", format.c_str());
        m_compress_format = ".jpg";
        m_file_encode_params.push_back(cv::IMWRITE_JPEG_QUALITY);
        m_file_encode_params.push_back(80);
    }

    // temp
    if(!m_ocr_detector->init()){
        LOG_ERROR("OCR 模型初始化失败");
        return false;
    }


    m_is_file_type_inited = true;
    return true;

}
bool EncodeThread::start(){
    if(m_is_running.load()) {
        LOG_WARN("编码线程已在运行");
        return false;
    }
    std::lock_guard<std::mutex> locker(m_mutex);
    
    m_is_running.store(true);
    m_encode_thread = std::thread(&EncodeThread::run,this);
    LOG_INFO("编码线程已启动");
    return true;
}
void EncodeThread::stop(){
    if(!m_is_running.load()) return;
    std::lock_guard<std::mutex> locker(m_mutex);
    
    m_is_running.store(false);
    if(m_encode_thread.joinable()){
        m_encode_thread.join();
    }

   if(m_ffmpeg_encoder){
        m_ffmpeg_encoder->releaseEncoder();
   }

    if(m_ocr_detector){
        m_ocr_detector->release();
    }

    if(m_pkt_queue) {
        m_pkt_queue->stop();
        m_pkt_queue->clear();
    }
    if(m_nv12_queue) {
        m_nv12_queue->stop();
        m_nv12_queue->clear();
    }
    if(m_compressed_queue) {
        m_compressed_queue->stop();
        m_compressed_queue->clear();
    }

}


void EncodeThread::flush(){
    std::lock_guard<std::mutex> locker(m_mutex);
    if(!m_is_running.load() || !m_pkt_queue) return;

    std::vector<AVPacket*> out_pkts;

    if(m_ffmpeg_encoder->flushEncoder(out_pkts)){
        for(AVPacket* pkt : out_pkts){
            m_pkt_queue->push(std::move(*pkt));
        }
    }else{
        LOG_ERROR("编码器刷新失败");
        out_pkts.clear();
        return;
    }

}
void EncodeThread::run(){
    
    if(m_is_camera_type_inited){
        runCamera();
    }else if(m_is_file_type_inited){
        runFile();
    }
    
    LOG_INFO("编码线程退出");
}

void EncodeThread::runCamera(){
    std::vector<uint8_t> frame_nv12;
    AVPacket* pkt = nullptr;

    while(m_is_running.load()){
        if(!m_nv12_queue->pop(frame_nv12)){
            std::this_thread::sleep_for(std::chrono::microseconds(10));
            continue;
        }

        if (frame_nv12.empty()) {
            continue;
        }

        pkt = av_packet_alloc();
        if(m_ffmpeg_encoder->encode(frame_nv12,&pkt)){
            if(pkt != nullptr){
                LOG_INFO("[ffmpeg] encode a frame");
                if (!m_pkt_queue->push(std::move(*pkt))) {
                    LOG_WARN("编码输出队列已满，丢弃一个包");
                }
            }
        }else{
            LOG_ERROR("当前帧编码失败");
        }
        
        if(pkt){
            av_packet_free(&pkt);
        }
    }
    
    LOG_INFO("编码线程正在刷新编码器缓存");
    flush();
}

// void EncodeThread::runFile(){

//     BgrFrame bgrFrame;
//     BgrPacket bgrPacket;

//     while(m_is_running.load()){
//         if(!m_bgr_queue->pop(bgrFrame)){
//             std::this_thread::sleep_for(std::chrono::microseconds(10));
//             continue;
//         }

//         if(bgrFrame.data.empty()){
//             continue;
//         }

//         bgrPacket.id = bgrFrame.id;
//         bgrPacket.data.clear();
//         cv::Mat resized;
//         cv::resize(bgrFrame.data, resized, cv::Size(m_width, m_height));
//         auto startTime = std::chrono::steady_clock::now();

//         if(!cv::imencode(m_compress_format,resized,bgrPacket.data,m_file_encode_params)){
//             LOG_ERROR("当前帧压缩失败");
//             continue;
//         }
//         auto endTime = std::chrono::steady_clock::now();
//         auto duration = std::chrono::duration_cast<std::chrono::microseconds>(endTime - startTime).count();
//         //LOG_INFO("编码耗时：%.2f ms",duration / 1000.0);

//         if(!m_compressed_queue->push(std::move(bgrPacket))){
//             LOG_ERROR("当前帧入队失败");
//         }
//         //LOG_INFO("image compressed queue size : %d",m_compressed_queue->size());
//     }
// }
// temp
void EncodeThread::runFile(){

    BgrFrame bgrFrame;
    BgrPacket bgrPacket;
    RecognitionResult result;
    uint32_t inferTime;
    while(m_is_running.load()){
        if(!m_bgr_queue->pop(bgrFrame)){
            std::this_thread::sleep_for(std::chrono::microseconds(10));
            continue;
        }

        if(bgrFrame.data.empty()){
            continue;
        }

        // ocr检测
        std::vector<DetectionObject> res = m_ocr_detector->detect(bgrFrame.data,inferTime);
        if(res.empty()){
            LOG_WARN("当前OCR识别结果为空");
            continue;
        }
        result.frame_id = bgrFrame.id;
        result.objects = res;         // 暂时改用正确数据
        result.inference_time_ms = inferTime;
        m_dectec_result->push(std::move(result));

        bgrPacket.id = bgrFrame.id;
        bgrPacket.data.clear();
        cv::Mat resized;
        cv::resize(bgrFrame.data, resized, cv::Size(m_width, m_height));
        auto startTime = std::chrono::steady_clock::now();

        if(!cv::imencode(m_compress_format,resized,bgrPacket.data,m_file_encode_params)){
            LOG_ERROR("当前帧压缩失败");
            continue;
        }
        auto endTime = std::chrono::steady_clock::now();
        auto duration = std::chrono::duration_cast<std::chrono::microseconds>(endTime - startTime).count();
        //LOG_INFO("编码耗时：%.2f ms",duration / 1000.0);

        if(!m_compressed_queue->push(std::move(bgrPacket))){
            LOG_ERROR("当前帧入队失败");
        }
        //LOG_INFO("image compressed queue size : %d",m_compressed_queue->size());
    }
}