#include "ocr_det_model.h"
#include "file_utils.h"
#include "image_utils.h"
#include "logger.h"
#include <chrono>
#include <iostream>
using namespace std::chrono;

OcrDetModel::OcrDetModel(const std::string& model_path):
    m_model_path(model_path)
{

}
OcrDetModel::~OcrDetModel(){
    release();
}

bool OcrDetModel::init(rknn_app_context_t* app_ctx){
    m_app_ctx = app_ctx;
    int ret = init_ppocr_model(m_model_path.c_str(),m_app_ctx);
    if(ret < 0){
        LOG_ERROR("init_ppocr_model failed");
        return false;
    }

    return true;
}   
    

int OcrDetModel::inference(image_buffer_t* src_img, 
                            ppocr_det_postprocess_params* params,
                            ppocr_det_result* out_result)
{
    int ret;
    image_buffer_t img;
    rknn_input inputs[1];
    rknn_output outputs[1];

    memset(&img, 0, sizeof(image_buffer_t));
    memset(inputs, 0, sizeof(inputs));
    memset(outputs, 0, sizeof(outputs));

    // 预处理阶段
    img.width = m_app_ctx->model_width;
    img.height = m_app_ctx->model_height;
    img.format = IMAGE_FORMAT_RGB888;
    img.size = get_image_size(&img);
    img.virt_addr = (unsigned char*)malloc(img.size);
    if (img.virt_addr == NULL) {
        LOG_INFO("malloc buffer size:%d fail!\n", img.size);
        return -1;
    }

    ret = convert_image(src_img, &img, NULL, NULL, 0);
    if (ret < 0) {
        LOG_INFO("convert_image fail! ret=%d\n", ret);
        return -1;
    }

    // 设置输入数据
    inputs[0].index = 0;
    inputs[0].type  = RKNN_TENSOR_UINT8;
    inputs[0].fmt   = RKNN_TENSOR_NHWC;
    inputs[0].size  = m_app_ctx->model_width * m_app_ctx->model_height * m_app_ctx->model_channel;
    inputs[0].buf   = img.virt_addr;

    float scale_w = (float)src_img->width / (float)img.width;
    float scale_h = (float)src_img->height / (float)img.height;

    ret = rknn_inputs_set(m_app_ctx->rknn_ctx, 1, inputs);
    if (ret < 0) {
        LOG_INFO("rknn_input_set fail! ret=%d\n", ret);
        return -1;
    }

    // 推理阶段
    ret = rknn_run(m_app_ctx->rknn_ctx, nullptr);
    if (ret < 0) {
        LOG_INFO("rknn_run fail! ret=%d\n", ret);
        return -1;
    }

    // 后处理阶段
    outputs[0].want_float = 1;
    ret = rknn_outputs_get(m_app_ctx->rknn_ctx, 1, outputs, NULL);
    if (ret < 0) {
        LOG_INFO("rknn_outputs_get fail! ret=%d\n", ret);
        goto out;
    }

    ret = dbnet_postprocess((float*)outputs[0].buf, m_app_ctx->model_width, m_app_ctx->model_height, 
                                            params->threshold, params->box_threshold, params->use_dilate, params->db_score_mode, 
                                            params->db_unclip_ratio, params->db_box_type,
                                            scale_w, scale_h, out_result);
    
    rknn_outputs_release(m_app_ctx->rknn_ctx, 1, outputs);

out:
    if (img.virt_addr != NULL) {
        free(img.virt_addr);
    }

    return ret; 


}

int OcrDetModel::inference(image_buffer_t* src_img, 
                            ppocr_det_postprocess_params* params,
                            ppocr_det_result* out_result,
                            long long* det_pre_ms,
                            long long* det_infer_ms,
                            long long* det_post_ms)
{
    int ret;
    image_buffer_t img;
    rknn_input inputs[1];
    rknn_output outputs[1];

    memset(&img, 0, sizeof(image_buffer_t));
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
    img.width = m_app_ctx->model_width;
    img.height = m_app_ctx->model_height;
    img.format = IMAGE_FORMAT_RGB888;
    img.size = get_image_size(&img);
    img.virt_addr = (unsigned char*)malloc(img.size);
    if (img.virt_addr == NULL) {
        LOG_INFO("malloc buffer size:%d fail!\n", img.size);
        return -1;
    }

    ret = convert_image(src_img, &img, NULL, NULL, 0);
    if (ret < 0) {
        LOG_INFO("convert_image fail! ret=%d\n", ret);
        return -1;
    }

    // 设置输入数据
    inputs[0].index = 0;
    inputs[0].type  = RKNN_TENSOR_UINT8;
    inputs[0].fmt   = RKNN_TENSOR_NHWC;
    inputs[0].size  = m_app_ctx->model_width * m_app_ctx->model_height * m_app_ctx->model_channel;
    inputs[0].buf   = img.virt_addr;

    float scale_w = (float)src_img->width / (float)img.width;
    float scale_h = (float)src_img->height / (float)img.height;

    ret = rknn_inputs_set(m_app_ctx->rknn_ctx, 1, inputs);
    if (ret < 0) {
        LOG_INFO("rknn_input_set fail! ret=%d\n", ret);
        return -1;
    }
    preprocess_end = high_resolution_clock::now();
    *det_pre_ms = duration_cast<milliseconds>(preprocess_end - preprocess_start).count();
    //LOG_INFO("Detect preprocess time: %lld ms\n", *det_pre_ms);

    // 推理阶段
    infer_start = high_resolution_clock::now();
    ret = rknn_run(m_app_ctx->rknn_ctx, nullptr);
    infer_end = high_resolution_clock::now();
    *det_infer_ms = duration_cast<milliseconds>(infer_end - infer_start).count();
    //LOG_INFO("Detect inference time: %lld ms\n", *det_infer_ms);
    if (ret < 0) {
        LOG_INFO("rknn_run fail! ret=%d\n", ret);
        return -1;
    }

    // 后处理阶段
    postprocess_start = high_resolution_clock::now();
    outputs[0].want_float = 1;
    ret = rknn_outputs_get(m_app_ctx->rknn_ctx, 1, outputs, NULL);
    if (ret < 0) {
        LOG_INFO("rknn_outputs_get fail! ret=%d\n", ret);
        goto out;
    }

    ret = dbnet_postprocess((float*)outputs[0].buf, m_app_ctx->model_width, m_app_ctx->model_height, 
                                            params->threshold, params->box_threshold, params->use_dilate, params->db_score_mode, 
                                            params->db_unclip_ratio, params->db_box_type,
                                            scale_w, scale_h, out_result);
    
    rknn_outputs_release(m_app_ctx->rknn_ctx, 1, outputs);
    postprocess_end = high_resolution_clock::now();
    *det_post_ms = duration_cast<milliseconds>(postprocess_end - postprocess_start).count();
    //LOG_INFO("Detect postprocess time: %lld ms\n", *det_post_ms);

out:
    if (img.virt_addr != NULL) {
        free(img.virt_addr);
    }

    return ret; 
}

void OcrDetModel::release(){
    release_ppocr_model(m_app_ctx);
}

rknn_context *OcrDetModel::get_rknn_context() {
    return &(m_app_ctx->rknn_ctx);
}

int OcrDetModel::get_model_width() const{
    return m_app_ctx->model_width;
}
int OcrDetModel::get_model_height() const{
    return m_app_ctx->model_height;
}