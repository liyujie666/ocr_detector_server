#include "face_def.h"

// ------------- 非模板工具函数实现 -------------
std::string serializeString(const std::string& str) {
    std::string result;
    uint32_t len = static_cast<uint32_t>(str.size());
    uint32_t len_n = htonl(len);  // 转网络字节序
    result += toBinary(len_n);
    result += str;
    return result;
}

std::string deserializeString(const std::string& data, size_t& offset) {
    if (offset + sizeof(uint32_t) > data.size()) {
        throw std::runtime_error("Missing string length in serialized data (offset=" + std::to_string(offset) + ")");
    }
    uint32_t len_n = fromBinary<uint32_t>(data, offset);
    uint32_t len = ntohl(len_n);  // 转主机字节序
    offset += sizeof(uint32_t);

    if (offset + len > data.size()) {
        throw std::runtime_error("String content too short (need=" + std::to_string(len) + ", left=" + std::to_string(data.size() - offset) + ")");
    }
    std::string str = data.substr(offset, len);
    offset += len;
    return str;
}


std::string deserializeString(const uint8_t* data, size_t& offset) {
    if (data == nullptr) {
        throw std::runtime_error("deserializeString: data pointer is null");
    }
    // 1. 先读取字符串长度（uint32_t，网络字节序）
    uint32_t len_n = fromBinary<uint32_t>(data, offset);
    uint32_t len = ntohl(len_n);

    // 2. 再读取 len 字节的字符串内容
    // 注意：这里应确保 data + offset 有至少 len 个字节可用
    std::string str(reinterpret_cast<const char*>(data + offset), len);
    offset += len;

    return str;
}

std::string serializeFloatVector(const std::vector<float>& vec) {
    std::string result;
    uint32_t len = static_cast<uint32_t>(vec.size());
    uint32_t len_n = htonl(len);
    result += toBinary(len_n);
    for (float val : vec) {
        // float 转网络字节序（需通过uint32_t中转）
        uint32_t val_n;
        memcpy(&val_n, &val, sizeof(float));
        val_n = htonl(val_n);
        result += toBinary(val_n);
    }
    return result;
}

std::vector<float> deserializeFloatVector(const std::string& data, size_t& offset) {
    std::vector<float> vec;
    if (offset + sizeof(uint32_t) > data.size()) {
        throw std::runtime_error("Missing float vector length (offset=" + std::to_string(offset) + ")");
    }
    uint32_t len_n = fromBinary<uint32_t>(data, offset);
    uint32_t len = ntohl(len_n);
    offset += sizeof(uint32_t);

    if (offset + len * sizeof(float) > data.size()) {
        throw std::runtime_error("Float vector content too short (need=" + std::to_string(len * sizeof(float)) + ", left=" + std::to_string(data.size() - offset) + ")");
    }
    vec.resize(len);
    for (uint32_t i = 0; i < len; ++i) {
        uint32_t val_n = fromBinary<uint32_t>(data, offset);
        val_n = ntohl(val_n);
        memcpy(&vec[i], &val_n, sizeof(float));
        offset += sizeof(uint32_t);
    }
    return vec;
}

// FaceFeature
std::string FaceFeature::serialize() const {
    std::string result;
    result += serializeString(user_id);
    result += serializeFloatVector(feature);
    result += serializeString(timestamp);
    return result;
}

FaceFeature FaceFeature::deserialize(const std::string& data) {
    FaceFeature feat;
    size_t offset = 0;
    feat.user_id = deserializeString(data, offset);
    feat.feature = deserializeFloatVector(data, offset);
    feat.timestamp = deserializeString(data, offset);
    if (offset != data.size()) {
        throw std::runtime_error("Extra data in FaceFeature (offset=" + std::to_string(offset) + ", total=" + std::to_string(data.size()) + ")");
    }
    return feat;
}

// DetectionObject
std::vector<uint8_t> DetectionObject::serialize() const {
    std::string result;

    uint32_t x1_n;
    memcpy(&x1_n, &x1, sizeof(float));
    x1_n = htonl(x1_n);
    result += toBinary(x1_n);

    uint32_t y1_n;
    memcpy(&y1_n, &y1, sizeof(float));
    y1_n = htonl(y1_n);
    result += toBinary(y1_n);

    uint32_t x2_n;
    memcpy(&x2_n, &x2, sizeof(float));
    x2_n = htonl(x2_n);
    result += toBinary(x2_n);

    uint32_t y2_n;
    memcpy(&y2_n, &y2, sizeof(float));
    y2_n = htonl(y2_n);
    result += toBinary(y2_n);

    result += serializeString(text);

    return std::vector<uint8_t>(result.begin(), result.end());
}


