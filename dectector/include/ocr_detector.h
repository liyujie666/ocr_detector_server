#pragma once
#include "ppocr_system.h"
#include "image_utils.h"
#include "file_utils.h"
#include <opencv2/opencv.hpp>
#include <string>
#include <iostream>
#include <vector>
#include "rknn_api.h"
#include "face_def.h"

class OcrDetector{
public:
    OcrDetector(const std::string& det_model_path,const std::string& rec_model_path); 
    ~OcrDetector();

    bool init();
    std::vector<DetectionObject> detect(const cv::Mat& bgr_mat, uint32_t& infer_time);

private:
    std::string m_det_model_path;   // 检测模型路径
    std::string m_rec_model_path;   // 识别模型路径
    bool m_is_initialized;
    
    ppocr_system_app_context rknn_app_ctx;  // RKNN上下文
    image_buffer_t m_src_image;
    ppocr_text_recog_array_result_t m_results;
    ppocr_det_postprocess_params m_params;
        
};
