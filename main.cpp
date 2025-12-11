#include "server_controller.h"
#include "capture_controller.h"
#include "Python.h"
#include "logger.h"
#include <iostream>
#include <string>
#include <signal.h>

ServerController* server_controller = nullptr;
//PyThreadState* g_main_thread = nullptr;
// 捕获Ctrl+C停止服务
void signalHandler(int signum) {
    LOG_INFO("关闭服务中...");
    if (server_controller) server_controller->stop();
    exit(signum);
}

int main(int argc, char* argv[]) {
    // 信号注册（Ctrl+C）
    signal(SIGINT, signalHandler);
    signal(SIGTERM, signalHandler);

    if(argc < 3){
        LOG_WARN("缺少摄像头结点或文件路径参数");
        return -1;
    }
    std::string DEV_NODE = argv[1];
    // const std::string UPLOAD_PATH = "/home/cat/sources/video/test.mp4";
    std::string UPLOAD_PATH = argv[2];

    // if (!Py_IsInitialized()) {
    //     Py_Initialize();          // 启动解释器（主线程专属！）
    //     PyEval_InitThreads();     // 初始化线程支持
    //     g_main_thread = PyEval_SaveThread();  // 释放主线程的GIL（让子线程能拿锁）
    // }

    // 打印启动信息
    std::cout << "=====================================" << std::endl;
    std::cout << "视频传输服务端（开发板）" << std::endl;
    std::cout << "ZMQ PUB地址：" << SERVER_PUB_ADDR << std::endl;
    std::cout << "ZMQ REP地址：" << SERVER_REP_ADDR << std::endl;
    std::cout << "文件上传路径：" << UPLOAD_PATH << std::endl;
    std::cout << "=====================================" << std::endl;

    try {
        // 初始化控制服务
        ServerController control_server(SERVER_REP_ADDR,DEV_NODE,UPLOAD_PATH);
        server_controller = &control_server;

        // 启动所有服务
        control_server.start();

        // 4. 主线程阻塞（等待信号停止）
        while (true) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    } catch (const std::exception& e) {
        std::cout << "Server init failed: " << e.what() <<std::endl;
        return -1;
    }

    // if (Py_IsInitialized()) {
    //     // 关闭解释器
    //     PyEval_RestoreThread(g_main_thread);
    //     Py_Finalize();
    // }

    return 0;
}