DetectionObject DetectionObject::deserialize(const uint8_t* data, size_t& offset) {
    DetectionObject obj;
    // 1. 解析 x1
    uint32_t x1_n = fromBinary<uint32_t>(data, offset);
    x1_n = ntohl(x1_n);
    memcpy(&obj.x1, &x1_n, sizeof(float));

    // 2. 解析 y1
    uint32_t y1_n = fromBinary<uint32_t>(data, offset);
    y1_n = ntohl(y1_n);
    memcpy(&obj.y1, &y1_n, sizeof(float));

    // 3. 解析 x2
    uint32_t x2_n = fromBinary<uint32_t>(data, offset);
    x2_n = ntohl(x2_n);
    memcpy(&obj.x2, &x2_n, sizeof(float));

    // 4. 解析 y2
    uint32_t y2_n = fromBinary<uint32_t>(data, offset);
    y2_n = ntohl(y2_n);
    memcpy(&obj.y2, &y2_n, sizeof(float));

    // 5. 解析 text
    // 使用基于指针的 deserializeString 重载
    obj.text = deserializeString(data, offset);

    return obj;
}

// RecognitionResult
std::vector<uint8_t> RecognitionResult::serialize() const {
    std::string result;

    int32_t frame_id_n = htonl(frame_id);
    result += toBinary(frame_id_n);

    uint32_t inference_time_n = htonl(inference_time_ms);
    result += toBinary(inference_time_n);
    
    uint32_t obj_count_n = htonl(static_cast<uint32_t>(objects.size()));
    result += toBinary(obj_count_n);

    // 逐个序列化DetectionObject
    for (const auto& obj : objects) {
        auto obj_data = obj.serialize();
        result.append(reinterpret_cast<const char*>(obj_data.data()), obj_data.size());
    }

    return std::vector<uint8_t>(result.begin(), result.end());
}

RecognitionResult RecognitionResult::deserialize(const std::vector<uint8_t>& data) {
    RecognitionResult result;
    size_t offset = 0;
    const std::string buf(reinterpret_cast<const char*>(data.data()), data.size());

    // frame_id
    if (offset + sizeof(int32_t) > buf.size()) {
        throw std::runtime_error("Insufficient data for frame_id");
    }
    int32_t frame_id_n = fromBinary<int32_t>(buf, offset);
    result.frame_id = ntohl(frame_id_n);
    offset += sizeof(int32_t);

    // 反序列化推理时间
    if (offset + sizeof(uint32_t) > buf.size()) {
        throw std::runtime_error("Insufficient data for inference_time_ms");
    }
    uint32_t inference_time_n = fromBinary<uint32_t>(buf, offset);
    result.inference_time_ms = ntohl(inference_time_n);
    offset += sizeof(uint32_t);

    if (offset + sizeof(uint32_t) > buf.size()) {
        throw std::runtime_error("Insufficient data for obj_count");
    }
    uint32_t obj_count_n = fromBinary<uint32_t>(buf, offset);
    uint32_t obj_count = ntohl(obj_count_n);
    offset += sizeof(uint32_t);

    for (uint32_t i = 0; i < obj_count; ++i) {
        DetectionObject obj = DetectionObject::deserialize(data.data(), offset);
        result.objects.push_back(obj);
    }

    if (offset != buf.size()) {
        throw std::runtime_error("Extra data in RecognitionResult (offset=" + std::to_string(offset) + ", total=" + std::to_string(buf.size()) + ")");
    }

    return result;
}

