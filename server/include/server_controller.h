#pragma once

#include "face_def.h"
#include "zmq_helper.h"
#include <opencv2/opencv.hpp>
#include <string>
#include <atomic>
#include <thread>
#include <mutex>

class CaptureController;
class ServerController{
public:
    ServerController(const std::string& rep_addr,const std::string& dev_node = "/dev/video11",const std::string& upload_path = "./upload_file");
    ~ServerController();

    void start();
    void stop();


private:
    void run();

    ControlRep handleControlReq(const ControlReq& req);       // 处理单个控制请求
    ControlRep handleStartCapture(const ControlReq& req);     // 处理开启摄像头采集
    ControlRep handleStopCapture(const ControlReq& req);      // 处理关闭采集
    ControlRep handleUploadFile(const ControlReq& req);       // 处理文件上传
    ControlRep handleSwitchMode(const ControlReq& req);       // 处理切换采集模式
    // ControlRep handleQueryStatus(const ControlReq& req);      // 处理状态查询

    std::unique_ptr<CaptureController> m_capture_controller;
    std::string m_rep_addr;         
    std::string m_upload_path;
    std::string m_dev_node;
    std::atomic<bool> m_isRunning;      // 控制服务状态
    std::thread m_cmd_thread;
    std::mutex m_mutex;

};