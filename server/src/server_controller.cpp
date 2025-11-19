#include "server_controller.h"
#include "capture_controller.h"
#include "logger.h"
#include <fstream>
#include <iostream>
#include <filesystem>


ServerController::ServerController(const std::string& rep_addr,
    const std::string& dev_node,
    const std::string& upload_path):
    m_rep_addr(rep_addr),
    m_dev_node(dev_node),
    m_upload_path(upload_path),
    m_isRunning(false),
    m_capture_controller(std::make_unique<CaptureController>())
{
    // 创建文件目录

}
ServerController::~ServerController(){
    stop();
}

void ServerController::start(){
    if(m_isRunning) return;
    std::lock_guard<std::mutex> locker(m_mutex);
    
    m_isRunning = true;
    m_cmd_thread = std::thread(&ServerController::run,this);
}
void ServerController::stop(){
    if(!m_isRunning) return;
    std::lock_guard<std::mutex> locker(m_mutex);
    
    m_isRunning = false;
    if(m_cmd_thread.joinable()){
        m_cmd_thread.join();
    }
    // 关闭采集
    if(m_capture_controller->isRunning()){
        m_capture_controller->stop();
    }

}

void ServerController::run(){
    ZMQHelper& zmqHelper = ZMQHelper::getInstance();
    zmq::socket_t m_rep_socket = zmqHelper.create_rep_socket(m_rep_addr);

    LOG_INFO("ZMQ 服务已开启");
    while(1){

        if(!m_isRunning) break;

        try
        {
            // 接收客户端的请求
            ControlReq req;
            if(!zmqHelper.recvMsg(m_rep_socket,req)){
                std::this_thread::sleep_for(std::chrono::milliseconds(10));
                continue;
            }

            // 解析客户端请求体
            ControlRep rep = handleControlReq(req);

            // 响应客户端
            if(!zmqHelper.sendMsg(m_rep_socket,rep)){
                LOG_ERROR("响应失败！");
            }

        }
        catch(const std::exception& e)
        {
            std::cerr << "ControlServer error: " << e.what() << std::endl;
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
        }
        
    }

    if(m_rep_socket) m_rep_socket.close();
    
}

// 处理单个控制请求
ControlRep ServerController::handleControlReq(const ControlReq& req){
    switch (req.cmd_type)
    {
        case ControlCmdType::CMD_START_CAPTURE:return handleStartCapture(req);
        case ControlCmdType::CMD_STOP_CAPTURE:return handleStopCapture(req);
        case ControlCmdType::CMD_UPLOAD_FILE:return handleUploadFile(req);
        case ControlCmdType::CMD_SWITCH_MODE:return handleSwitchMode(req);
        default:return { false,"Unsupported cmd type",CaptureMode::MODE_NONE,false};
    }
}   
// 处理开启摄像头/文件采集   
ControlRep ServerController::handleStartCapture(const ControlReq& req){

    ControlRep rep;
    rep.cur_mode = req.capture_mode;
    rep.msg = "";
    rep.sucess = false;
    rep.is_running = false;

    // 拼接文件路径
    std::string file_path;
    if(req.capture_mode == CaptureMode::MODE_FILE){
        // file_path = m_upload_path + req.file_name;
        file_path = m_upload_path;
    }
     
    if(m_capture_controller->isRunning()){

        rep.msg = req.capture_mode == CaptureMode::MODE_CAMERA ? "摄像头已打开" : "文件已打开";
        rep.is_running = true;
        return rep;
    }

    m_capture_controller->setParams(req.capture_mode,m_dev_node,req.width,req.height,req.fps,file_path);

    if(!m_capture_controller->init()){
        rep.msg = "采集设备初始化失败";
        return rep;
    }

    if(!m_capture_controller->start()){
        rep.msg = "采集设备初启动失败";
        return rep;
    }

    rep.msg = "初始化成功，开始采集";
    rep.is_running = true;
    rep.sucess = true;
    return rep;

}   
// 处理关闭采集 
ControlRep ServerController::handleStopCapture(const ControlReq& req){

    ControlRep rep;
    rep.cur_mode = req.capture_mode;
    rep.msg = req.capture_mode == CaptureMode::MODE_CAMERA ? "摄像头" : "文件";;
    rep.sucess = false;
    rep.is_running = false;

    if(!m_capture_controller->isRunning()){
        rep.msg += "已关闭";
        rep.is_running = false;
        return rep;
    }

    m_capture_controller->stop();
    rep.msg += "成功关闭";
    rep.sucess = true;
    return rep;
} 
// 处理文件上传    
ControlRep ServerController::handleUploadFile(const ControlReq& req){

    std::string full_path = m_upload_path + req.file_name;
    std::ofstream file(full_path, std::ios::binary | (req.file_block_index == 0 ? std::ios::trunc : std::ios::app));
    if (!file.is_open()) {
        return {false, "文件无法打开", MODE_NONE, false};
    }
    file.write(req.file_block_data.data(), req.file_block_data.size());
    file.close();

    std::string msg;
    if (req.file_block_index == req.file_total_blocks - 1) {
        msg = "文件上传成功: " + req.file_name;
    }
    return {true, msg, MODE_NONE, false};
}       
// 处理切换采集模式
ControlRep ServerController::handleSwitchMode(const ControlReq& req){
    handleStopCapture(req);
    return handleStartCapture(req);
} 