// NetMsg
std::string NetMsg::pack() const {
    std::string result;

    // 1. 打包 msg_type (int32_t + 网络字节序)
    int32_t msg_type_n = htonl(static_cast<int32_t>(msg_type));
    result += toBinary(msg_type_n);

    // 2. 打包 frame_id (int32_t + 网络字节序)
    int32_t frame_id_n = htonl(frame_id);
    result += toBinary(frame_id_n);

    // 3. 打包 timestamp (长度前缀 + 内容)
    result += serializeString(timestamp);

    // // 4. 打包 pts (int64_t + 网络字节序)
    // int64_t pts_n = static_cast<int64_t>(htonll(static_cast<uint64_t>(pts)));
    // result += toBinary(pts_n);

    // // 5. 打包 dts (int64_t + 网络字节序)
    // int64_t dts_n = static_cast<int64_t>(htonll(static_cast<uint64_t>(dts)));
    // result += toBinary(dts_n);

    // // 6. 打包 flags (int32_t + 网络字节序)
    // int32_t flags_n = htonl(static_cast<int32_t>(flags));
    // result += toBinary(flags_n);

    // // 7. 打包 stream_index (int32_t + 网络字节序)
    // int32_t stream_index_n = htonl(static_cast<int32_t>(stream_index));
    // result += toBinary(stream_index_n);

    // 8. 打包 data (长度前缀 + 内容，二进制安全)
    result += serializeString(data);

    return result;
}

NetMsg NetMsg::unpack(const std::string& packed_data) {
    NetMsg msg;
    size_t offset = 0;
    const size_t total_len = packed_data.size();

    // 1. 解包 msg_type
    if (offset + sizeof(int32_t) > total_len) {
        throw std::runtime_error("NetMsg missing msg_type (total_len=" + std::to_string(total_len) + ")");
    }
    int32_t msg_type_n = fromBinary<int32_t>(packed_data, offset);
    msg.msg_type = static_cast<MsgType>(ntohl(msg_type_n));
    offset += sizeof(int32_t);

    // 2. 解包 frame_id
    if (offset + sizeof(int32_t) > total_len) {
        throw std::runtime_error("NetMsg missing frame_id (offset=" + std::to_string(offset) + ")");
    }
    int32_t frame_id_n = fromBinary<int32_t>(packed_data, offset);
    msg.frame_id = ntohl(frame_id_n);
    offset += sizeof(int32_t);

    // 3. 解包 timestamp
    msg.timestamp = deserializeString(packed_data, offset);

    // // 4. 解包 pts
    // if (offset + sizeof(int64_t) > total_len) {
    //     throw std::runtime_error("NetMsg missing pts (offset=" + std::to_string(offset) + ")");
    // }
    // int64_t pts_n = fromBinary<int64_t>(packed_data, offset);
    // msg.pts = static_cast<int64_t>(ntohll(static_cast<uint64_t>(pts_n)));
    // offset += sizeof(int64_t);

    // // 5. 解包 dts
    // if (offset + sizeof(int64_t) > total_len) {
    //     throw std::runtime_error("NetMsg missing dts (offset=" + std::to_string(offset) + ")");
    // }
    // int64_t dts_n = fromBinary<int64_t>(packed_data, offset);
    // msg.dts = static_cast<int64_t>(ntohll(static_cast<uint64_t>(dts_n)));
    // offset += sizeof(int64_t);

    // // 6. 解包 flags
    // if (offset + sizeof(int32_t) > total_len) {
    //     throw std::runtime_error("NetMsg missing flags (offset=" + std::to_string(offset) + ")");
    // }
    // int32_t flags_n = fromBinary<int32_t>(packed_data, offset);
    // msg.flags = ntohl(flags_n);
    // offset += sizeof(int32_t);

    // // 7. 解包 stream_index
    // if (offset + sizeof(int32_t) > total_len) {
    //     throw std::runtime_error("NetMsg missing stream_index (offset=" + std::to_string(offset) + ")");
    // }
    // int32_t stream_index_n = fromBinary<int32_t>(packed_data, offset);
    // msg.stream_index = ntohl(stream_index_n);
    // offset += sizeof(int32_t);

    // 8. 解包 data
    msg.data = deserializeString(packed_data, offset);

    // 9. 校验是否有多余数据
    if (offset != total_len) {
        throw std::runtime_error("NetMsg extra data (offset=" + std::to_string(offset) + ", total=" + std::to_string(total_len) + ")");
    }

    return msg;
}

