// #include "face_detector.h"
// #include "logger.h"
// #include <opencv2/imgproc/imgproc.hpp>
// #include <opencv2/highgui/highgui.hpp>
// #include <iostream>
// #include <ctime>
// #include <sstream>

// FaceDetector::FaceDetector(float detect_scale, int detect_neighbors, int min_face_size, double match_threshold)
//     : m_detect_scale(detect_scale),
//       m_detect_neighbors(detect_neighbors),
//       m_min_face_size(min_face_size),
//       m_match_threshold(match_threshold),
//       m_is_initialized(false) {
//     // 初始化LBPH人脸识别器
//     m_recognizer = cv::face::LBPHFaceRecognizer::create();
// }

// FaceDetector::~FaceDetector() {
//     m_registered_features.clear();
//     m_registered_faces.clear();
// }

// bool FaceDetector::init(const std::string& model_path){
//     std::lock_guard<std::mutex> lock(m_mutex);
//     LOG_INFO("人脸检测模型初始化");
//     if(model_path.empty()){
//         LOG_ERROR("模型路径为空");
//         return false;
//     }

//     // 加载人脸检测模型
//     if(!m_face_detector.load(model_path)){
//         LOG_ERROR("模型路径加载失败");
//         return false;
//     }

//     // 配置识别器阈值
//     m_recognizer->setThreshold(m_match_threshold);

//     m_is_initialized = true;
//     std::cout << "FaceDetector: 初始化成功！匹配阈值：" << m_match_threshold << std::endl;
//     return true;

// }

// bool FaceDetector::extractFaceROI(const cv::Mat& frame_bgr, cv::Mat& face_roi) {
//     if (!m_is_initialized || frame_bgr.empty()) {
//         std::cerr << "FaceRecognition: 未初始化或输入帧无效！" << std::endl;
//         return false;
//     }

//     // 预处理：BGR→灰度图+直方图均衡化
//     cv::Mat frame_gray;
//     cvtColor(frame_bgr, frame_gray, cv::COLOR_BGR2GRAY);
//     equalizeHist(frame_gray, frame_gray);

//     // 检测人脸位置
//     std::vector<cv::Rect> faces;
//     m_face_detector.detectMultiScale(
//         frame_gray,
//         faces,
//         m_detect_scale,
//         m_detect_neighbors,
//         0,
//         cv::Size(m_min_face_size, m_min_face_size)
//     );

//     // 只取最大的单个人脸（注册时默认单人脸）
//     if (faces.empty()) {
//         std::cerr << "FaceRecognition: 未检测到人脸！" << std::endl;
//         return false;
//     }
//     if (faces.size() > 1) {
//         std::cerr << "FaceRecognition: 检测到多个人脸，仅取最大的一个！" << std::endl;
//     }

//     // 提取人脸ROI（灰度图）
//     cv::Rect max_face = faces[0];
//     for (const auto& face : faces) {
//         if (face.area() > max_face.area()) max_face = face;
//     }
//     face_roi = frame_gray(max_face).clone();

//     // 调整人脸尺寸
//     resize(face_roi, face_roi, cv::Size(100, 100));

//     return true;
// }

// bool FaceDetector::registerFace(const FaceRegisterReq& req, FaceRegisterRsp& rsp){
//     std::lock_guard<std::mutex> lock(m_mutex);

//     rsp.success = false;
//     rsp.user_id = req.user_id;

//     if(!m_is_initialized){
//         rsp.msg = "识别器未初始化！";
//         LOG_ERROR("识别器未初始化！");
//         return false;
//     }

//     if (req.user_id.empty() || req.face_img.empty()) {
//         rsp.msg = "用户ID为空或人脸图像无效！";
//         LOG_ERROR("用户ID为空或人脸图像无效！");
//         return false;
//     }

//     // 从注册图像中提取人脸ROI
//     cv::Mat face_roi;
//     if(!extractFaceROI(req.face_img,face_roi)){
//         rsp.msg = "从图像中提取人脸失败！";
//         return false;
//     }

//     // 检查用户是否已经注册
//     if(m_registered_features.count(req.user_id) > 0){
//         rsp.msg = "用户已注册！";
//         LOG_WARN("用户已注册！");
//     }

//     // 提取人脸特征
//     std::vector<cv::Mat> faces;
//     std::vector<int> labels;
//     int new_label = m_registered_features.size() + 1;  // 从1开始，0表示未知

//     int label_idx = 1;
//     for (const auto& iter : m_registered_faces) {   // 加入现有注册特征（保持识别器连续性）
//         std::string uid = iter.first;       // 用户ID
//         cv::Mat feat_face = iter.second;    // 人脸特征图像
//         faces.push_back(feat_face);
//         labels.push_back(label_idx++);
//     }

//     // 加入新注册的人脸
//     faces.push_back(face_roi);
//     labels.push_back(new_label);

//     // 训练识别器（更新特征库）
//     m_recognizer->train(faces, labels);

//      // 保存到本地特征库
//     m_registered_features[req.user_id] = face_roi; // 保存特征对应的人脸（用于后续更新）
//     m_registered_faces[req.user_id] = face_roi;    // 保存人脸图像

//     rsp.success = true;
//     rsp.msg = "注册成功！当前注册用户数：" + std::to_string(m_registered_features.size());
//     std::cout << "FaceRecognition: " << rsp.msg << "（用户ID：" << req.user_id << "）" << std::endl;

//     return true;
// }

