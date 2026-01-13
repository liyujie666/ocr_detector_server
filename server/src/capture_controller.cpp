#include "capture_controller.h"
#include "camera_capture.h"
#include "file_capture.h"
#include "encode_thread.h"
#include "detect_thread.h"
#include "fps_utils.h"
#include "logger.h"

CaptureController::CaptureController():
    m_isRunning(false)
{
    m_encode_bgr_queue = std::make_shared<AsyncQueue<BgrFrame>>(120,false);
    m_ocr_bgr_queue = std::make_shared<AsyncQueue<BgrFrame>>(120,false);
    m_nv12_queue = std::make_shared<AsyncQueue<std::vector<uint8_t>>>(120,false);
    m_dectec_result = std::make_shared<AsyncQueue<RecognitionResult>>(120,false);
    m_encode_thread = std::make_unique<EncodeThread>();
    m_detect_thread = std::make_unique<DetectThread>();
    m_fpsutils = std::make_unique<FPSUtils>(1000,2000);
    
}

CaptureController::~CaptureController(){
    stop();
    // 关闭队列
    if(m_encode_bgr_queue) m_encode_bgr_queue->stop();
    if(m_ocr_bgr_queue) m_ocr_bgr_queue->stop();
    if(m_nv12_queue) m_nv12_queue->stop();
    if(m_compressed_queue) m_compressed_queue->stop();
    if(m_pkt_queue) m_pkt_queue->stop();
    
}
void CaptureController::setParams(const CaptureMode& cur_mode,
            const std::string& dev_node,
            int width,
            int height,
            int fps,
            const std::string& file_path)
{
    m_cur_mode = cur_mode;
    m_dev_node = dev_node;
    m_width = width;
    m_height = height;
    m_fps = fps;
    m_file_path = file_path;
}


bool CaptureController::init(){
    LOG_DEBUG("采集初始化");
    if(m_cur_mode == CaptureMode::MODE_CAMERA){
        m_capture = std::make_unique<CameraCapture>(m_dev_node,m_width,m_height,CameraType::V4L2); 
        m_pkt_queue = std::make_shared<AsyncQueue<AVPacket>>(120,false);
        // 初始化摄像头数据编码线程
        CodecParams params;
        params.width = m_width;
        params.height = m_height;
        params.fps = m_fps;
        params.bitrate = 300;
        params.codec_type = CodecType::H264;
        params.hw_enable = false;
        if(!m_encode_thread->init_camera_params(params,m_pkt_queue,m_nv12_queue)) {
            LOG_ERROR("init_camera_params failed");
            return false;
        }
        LOG_DEBUG("编码线程初始化成功");
    }else if(m_cur_mode == CaptureMode::MODE_FILE){
        m_capture = std::make_unique<FileCapture>(m_file_path);
        m_compressed_queue = std::make_shared<AsyncQueue<BgrPacket>>(120,false);
        // 初始化文件数据编码线程
        if(!m_encode_thread->init_file_params(m_encode_bgr_queue,m_compressed_queue,m_dectec_result,".jpg",60,m_width,m_height)) return false;

    }

    // 初始化采集设备
    if(!m_capture->init(m_encode_bgr_queue,m_ocr_bgr_queue,m_nv12_queue)) {
        LOG_ERROR("init capturer failed");
        return false;
    }
    m_capture->setFps(m_fps);
    LOG_DEBUG("采集设备初始化成功");
    // 初始化OCR检测线程
    //if(!m_detect_thread->init(m_ocr_bgr_queue,m_dectec_result)) return false;

    return true;
}
bool CaptureController::start(){
    if(m_isRunning) return false;
    std::lock_guard<std::mutex> locker(m_mutex);

    ZMQHelper& zmqHelper = ZMQHelper::getInstance();
    m_pub_socket = zmqHelper.create_pub_socket(SERVER_PUB_ADDR);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    // 开启采集线程
    m_capture->start();
    // 开启OCR检测线程
    //m_detect_thread->start();
    // 开启编码线程
    m_encode_thread->start();
    // 开启发送线程
    m_isRunning = true;
    m_send_frame_thread = std::thread(&CaptureController::runFrame,this);
    m_send_result_thread = std::thread(&CaptureController::runResult,this);
    return true;
}
void CaptureController::stop(){
    if(!m_isRunning) return;
    std::lock_guard<std::mutex> locker(m_mutex);
    
    // 关闭发送线程
    m_isRunning = false;
    if(m_send_frame_thread.joinable()){
        m_send_frame_thread.join();
    }
    // 关闭检测线程
    if(m_send_result_thread.joinable()){
        m_send_result_thread.join();
    }
    // 关闭采集线程
    if(m_capture){
        if(m_cur_mode == CaptureMode::MODE_CAMERA){
            m_capture->reset();
        }else if(m_cur_mode == CaptureMode::MODE_FILE){
            m_capture->stop();
            std::cout << "图片采集已关闭" << std::endl;
        }

        m_capture.reset();
    }

    // 关闭编码线程
    if(m_encode_thread){
        m_encode_thread->stop();
    }
    // 关闭检测线程
    if(m_detect_thread){
        m_detect_thread->stop();
    }

    m_pub_socket.close();
    // 清空队列
    if(m_encode_bgr_queue) m_encode_bgr_queue->clear();
    if(m_ocr_bgr_queue) m_ocr_bgr_queue->clear();
    if(m_nv12_queue) m_nv12_queue->clear();
    if(m_compressed_queue) m_compressed_queue->clear();
    if(m_pkt_queue) m_pkt_queue->clear();

}