std::string ControlReq::serialize() const {
    std::string result;
    // 序列化枚举（转int32_t + 网络字节序）
    int32_t cmd_type_n = htonl(static_cast<int32_t>(cmd_type));
    result += toBinary(cmd_type_n);
    int32_t capture_mode_n = htonl(static_cast<int32_t>(capture_mode));
    result += toBinary(capture_mode_n);
    
    // 序列化字符串
    result += serializeString(file_name);
    result += serializeString(file_block_data);
    
    // 序列化整型（转网络字节序）
    int32_t block_idx_n = htonl(file_block_index);
    result += toBinary(block_idx_n);
    int32_t total_blocks_n = htonl(file_total_blocks);
    result += toBinary(total_blocks_n);
    int32_t width_n = htonl(width);
    result += toBinary(width_n);
    int32_t height_n = htonl(height);
    result += toBinary(height_n);
    int32_t fps_n = htonl(fps);
    result += toBinary(fps_n);
    
    return result;
}

// ControlReq
ControlReq ControlReq::deserialize(const std::string& data) {
    ControlReq req;
    size_t offset = 0;
    const size_t total_len = data.size();

    // 反序列化cmd_type
    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlReq missing cmd_type");
    int32_t cmd_type_n = fromBinary<int32_t>(data, offset);
    req.cmd_type = static_cast<ControlCmdType>(ntohl(cmd_type_n));
    offset += sizeof(int32_t);

    // 反序列化capture_mode
    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlReq missing capture_mode");
    int32_t capture_mode_n = fromBinary<int32_t>(data, offset);
    req.capture_mode = static_cast<CaptureMode>(ntohl(capture_mode_n));
    offset += sizeof(int32_t);

    // 反序列化字符串
    req.file_name = deserializeString(data, offset);
    req.file_block_data = deserializeString(data, offset);

    // 反序列化整型
    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlReq missing file_block_index");
    int32_t block_idx_n = fromBinary<int32_t>(data, offset);
    req.file_block_index = ntohl(block_idx_n);
    offset += sizeof(int32_t);

    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlReq missing file_total_blocks");
    int32_t total_blocks_n = fromBinary<int32_t>(data, offset);
    req.file_total_blocks = ntohl(total_blocks_n);
    offset += sizeof(int32_t);

    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlReq missing width");
    int32_t width_n = fromBinary<int32_t>(data, offset);
    req.width = ntohl(width_n);
    offset += sizeof(int32_t);

    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlReq missing height");
    int32_t height_n = fromBinary<int32_t>(data, offset);
    req.height = ntohl(height_n);
    offset += sizeof(int32_t);

    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlReq missing fps");
    int32_t fps_n = fromBinary<int32_t>(data, offset);
    req.fps = ntohl(fps_n);
    offset += sizeof(int32_t);

    // 校验数据完整性
    if (offset != total_len) throw std::runtime_error("ControlReq extra data (offset=" + std::to_string(offset) + ", total=" + std::to_string(total_len) + ")");
    return req;
}

std::string ControlRep::serialize() const {
    std::string result;
    // 序列化bool（转uint8_t）
    uint8_t success_val = sucess ? 1 : 0;
    result += toBinary(success_val);
    uint8_t running_val = is_running ? 1 : 0;
    result += toBinary(running_val);
    
    // 序列化枚举（转int32_t + 网络字节序）
    int32_t cur_mode_n = htonl(static_cast<int32_t>(cur_mode));
    result += toBinary(cur_mode_n);
    
    // 序列化字符串
    result += serializeString(msg);
    
    return result;
}

// ControlRes
ControlRep ControlRep::deserialize(const std::string& data) {
    ControlRep res;
    size_t offset = 0;
    const size_t total_len = data.size();

    // 反序列化sucess
    if (offset + sizeof(uint8_t) > total_len) throw std::runtime_error("ControlRes missing sucess");
    res.sucess = fromBinary<uint8_t>(data, offset) == 1;
    offset += sizeof(uint8_t);

    // 反序列化is_running
    if (offset + sizeof(uint8_t) > total_len) throw std::runtime_error("ControlRes missing is_running");
    res.is_running = fromBinary<uint8_t>(data, offset) == 1;
    offset += sizeof(uint8_t);

    // 反序列化cur_mode
    if (offset + sizeof(int32_t) > total_len) throw std::runtime_error("ControlRes missing cur_mode");
    int32_t cur_mode_n = fromBinary<int32_t>(data, offset);
    res.cur_mode = static_cast<CaptureMode>(ntohl(cur_mode_n));
    offset += sizeof(int32_t);

    // 反序列化msg
    res.msg = deserializeString(data, offset);

    // 校验数据完整性
    if (offset != total_len) throw std::runtime_error("ControlRes extra data (offset=" + std::to_string(offset) + ", total=" + std::to_string(total_len) + ")");
    return res;
}