// bool FaceDetector::recognize(const cv::Mat& frame_bgr, RecognitionResult& rec_result, bool draw_result) {
//     std::lock_guard<std::mutex> lock(m_mutex);

//     rec_result.is_recognized = false;
//     rec_result.confidence = 0.0f;
//     rec_result.user_id = "unknown";
//     rec_result.timestamp = getCurrentTimestamp();

//     if(!m_is_initialized){
//         LOG_ERROR("模型未初始化");
//         return false;
//     }

//     if(frame_bgr.empty() || frame_bgr.channels() != 3){
//         LOG_ERROR("输入帧无效");
//         return false;
//     }

//     // 预处理：BGR-》灰度图
//     cv::Mat frame_gray;
//     cvtColor(frame_bgr,frame_gray,cv::COLOR_BGR2GRAY);

//     // 直方图均衡化
//     equalizeHist(frame_gray,frame_gray);

//     // 人脸检测
//     std::vector<cv::Rect> faces;
//     m_face_detector.detectMultiScale(frame_gray,
//                                     faces,
//                                     m_detect_scale,
//                                     m_detect_neighbors,
//                                     0,
//                                     cv::Size(m_min_face_size, m_min_face_size)
//                                     );

//     // 未检测到人脸
//     if(faces.empty()){
//         LOG_WARN("未检测到人脸");
//         return true;
//     }

//     // 取最大人脸进行识别（单人脸场景）
//     cv::Rect target_face = faces[0];
//     for (const auto& face : faces) {
//         if (face.area() > target_face.area()) target_face = face;
//     }

//     // 提取人脸ROI并调整尺寸
//     cv::Mat face_roi = frame_gray(target_face).clone();
//     resize(face_roi, face_roi, cv::Size(100, 100));

//     // 特征匹配（识别）
//     int predicted_label = -1;
//     double confidence = 0.0;
//     m_recognizer->predict(face_roi, predicted_label, confidence);

//     // 解析匹配结果（置信度转换：OpenCV的confidence越小，匹配度越高）
//     float match_confidence = 1.0f - (static_cast<float>(confidence) / m_match_threshold);
//     match_confidence = std::max(0.0f, std::min(1.0f, match_confidence)); // 归一化到0-1

//     if (predicted_label > 0 && predicted_label <= static_cast<int>(m_registered_features.size())) {
//         // 匹配到已注册用户（根据label找到用户ID）
//         auto it = m_registered_features.begin();
//         std::advance(it, predicted_label - 1); // label从1开始，迭代器从0开始
//         rec_result.user_id = it->first;
//         rec_result.is_recognized = true;
//         rec_result.confidence = match_confidence;
//     } else {
//         // 未匹配到（未知用户）
//         rec_result.user_id = "unknown";
//         rec_result.is_recognized = false;
//         rec_result.confidence = 0.0f;
//     }
      

//     // 在BGR帧上绘制人脸框（绿色框，线宽2）
//     // if (draw_result) {
//     //     // 绘制人脸框（绿色：匹配成功，红色：未知）
//     //     cv::Scalar color = rec_result.is_recognized ? cv::Scalar(0, 255, 0) : cv::Scalar(0, 0, 255);
//     //     rectangle(frame_bgr, target_face, color, 2);

//     //     // 绘制识别信息文本
//     //     std::string text = rec_result.is_recognized 
//     //         ? (rec_result.user_id + " (%.2f)").c_str() 
//     //         : "unknown";
//     //     char text_buf[128];
//     //     sprintf(text_buf, text.c_str(), rec_result.confidence);
//     //     putText(
//     //         frame_bgr,
//     //         text_buf,
//     //         cv::Point(target_face.x, target_face.y - 10),
//     //         cv::FONT_HERSHEY_SIMPLEX,
//     //         0.5,
//     //         color,
//     //         1
//     //     );
//     // }

//     // 打印检测结果（调试用）
//    std::cout << "FaceRecognition: 识别结果 - 用户：" << rec_result.user_id 
//               << "，置信度：" << rec_result.confidence 
//               << "，匹配状态：" << (rec_result.is_recognized ? "成功" : "失败") << std::endl;

//     return true;
// }

// bool FaceDetector::deleteRegisteredFace(const std::string& user_id) {
//     std::lock_guard<std::mutex> lock(m_mutex);

//     if (m_registered_features.erase(user_id) == 0) {
//         std::cerr << "FaceRecognition: 未找到用户ID：" << user_id << std::endl;
//         return false;
//     }
//     m_registered_faces.erase(user_id);

//     // 重新训练识别器（更新特征库）
//     std::vector<cv::Mat> faces;
//     std::vector<int> labels;
//     int label_idx = 1;
//     for (const auto& iter : m_registered_faces) {
//         std::string uid = iter.first;
//         cv::Mat feat_face = iter.second;
//         faces.push_back(feat_face);
//         labels.push_back(label_idx++);
//     }
//     if (!faces.empty()) {
//         m_recognizer->train(faces, labels);
//     } else {
//         m_recognizer = cv::face::LBPHFaceRecognizer::create(); // 清空识别器
//     }

//     std::cout << "FaceRecognition: 删除用户成功！剩余注册用户数：" << m_registered_features.size() << std::endl;
//     return true;
// }


// int FaceDetector::getRegisteredCount() const {
//     return static_cast<int>(m_registered_features.size());
// }


// std::string FaceDetector::getCurrentTimestamp() const {
//     time_t now = time(nullptr);
//     char buf[64];
//     strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
//     return std::string(buf);
// }