void CaptureController::runFrame(){
    LOG_INFO("开始采集摄像头采集");

    // AVPacket encoded_pkt;
    BgrPacket bgrPacket;
    int intevalMs = 1000 / m_fps; 
    const int MAX_QUEUE_SIZE = 5;

    // 初始化PUB ZMQ socket
    ZMQHelper& zmqHelper = ZMQHelper::getInstance();
    while(m_isRunning.load()){

        auto frameStartTime = std::chrono::steady_clock::now(); 

        // 丢弃旧帧
        while (m_compressed_queue->size() > MAX_QUEUE_SIZE) {
            BgrPacket discard_img; ;
            if (m_compressed_queue->pop(discard_img)) {
            }
            m_fpsutils->tickFail();
        }

        if(!m_compressed_queue->pop(bgrPacket)){
             std::this_thread::sleep_for(std::chrono::milliseconds(10));
             continue;
        }

        //std::cout << "image id: " << bgrPacket.id << std::endl;
        // 构造NetMsg
        NetMsg video_msg;
        video_msg.frame_id = bgrPacket.id;
        video_msg.msg_type = MSG_IMAGE_DATA;
        auto now = std::chrono::system_clock::now();
        auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        video_msg.timestamp = std::to_string(ts);
        // video_msg.pts = encoded_pkt.pts;
        // video_msg.dts = encoded_pkt.dts;
        // video_msg.flags = encoded_pkt.flags;
        // video_msg.stream_index = encoded_pkt.stream_index;
        // video_msg.data = std::string(reinterpret_cast<const char*>(encoded_pkt.data), encoded_pkt.size);
        video_msg.data = std::string(bgrPacket.data.begin(), bgrPacket.data.end());
        // 发送NetMsg
        if(!zmqHelper.sendMsg(m_pub_socket,video_msg)){
            m_fpsutils->tickFail();
        }else{
            m_fpsutils->tick();
        }
        // 释放pkt数据
        //av_packet_unref(&encoded_pkt);

        auto frameEndTime = std::chrono::steady_clock::now();
        auto actualFrameMs = std::chrono::duration_cast<std::chrono::milliseconds>(frameEndTime - frameStartTime).count();
        int sleepMs = intevalMs - actualFrameMs;
        if (sleepMs > 0) { 
            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
        }

        m_fpsutils->calculate();
    }

    LOG_INFO("摄像头采集结束");

}

/**
 * 测试
*/
// void CaptureController::runFrame(){
//     LOG_INFO("开始采集摄像头采集");

