#pragma once
#include <vector>
#include <string>
#include <stdexcept>
#include <cstdint>
#include <sstream>
#include <cstring>
#include <arpa/inet.h>  // 字节序转换 htonl/ntohl
#include <opencv2/opencv.hpp>
#if defined(_WIN32)
#include <winsock2.h>
inline uint64_t htonll(uint64_t value) {
    if (htonl(1) == 1) {
        return value;
    } else {
        return (static_cast<uint64_t>(htonl(static_cast<uint32_t>(value))) << 32) |
               htonl(static_cast<uint32_t>(value >> 32));
    }
}

inline uint64_t ntohll(uint64_t value) {
    return htonll(value);
}
#else
inline uint64_t htonll(uint64_t x) {
    return (uint64_t)htonl((uint32_t)(x >> 32)) | ((uint64_t)htonl((uint32_t)x) << 32);
}
inline uint64_t ntohll(uint64_t x) {
    return htonll(x);
}
#endif

template<typename T>
std::string toBinary(const T& data) {
    std::string buf;
    buf.resize(sizeof(T));
    memcpy(&buf[0], static_cast<const void*>(&data), sizeof(T));
    return buf;
}

template<typename T>
T fromBinary(const std::string& buf, size_t offset = 0) {
    if (offset + sizeof(T) > buf.size()) {
        throw std::runtime_error("Invalid binary data length for type conversion (offset=" 
            + std::to_string(offset) + ", need=" + std::to_string(sizeof(T)) + ", total=" + std::to_string(buf.size()) + ")");
    }
    T data;
    memcpy(static_cast<void*>(&data), buf.data() + offset, sizeof(T));
    return data;
}
template<typename T>
T fromBinary(const uint8_t* data, size_t& offset) {
    if (data == nullptr) {
        throw std::runtime_error("fromBinary: data pointer is null");
    }
    // 注意：这里不检查边界，因为调用方（如deserializeString）应该保证
    T val;
    memcpy(&val, data + offset, sizeof(T));
    offset += sizeof(T);
    return val;
}
std::string serializeString(const std::string& str); 
std::string deserializeString(const std::string& data, size_t& offset); 
std::string deserializeString(const uint8_t* data, size_t& offset); 
std::string serializeFloatVector(const std::vector<float>& vec);  
std::vector<float> deserializeFloatVector(const std::string& data, size_t& offset); 

// ------------- 枚举定义 -------------

// REQ/REP控制消息类型
enum ControlCmdType{
    CMD_UPLOAD_FILE = 0,
    CMD_START_CAPTURE,
    CMD_STOP_CAPTURE,
    CMD_SWITCH_MODE,
    CMD_QUERY_STATUS
};

// 采集模式
enum CaptureMode{
    MODE_NONE = 0,
    MODE_CAMERA,
    MODE_FILE
};

// 控制请求消息体（REQ）
struct ControlReq{
    ControlCmdType cmd_type;
    CaptureMode capture_mode;
    std::string file_name;
    // 文件上传
    int file_block_index;
    int file_total_blocks;
    std::string file_block_data;
    // 摄像头采集
    int width;
    int height;
    int fps;

    std::string serialize() const;
    static ControlReq deserialize(const std::string& data);
};

// 控制相应消息体（REP）
struct ControlRep{
    bool sucess;
    std::string msg;
    CaptureMode cur_mode;
    bool is_running;

    std::string serialize() const;
    static ControlRep deserialize(const std::string& data);

};


// PUB/SUB消息类型
enum MsgType {
    MSG_REGISTER_REQ = 0,
    MSG_REGISTER_RSP,
    MSG_RECOGNITION_RESULT,
    MSG_VIDEO_FRAME,
    MSG_IMAGE_DATA,
    MSG_ERROR
};

// ------------- 人脸特征结构体 -------------
struct FaceFeature {
    std::string user_id;
    std::vector<float> feature;
    std::string timestamp;

    std::string serialize() const; 
    static FaceFeature deserialize(const std::string& data); 
};


// ------------- 物体特征结构体 -------------
struct DetectionObject{
    float x1;
    float y1;
    float x2;
    float y2;
    std::string text;
    // float confidence;

    std::vector<uint8_t> serialize() const;
    static DetectionObject deserialize(const uint8_t* data, size_t& offset);
};

// ------------- 识别结果结构体 -------------
struct RecognitionResult {
    int frame_id; 
    std::vector<DetectionObject> objects; // 该帧的所有检测目标
    uint32_t  inference_time_ms;

    std::vector<uint8_t> serialize() const;
    static RecognitionResult deserialize(const std::vector<uint8_t>& data);
};

// ------------- 网络消息结构体 -------------
struct NetMsg {
    MsgType msg_type;
    std::string data;
    int frame_id;
    std::string timestamp;

    // AVPacket 的元数据
    // int64_t pts;
    // int64_t dts;
    // int flags;
    // int stream_index;

    std::string pack() const; 
    static NetMsg unpack(const std::string& packed_data); 
};

struct BgrFrame{
    int id;
    cv::Mat data;
};

struct BgrPacket{
    int id;
    std::vector<uint8_t> data;
};
