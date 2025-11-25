#include "capture_controller.h"
#include "camera_capture.h"
#include "file_capture.h"
#include "encode_thread.h"
#include "zmq_helper.h"
#include "fps_utils.h"
#include "logger.h"

CaptureController::CaptureController():
    m_isRunning(false)
{
    m_bgr_queue = std::make_shared<AsyncQueue<cv::Mat>>(120,false);
    m_nv12_queue = std::make_shared<AsyncQueue<std::vector<uint8_t>>>(120,false);
    m_encode_thread = std::make_unique<EncodeThread>();
    m_fpsutils = std::make_unique<FPSUtils>(1000,2000);
    
}

CaptureController::~CaptureController(){
    stop();
    // 关闭队列
    if(m_bgr_queue) m_bgr_queue->stop();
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
        if(!m_encode_thread->init_camera_params(params,m_pkt_queue,m_nv12_queue)) return false;

    }else if(m_cur_mode == CaptureMode::MODE_FILE){
        m_capture = std::make_unique<FileCapture>(m_file_path);
        m_compressed_queue = std::make_shared<AsyncQueue<std::vector<uint8_t>>>(120,false);
        // 初始化文件数据编码线程
        if(!m_encode_thread->init_file_params(m_bgr_queue,m_compressed_queue,".jpg",60,m_width,m_height)) return false;

    }

    // 初始化采集设备
    if(!m_capture->init(m_bgr_queue,m_nv12_queue)) return false;
    m_capture->setFps(m_fps);
    
    return true;
}
bool CaptureController::start(){
    if(m_isRunning) return false;
    std::lock_guard<std::mutex> locker(m_mutex);
    // 开启采集线程
    m_capture->start();
    // 开启编码线程
    m_encode_thread->start();
    // 开启发送线程
    m_isRunning = true;
    m_capture_thread = std::thread(&CaptureController::run,this);
    return true;
}
void CaptureController::stop(){
    if(!m_isRunning) return;
    std::lock_guard<std::mutex> locker(m_mutex);
    
    // 关闭发送线程
    m_isRunning = false;
    if(m_capture_thread.joinable()){
        m_capture_thread.join();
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
    
    // 关闭队列
    if(m_bgr_queue){
        //m_bgr_queue->stop();
        m_bgr_queue->clear();
    }
    
    if(m_nv12_queue){
        //m_nv12_queue->stop();
        m_nv12_queue->clear();
    }

    if(m_compressed_queue){
        //m_compressed_queue->stop();
        m_compressed_queue->clear();
    }
    if(m_pkt_queue){
        //m_pkt_queue->stop();
        m_pkt_queue->clear();
    }
}

void CaptureController::run(){
    LOG_INFO("开始采集摄像头采集");

    // AVPacket encoded_pkt;
    std::vector<uint8_t> compressed_image_data;
    cv::Mat frame_bgr;
    int frame_id = 0;
    int intevalMs = 1000 / m_fps; 
    const int MAX_QUEUE_SIZE = 5;

    // 初始化PUB ZMQ socket
    ZMQHelper& zmqHelper = ZMQHelper::getInstance();
    zmq::socket_t pub_socket = zmqHelper.create_pub_socket(SERVER_PUB_ADDR);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    while(m_isRunning.load()){

        auto frameStartTime = std::chrono::steady_clock::now(); 

        // 丢弃旧帧
        while (m_compressed_queue->size() > MAX_QUEUE_SIZE) {
            std::vector<uint8_t> discard_img;
            if (m_compressed_queue->pop(discard_img)) {
            }
            m_fpsutils->tickFail();
        }

        if(!m_compressed_queue->pop(compressed_image_data)){
             std::this_thread::sleep_for(std::chrono::milliseconds(10));
             continue;
        }

        // 构造NetMsg
        NetMsg video_msg;
        video_msg.frame_id = frame_id++;
        video_msg.msg_type = MSG_IMAGE_DATA;
        auto now = std::chrono::system_clock::now();
        auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        video_msg.timestamp = std::to_string(ts);
        // video_msg.pts = encoded_pkt.pts;
        // video_msg.dts = encoded_pkt.dts;
        // video_msg.flags = encoded_pkt.flags;
        // video_msg.stream_index = encoded_pkt.stream_index;
        // video_msg.data = std::string(reinterpret_cast<const char*>(encoded_pkt.data), encoded_pkt.size);
        video_msg.data = std::string(compressed_image_data.begin(), compressed_image_data.end());
        // 发送NetMsg
        if(!zmqHelper.sendMsg(pub_socket,video_msg)){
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

    pub_socket.close();
    LOG_INFO("摄像头采集结束");

}
