#pragma once

#include "ppocr_system.h"

class OcrDetModel{
public:
    OcrDetModel(const std::string& model_path);
    ~OcrDetModel();

    bool init(rknn_app_context_t* app_ctx);
    int inference(image_buffer_t* src_img, 
                    ppocr_det_postprocess_params* params,
                    ppocr_det_result* out_result);
    int inference(image_buffer_t* src_img, 
                    ppocr_det_postprocess_params* params,
                    ppocr_det_result* out_result,
                    long long* det_pre_ms,
                    long long* det_infer_ms,
                    long long* det_post_ms);
    void release();
    rknn_context* get_rknn_context();
    int get_model_width() const;
    int get_model_height() const;

private:
    std::string m_model_path;
    rknn_app_context_t* m_app_ctx;

};