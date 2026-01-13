#pragma once

#include "ppocr_system.h"

class OcrRecModel{
public:
    OcrRecModel(const std::string& model_path);
    ~OcrRecModel();

    bool init(rknn_context* ctx_in,bool copy_weight);
    int inference(image_buffer_t* src_img, ppocr_rec_result* out_result);
    int inference(image_buffer_t* src_img, ppocr_rec_result* out_result,
                    long long* rec_pre_ms,    
                    long long* rec_infer_ms,  
                    long long* rec_post_ms);

    void release();
    rknn_context* get_rknn_context();
    int get_model_width() const;
    int get_model_height() const;

private:
    std::string m_model_path;
    rknn_app_context_t m_app_ctx;

};