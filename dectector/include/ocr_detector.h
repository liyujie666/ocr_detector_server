#pragma once
#include "ppocr_system.h"
#include "image_utils.h"
#include "file_utils.h"
#include "face_def.h"
#include <opencv2/opencv.hpp>
#include <vector>
#include <memory>

class OcrDetModel;
class OcrRecModel;
class RknnPool;
class OcrDetector{
public:
    OcrDetector(const std::string& det_model_path,const std::string& rec_model_path,const int& thread_num); 
    ~OcrDetector();

    bool init();
    std::vector<DetectionObject> detect(const cv::Mat& bgr_mat, uint32_t& infer_time);
    int inference(ppocr_system_app_context* sys_app_ctx, image_buffer_t* src_img, ppocr_det_postprocess_params* params, ppocr_text_recog_array_result_t* out_result);
    void release();
private:
    std::string m_det_model_path;   // 检测模型路径
    std::string m_rec_model_path;   // 识别模型路径
    std::unique_ptr<OcrDetModel> m_det_model;       // det模型
    std::unique_ptr<RknnPool> m_rec_pool;          // rec模型（采用多线程推理）
    bool m_is_initialized;
    int m_thread_num;
    
    ppocr_system_app_context rknn_app_ctx;  // RKNN上下文
    image_buffer_t m_src_image;
    ppocr_text_recog_array_result_t m_results;
    ppocr_det_postprocess_params m_params;
        
};
