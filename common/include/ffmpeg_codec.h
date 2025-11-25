#pragma once

#include <vector>
#include <mutex>
extern"C"{
#include <libavcodec/avcodec.h>
#include <libavformat/avformat.h>
#include <libavutil/imgutils.h>
#include <libavutil/opt.h>
#include <libavutil/time.h>
}

enum class CodecType{
    H264,
    H265
};

struct CodecParams{
    int width;
    int height;
    int fps;
    int bitrate;
    CodecType codec_type;
    bool hw_enable;
};

class FFmpegCodec{

public:
    FFmpegCodec();
    ~FFmpegCodec();

    bool initEncoder(const CodecParams& codecParams);
    bool initDecoder(CodecType codecType);

    bool encode(std::vector<uint8_t>& frame_nv12,AVPacket** outPkt);
    bool decode(AVPacket* pkt,std::vector<uint8_t>& frame_nv12);

    bool flushEncoder(std::vector<AVPacket*>& outPkts);

    void releaseEncoder();
    void releaseDecoder();

    CodecParams getCodecParams() const;

private:
    // 检查FFmpeg返回值
    bool checkRet(int ret, const std::string& err_msg);
    bool initHWAccel();

private:

    CodecParams m_codec_params;
    // 编码器
    AVCodecContext* m_encode_ctx = nullptr;
    AVCodec* m_encoder = nullptr;
    AVFrame* m_enc_frame = nullptr;
    bool m_is_enc_inited = false;
    int m_enc_frame_idx = 0; 
    // 解码器
    AVCodecContext* m_decode_ctx = nullptr;
    AVCodec* m_decoder = nullptr;
    AVFrame* m_dec_frame = nullptr;
    bool m_is_dec_inited = false;

    std::mutex m_encode_mutex;
    std::mutex m_decode_mutex;


};