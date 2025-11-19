#include "zmq_helper.h"
#include <iostream>
#include <cstring>  // 保留 strlen（仅用于兼容旧逻辑，实际新接口无需）
using namespace zmq;

ZMQHelper::ZMQHelper():m_context(1){
    std::cout << "[ZMQHelper] 上下文初始化成功（IO线程为1）" << std::endl;
}

ZMQHelper::~ZMQHelper(){
    std::cout << "[ZMQHelper] 上下文已释放" << std::endl;
}

ZMQHelper& ZMQHelper::getInstance(){
    static ZMQHelper instance;
    return instance;
}

// REQ类型socket（客户端）
zmq::socket_t ZMQHelper::create_req_socket(const std::string& server_addr){
    zmq::socket_t socket(m_context, zmq::socket_type::req);
    
    socket.set(zmq::sockopt::rcvtimeo, ZMQ_RECV_TIMEOUT);

    socket.connect(server_addr);
    std::cout << "[ZMQHelper] REQ socket 连接成功：" << server_addr << std::endl;
    return socket;
}

// REP类型socket（服务端）
zmq::socket_t ZMQHelper::create_rep_socket(const std::string& bind_addr){
    zmq::socket_t socket(m_context, zmq::socket_type::rep);
    
    socket.set(zmq::sockopt::rcvtimeo, ZMQ_RECV_TIMEOUT);

    socket.bind(bind_addr);
    std::cout << "[ZMQHelper] REP socket 绑定成功：" << bind_addr << std::endl;
    return socket;
}

// SUB类型socket（客户端订阅）
zmq::socket_t ZMQHelper::create_sub_socket(const std::string& server_addr){
    zmq::socket_t socket(m_context, zmq::socket_type::sub);
 
    socket.set(zmq::sockopt::rcvtimeo, ZMQ_RECV_TIMEOUT);
    socket.set(zmq::sockopt::subscribe, "");  // 直接传空字符串，无需 strlen

    socket.connect(server_addr);
    std::cout << "[ZMQHelper] SUB socket 连接成功：" << server_addr << "（订阅所有主题）" << std::endl;
    return socket;
}

// PUB类型socket（服务端发布订阅）
zmq::socket_t ZMQHelper::create_pub_socket(const std::string& bind_addr){
    zmq::socket_t socket(m_context, zmq::socket_type::pub);

    socket.set(zmq::sockopt::rcvtimeo, ZMQ_RECV_TIMEOUT);
    socket.set(zmq::sockopt::sndtimeo, ZMQ_SEND_TIMEOUT);
    socket.set(zmq::sockopt::conflate, 1);
    socket.set(zmq::sockopt::sndhwm, 10);
    socket.bind(bind_addr);
    std::cout << "[ZMQHelper] PUB socket 绑定成功：" << bind_addr << std::endl;
    return socket;
}

// 发送NetMsg
bool ZMQHelper::sendMsg(zmq::socket_t& socket,const NetMsg& msg){
    // 序列化msg
    std::string packed_data = msg.pack();
    size_t data_len = packed_data.size();
    if(data_len == 0){
        std::cerr << "[ZMQHelper] 发送失败：序列化后的数据为空" << std::endl;
        return false;
    }
    zmq::message_t send_msg(data_len);
    memcpy(send_msg.data(), packed_data.data(), data_len);

    // 发送消息体（新接口兼容旧的 send 调用，无需修改）
    auto send_res = socket.send(send_msg, send_flags::none);
    if(!send_res){
        std::cerr << "[ZMQHelper] 消息发送不完整：预期 " << data_len << " 字节" << std::endl;
        return false;
    }

    return true;
}

// 接收NetMsg
bool ZMQHelper::recvMsg(zmq::socket_t& socket,NetMsg& msg){
    zmq::message_t recv_msg;

    // 接收消息
    auto recv_res = socket.recv(recv_msg);
    if (!recv_res) {
        std::cerr << "[ZMQHelper] 消息接收超时或连接断开" << std::endl;
        return false;
    }

    size_t recv_len = recv_msg.size();
    std::string packed_data(static_cast<char*>(recv_msg.data()), recv_len);

    // 反序列化
    msg = NetMsg::unpack(packed_data);
    return true;
}

// 客户端-》服务端请求（发送 ControlRep）
bool ZMQHelper::sendMsg(zmq::socket_t& socket,const ControlRep& rep){
    // 序列化请求
    std::string packed_data = rep.serialize();
    size_t data_len = packed_data.size();
    if(data_len == 0){
        std::cerr << "[ZMQHelper] 发送失败：序列化后的数据为空" << std::endl;
        return false;
    }

    zmq::message_t send_msg(data_len);
    memcpy(send_msg.data(), packed_data.data(), data_len);

    // 发送消息体
    auto send_res = socket.send(send_msg,send_flags::none);
    if(!send_res){
        std::cerr << "[ZMQHelper] 消息发送不完整：预期 " << data_len << " 字节" << std::endl;
        return false;
    }
    return true;
}

// 服务端响应（接收 ControlReq）
bool ZMQHelper::recvMsg(zmq::socket_t& socket,ControlReq& req){
    zmq::message_t recv_msg;

    // 接收消息
    auto recv_res = socket.recv(recv_msg);
    if (!recv_res) {
        std::cerr << "[ZMQHelper] 消息接收超时或连接断开" << std::endl;
        return false;
    }

    size_t recv_len = recv_msg.size();
    std::string packed_data(static_cast<char*>(recv_msg.data()), recv_len);

    // 反序列化
    req = ControlReq::deserialize(packed_data);
    
    return true;
}