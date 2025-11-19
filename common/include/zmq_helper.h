#pragma once

#include <zmq.hpp>
#include "face_def.h"

// ZMQ 通信配置
const std::string SERVER_REP_ADDR = "tcp://192.168.23.117:5555";  // 注册服务端口(REQ/RES)
const std::string SERVER_PUB_ADDR = "tcp://192.168.23.117:5556";       // 视频+识别结果发布端口(PUB/SUB)
const int ZMQ_RECV_TIMEOUT = 5000;
const int ZMQ_SEND_TIMEOUT = 1000;
class ZMQHelper{
public:
    static ZMQHelper& getInstance();
    ~ZMQHelper();

    // REQ类型socket（客户端）
    zmq::socket_t create_req_socket(const std::string& server_addr);
    // REP类型socket（服务端）
    zmq::socket_t create_rep_socket(const std::string& bind_addr);
    // SUB类型socket（客户端订阅）
    zmq::socket_t create_sub_socket(const std::string& server_addr);
    // PUB类型socket（服务端发布订阅）
    zmq::socket_t create_pub_socket(const std::string& bind_addr);
    
    // 发送NetMsg
    bool sendMsg(zmq::socket_t& socket,const NetMsg& msg);
    bool sendMsg(zmq::socket_t& socket,const ControlRep& rep);
    // 接收NetMsg
    bool recvMsg(zmq::socket_t& socket,NetMsg& msg);
    bool recvMsg(zmq::socket_t& socket,ControlReq& req);

private:
    ZMQHelper();
    ZMQHelper(const ZMQHelper&) = delete;
    ZMQHelper& operator=(const ZMQHelper&) = delete; 
    zmq::context_t m_context;
};