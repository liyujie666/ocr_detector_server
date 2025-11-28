#pragma once

#include "Python.h"
#include "face_def.h"
#include <opencv2/opencv.hpp>
#include <string>
#include <iostream>
#include <vector>
class OcrDetector{
public:
    OcrDetector(const std::string& script_path,const std::string& model_path);
    ~OcrDetector();

    bool init();
    std::vector<DetectionObject> detect(const cv::Mat& bgr_mat,uint32_t& infer_time);

private:
    std::string m_script_path;  // 脚本所在目录
    std::string m_model_path;   // 模型所在目录
    bool m_is_initialized;

    PyObject* m_ocr_model;      // 模型脚本模块
    PyObject* m_init_ocr_func;  // python初始化函数
    PyObject* m_run_ocr_func;   // python运行函数
};