//     // AVPacket encoded_pkt;
//     std::vector<uint8_t> nv12_frame;
//     int intevalMs = 1000 / m_fps; 
//     const int MAX_QUEUE_SIZE = 5;
//     int frameId = 0;
//     // 初始化PUB ZMQ socket
//     ZMQHelper& zmqHelper = ZMQHelper::getInstance();
//     while(m_isRunning.load()){

//         auto frameStartTime = std::chrono::steady_clock::now(); 

//         // 丢弃旧帧
//         while (m_nv12_queue->size() > MAX_QUEUE_SIZE) {
//             std::vector<uint8_t> discard_img;
//             if (m_nv12_queue->pop(discard_img)) {
//             }
//             m_fpsutils->tickFail();
//         }

//         if(!m_nv12_queue->pop(nv12_frame)){
//              std::this_thread::sleep_for(std::chrono::milliseconds(10));
//              continue;
//         }

//         //std::cout << "image id: " << bgrPacket.id << std::endl;
//         // 构造NetMsg
//         NetMsg video_msg;
//         video_msg.frame_id = frameId++;
//         video_msg.msg_type = MSG_VIDEO_FRAME;
//         auto now = std::chrono::system_clock::now();
//         auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
//         video_msg.timestamp = std::to_string(ts);
//         // video_msg.pts = encoded_pkt.pts;
//         // video_msg.dts = encoded_pkt.dts;
//         // video_msg.flags = encoded_pkt.flags;
//         // video_msg.stream_index = encoded_pkt.stream_index;
//         // video_msg.data = std::string(reinterpret_cast<const char*>(encoded_pkt.data), encoded_pkt.size);
//         video_msg.data = std::string(nv12_frame.begin(), nv12_frame.end());
//         // 发送NetMsg
//         if(!zmqHelper.sendMsg(m_pub_socket,video_msg)){
//             m_fpsutils->tickFail();
//         }else{
//             m_fpsutils->tick();
//         }
//         // 释放pkt数据
//         //av_packet_unref(&encoded_pkt);

//         auto frameEndTime = std::chrono::steady_clock::now();
//         auto actualFrameMs = std::chrono::duration_cast<std::chrono::milliseconds>(frameEndTime - frameStartTime).count();
//         int sleepMs = intevalMs - actualFrameMs;
//         if (sleepMs > 0) { 
//             std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
//         }

//         m_fpsutils->calculate();
//     }

//     LOG_INFO("摄像头采集结束");

// }

void CaptureController::runResult(){
    RecognitionResult recgResult;
    int intevalMs = 1000 / m_fps; 
    const int MAX_QUEUE_SIZE = 5;

    // 初始化PUB ZMQ socket
    ZMQHelper& zmqHelper = ZMQHelper::getInstance();
    while(m_isRunning.load()){
        auto frameStartTime = std::chrono::steady_clock::now();
        if(!m_dectec_result->pop(recgResult)){
            //LOG_WARN("出对失败");
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            continue;
        }
        
        LOG_INFO("recgResult.frame_id: %d",recgResult.frame_id);
        // 构建信息
        NetMsg result_msg;
        result_msg.frame_id = recgResult.frame_id; 
        result_msg.msg_type = MSG_RECOGNITION_RESULT;
        auto now = std::chrono::system_clock::now();
        auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        result_msg.timestamp = std::to_string(ts);
        result_msg.data = std::string(
                reinterpret_cast<const char*>(recgResult.serialize().data()),
                recgResult.serialize().size()
        );

        // 发送识别结果
        if(!zmqHelper.sendMsg(m_pub_socket,result_msg)){
            m_fpsutils->tickFail();
        }else{
            m_fpsutils->tick();
        }

        auto frameEndTime = std::chrono::steady_clock::now();
        auto actualFrameMs = std::chrono::duration_cast<std::chrono::milliseconds>(frameEndTime - frameStartTime).count();
        int sleepMs = intevalMs - actualFrameMs;
        if (sleepMs > 0) { 
            std::this_thread::sleep_for(std::chrono::milliseconds(sleepMs));
        }

        m_fpsutils->calculate();
           
    }

}