#include "ocr_rec_model.h"
#include "logger.h"
#include <opencv2/opencv.hpp>
#include <iostream>
#include <chrono>
#include <numeric>
using namespace std::chrono;

OcrRecModel::OcrRecModel(const std::string &model_path)
    : m_model_path(model_path)
{
    memset(&m_app_ctx, 0, sizeof(m_app_ctx));
}
OcrRecModel::~OcrRecModel(){
    release();
}

bool OcrRecModel::init(rknn_context *ctx_in, bool copy_weight){
    int ret = init_ppocr_model(m_model_path.c_str(),&m_app_ctx,ctx_in,copy_weight);
    if(ret < 0){
        LOG_ERROR("init_ppocr_model failed");
        return false;
    }

    return true;
}
int OcrRecModel::inference(image_buffer_t *src_img, ppocr_rec_result *out_result){
    int ret;
    rknn_input inputs[1];
    rknn_output outputs[1];
    int allow_slight_change = 1;

    memset(inputs, 0, sizeof(inputs));
    memset(outputs, 0, sizeof(outputs));

    // 预处理阶段
    float ratio = src_img->width / float(src_img->height);
    int resized_w;
    int imgW = m_app_ctx.model_width, imgH = m_app_ctx.model_height;
    if (std::ceil(imgH*ratio) > imgW) {
        resized_w = imgW;
    }
    else {
        resized_w = std::ceil(imgH*ratio);
    }

    cv::Mat img_M = cv::Mat(src_img->height, src_img->width, CV_8UC3,(uint8_t*)src_img->virt_addr);
    cv::resize(img_M, img_M, cv::Size(resized_w, imgH));
    img_M.convertTo(img_M, CV_32FC3);
    img_M = (img_M - 127.5)/127.5;
    if (resized_w < imgW) {
        copyMakeBorder(img_M, img_M, 0, 0, 0, imgW- resized_w, cv::BORDER_CONSTANT, 0);
    }

    // 设置输入数据
    inputs[0].index = 0;
    inputs[0].type  = RKNN_TENSOR_FLOAT32;
    inputs[0].fmt   = RKNN_TENSOR_NHWC;
    inputs[0].size  = m_app_ctx.model_width * m_app_ctx.model_height * m_app_ctx.model_channel * sizeof(float);
    inputs[0].buf = malloc(inputs[0].size);
    memcpy(inputs[0].buf, img_M.data, inputs[0].size);

    ret = rknn_inputs_set(m_app_ctx.rknn_ctx, 1, inputs);
    if (ret < 0) {
        printf("rknn_input_set fail! ret=%d\n", ret);
        return -1;
    }

    // 推理阶段
    ret = rknn_run(m_app_ctx.rknn_ctx, nullptr);
    if (ret < 0) {
        printf("rknn_run fail! ret=%d\n", ret);
        return -1;
    }

    // 后处理阶段
    int out_len_seq = m_app_ctx.model_width / 8;
    outputs[0].want_float = 1;
    ret = rknn_outputs_get(m_app_ctx.rknn_ctx, 1, outputs, NULL);
    if (ret < 0) {
        printf("rknn_outputs_get fail! ret=%d\n", ret);
        goto out;
    }

    ret = rec_postprocess((float*)outputs[0].buf, MODEL_OUT_CHANNEL, out_len_seq, out_result);
    
    rknn_outputs_release(m_app_ctx.rknn_ctx, 1, outputs);

out:
    if (inputs[0].buf != NULL) {
        free(inputs[0].buf);
    }

    return ret;
}
int OcrRecModel::inference(image_buffer_t *src_img, ppocr_rec_result *out_result,
                            long long *rec_pre_ms,
                            long long *rec_infer_ms,
                            long long *rec_post_ms) 
{
    int ret;
    rknn_input inputs[1];
    rknn_output outputs[1];
    int allow_slight_change = 1;

    memset(inputs, 0, sizeof(inputs));
    memset(outputs, 0, sizeof(outputs));

    // 时间点定义
    auto preprocess_start = high_resolution_clock::now();
    auto preprocess_end = high_resolution_clock::now();
    auto infer_start = high_resolution_clock::now();
    auto infer_end = high_resolution_clock::now();
    auto postprocess_start = high_resolution_clock::now();
    auto postprocess_end = high_resolution_clock::now();
    long long postprocess_ms;

    // 预处理阶段
    preprocess_start = high_resolution_clock::now();
    float ratio = src_img->width / float(src_img->height);
    int resized_w;
    int imgW = m_app_ctx.model_width, imgH = m_app_ctx.model_height;
    if (std::ceil(imgH*ratio) > imgW) {
        resized_w = imgW;
    }
    else {
        resized_w = std::ceil(imgH*ratio);
    }

    cv::Mat img_M = cv::Mat(src_img->height, src_img->width, CV_8UC3,(uint8_t*)src_img->virt_addr);
    cv::resize(img_M, img_M, cv::Size(resized_w, imgH));
    img_M.convertTo(img_M, CV_32FC3);
    img_M = (img_M - 127.5)/127.5;
    if (resized_w < imgW) {
        copyMakeBorder(img_M, img_M, 0, 0, 0, imgW- resized_w, cv::BORDER_CONSTANT, 0);
    }

    // 设置输入数据
    inputs[0].index = 0;
    inputs[0].type  = RKNN_TENSOR_FLOAT32;
    inputs[0].fmt   = RKNN_TENSOR_NHWC;
    inputs[0].size  = m_app_ctx.model_width * m_app_ctx.model_height * m_app_ctx.model_channel * sizeof(float);
    inputs[0].buf = malloc(inputs[0].size);
    memcpy(inputs[0].buf, img_M.data, inputs[0].size);

    ret = rknn_inputs_set(m_app_ctx.rknn_ctx, 1, inputs);
    if (ret < 0) {
        printf("rknn_input_set fail! ret=%d\n", ret);
        return -1;
    }
    preprocess_end = high_resolution_clock::now();
    *rec_pre_ms = duration_cast<milliseconds>(preprocess_end - preprocess_start).count();
    printf("Recog preprocess time: %lld ms\n", *rec_pre_ms);

    // 推理阶段
    infer_start = high_resolution_clock::now();
    ret = rknn_run(m_app_ctx.rknn_ctx, nullptr);
    infer_end = high_resolution_clock::now();
    *rec_infer_ms = duration_cast<milliseconds>(infer_end - infer_start).count();
    printf("Recog inference time: %lld ms\n", *rec_infer_ms);
    if (ret < 0) {
        printf("rknn_run fail! ret=%d\n", ret);
        return -1;
    }

    // 后处理阶段
    postprocess_start = high_resolution_clock::now();
    int out_len_seq = m_app_ctx.model_width / 8;
    outputs[0].want_float = 1;
    ret = rknn_outputs_get(m_app_ctx.rknn_ctx, 1, outputs, NULL);
    if (ret < 0) {
        printf("rknn_outputs_get fail! ret=%d\n", ret);
        goto out;
    }

    ret = rec_postprocess((float*)outputs[0].buf, MODEL_OUT_CHANNEL, out_len_seq, out_result);
    
    rknn_outputs_release(m_app_ctx.rknn_ctx, 1, outputs);
    postprocess_end = high_resolution_clock::now();
    *rec_post_ms = duration_cast<milliseconds>(postprocess_end - postprocess_start).count();
    printf("Recog postprocess time: %lld ms\n", *rec_post_ms);

out:
    if (inputs[0].buf != NULL) {
        free(inputs[0].buf);
    }

    return ret;
}
                            
void OcrRecModel::release(){
    release_ppocr_model(&m_app_ctx);
}
rknn_context *OcrRecModel::get_rknn_context() {
    return &(m_app_ctx.rknn_ctx);
}
int OcrRecModel::get_model_width() const{
    return m_app_ctx.model_width;
}
int OcrRecModel::get_model_height() const{
    return m_app_ctx.model_height;
}