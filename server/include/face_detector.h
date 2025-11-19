// #pragma once
// #include "face_def.h" 
// #include <opencv2/core/core.hpp>
// #include <opencv2/objdetect/objdetect.hpp>
// #include <opencv2/face.hpp>
// #include <vector>
// #include <string>
// #include <mutex>

// // 人脸注册请求结构体
// struct FaceRegisterReq {
//     std::string user_id;     
//     cv::Mat face_img;        
// };

// // 人脸注册响应结构体
// struct FaceRegisterRsp {
//     bool success;            
//     std::string user_id;     
//     std::string msg;         
// };


// struct FaceResult
// {
//     int x;
//     int y;
//     int width;
//     int height;
//     float confidence;
// };

// class FaceDetector{
// public:
//     FaceDetector(
//         float detect_scale = 1.1f,    // 人脸检测缩放因子
//         int detect_neighbors = 4,     // 检测最小邻域数
//         int min_face_size = 50,       // 最小人脸尺寸
//         double match_threshold = 80.0 // 识别匹配阈值（越小越容易匹配，建议70-90）
//     );
//     ~FaceDetector();

//     bool init(const std::string& model_path);
//     bool registerFace(const FaceRegisterReq& req, FaceRegisterRsp& rsp);
//     bool recognize(const cv::Mat& frame_bgr, RecognitionResult& rec_result, bool draw_result = false);
//     bool extractFaceROI(const cv::Mat& frame_bgr, cv::Mat& face_roi);
//     bool deleteRegisteredFace(const std::string& user_id);  // 删除已注册用户
//     int getRegisteredCount() const;                         // 获取注册用户数量
//     std::string getCurrentTimestamp() const;
//     bool isInitialized() const { return m_is_initialized; }

// private:
//     cv::CascadeClassifier m_face_detector;          // 人脸检测器（定位人脸位置）
//     cv::Ptr<cv::face::LBPHFaceRecognizer> m_recognizer; // LBPH人脸识别器（特征提取+匹配）

//     std::map<std::string, cv::Mat> m_registered_features; // 特征向量（供匹配）
//     std::map<std::string, cv::Mat> m_registered_faces;    // 人脸图像（供后续验证）

//     // 配置参数
//     float m_detect_scale;      // 检测缩放因子
//     int m_detect_neighbors;    // 检测最小邻域数
//     int m_min_face_size;       // 最小人脸尺寸
//     double m_match_threshold;  // 识别匹配阈值

//     // 状态标识
//     bool m_is_initialized;     // 是否初始化成功
//     std::mutex m_mutex;        // 线程安全锁（注册/识别/特征库操作互斥）
// };