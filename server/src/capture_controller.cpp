#include "capture_controller.h"
#include "camera_capture.h"
#include "file_capture.h"
#include "zmq_helper.h"
#include "fps_utils.h"
#include "logger.h"

CaptureController::CaptureController():
    m_isRunning(false)
{
    
}

CaptureController::~CaptureController(){
    stop();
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
    }else if(m_cur_mode == CaptureMode::MODE_FILE){
        m_capture = std::make_unique<FileCapture>(m_file_path);
    }

    // 初始化采集设备
    if(!m_capture->init()) return false;
    m_capture->setFps(m_fps);
    
    // 初始化fpsUtils
    m_fpsutils = std::make_unique<FPSUtils>(1000,2000);
    return true;
}
bool CaptureController::start(){
    if(m_isRunning) return false;
    std::lock_guard<std::mutex> locker(m_mutex);

    m_isRunning = true;
    m_capture_thread = std::thread(&CaptureController::run,this);
    return true;
}
void CaptureController::stop(){
    if(!m_isRunning) return;

    std::lock_guard<std::mutex> locker(m_mutex);

    m_isRunning = false;

    if(m_capture_thread.joinable()){
        m_capture_thread.join();
    }

    if(m_capture){

        if(m_cur_mode == CaptureMode::MODE_CAMERA){
            m_capture->reset();
        }else if(m_cur_mode == CaptureMode::MODE_FILE){
            m_capture->stop();
            std::cout << "图片采集已关闭" << std::endl;
        }

        m_capture.reset();
    }
}

void CaptureController::run(){
    LOG_INFO("开始采集摄像头采集");

    std::vector<uint8_t> frame_nv12;
    cv::Mat frame_bgr;
    int frame_id = 0;
    int intevalMs = 1000 / m_fps; 
    // 初始化PUB ZMQ socket
    ZMQHelper& zmqHelper = ZMQHelper::getInstance();
    zmq::socket_t pub_socket = zmqHelper.create_pub_socket(SERVER_PUB_ADDR);
    std::this_thread::sleep_for(std::chrono::milliseconds(500));

    while(1){

        if(!m_isRunning) break;

        auto frameStartTime = std::chrono::steady_clock::now(); 
        if(!m_capture->captureFrame(frame_bgr,frame_nv12)){
            m_fpsutils->tickFail();
            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            continue;
        }

        // 构造NetMsg
        NetMsg video_msg;
        video_msg.frame_id = frame_id++;
        video_msg.msg_type = MSG_VIDEO_FRAME;
        auto now = std::chrono::system_clock::now();
        auto ts = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        video_msg.timestamp = std::to_string(ts);
        video_msg.data = std::string(reinterpret_cast<const char*>(frame_nv12.data()), frame_nv12.size());

        // 发送NetMsg
        if(!zmqHelper.sendMsg(pub_socket,video_msg)){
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

    pub_socket.close();
    LOG_INFO("摄像头采集结束");

}