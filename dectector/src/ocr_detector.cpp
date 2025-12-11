#include "ocr_detector.h"
#include "logger.h"
#include <chrono>
#include <algorithm>

#define INDENT "    "
#define THRESHOLD 0.3                                // pixel score threshold
#define BOX_THRESHOLD 0.6                            // box score threshold
#define USE_DILATION false                           // whether to do dilation, true or false
#define DB_SCORE_MODE "slow"                         // slow or fast. slow for polygon mask; fast for rectangle mask
#define DB_BOX_TYPE "poly"                           // poly or quad. poly for returning polygon box; quad for returning rectangle box
#define DB_UNCLIP_RATIO 1.5                          // unclip ratio for poly type


// 配置参数
const float DEFAULT_CONF_THRES = 0.5f;
const float DEFAULT_IOU_THRES = 0.5f;
const int INPUT_WIDTH = 640;
const int INPUT_HEIGHT = 640;

// 构造函数（移除脚本路径参数）
OcrDetector::OcrDetector(const std::string& det_model_path,const std::string& rec_model_path):
    m_det_model_path(det_model_path),
    m_rec_model_path(rec_model_path),
    m_is_initialized(false)
{
    
}

// 析构函数（释放RKNN资源）
OcrDetector::~OcrDetector(){
    int ret = release_ppocr_model(&rknn_app_ctx.det_context);
    if(ret != 0){
        LOG_WARN("release_ppocr_model det_context failed!");
    }

    ret = release_ppocr_model(&rknn_app_ctx.rec_context);
    if(ret != 0){
        LOG_WARN("release_ppocr_model rec_context failed!");
    }

    // if (m_src_image.virt_addr != NULL) {
    //     free(m_src_image.virt_addr);
    // }

    m_is_initialized = false;
}



// 初始化RKNN模型
bool OcrDetector::init() {
  
    int ret;
    memset(&rknn_app_ctx, 0, sizeof(ppocr_system_app_context));
    memset(&m_results, 0, sizeof(ppocr_text_recog_array_result_t));
    //初始化文本检测模型
    ret = init_ppocr_model(m_det_model_path.c_str(),&rknn_app_ctx.det_context);
    if(ret != 0){
        LOG_ERROR("文件检测模型初始化失败：%s",m_det_model_path);
        return false;
    }

        //初始化文本识别模型
    ret = init_ppocr_model(m_rec_model_path.c_str(),&rknn_app_ctx.rec_context);
    if(ret != 0){
        LOG_ERROR("文件识别模型初始化失败：%s",m_rec_model_path);
        return false;
    }

    memset(&m_src_image, 0, sizeof(image_buffer_t));
    m_params.threshold = THRESHOLD;
    m_params.box_threshold = BOX_THRESHOLD;
    m_params.use_dilate = USE_DILATION;
    m_params.db_score_mode = DB_SCORE_MODE;
    m_params.db_box_type = DB_BOX_TYPE;
    m_params.db_unclip_ratio = DB_UNCLIP_RATIO;
    const unsigned char blue[] = {0, 0, 255};

    m_is_initialized = true;
    LOG_INFO("RKNN模型初始化成功");
    return true;
   
}

// 推理函数
std::vector<DetectionObject> OcrDetector::detect(const cv::Mat& bgr_mat, uint32_t& infer_time) {
    std::vector<DetectionObject> results;
    if (!m_is_initialized) {
        LOG_ERROR("OCR未初始化，请先调用init()");
        throw std::runtime_error("OCR未初始化，请先调用init()");
    }

    if (bgr_mat.empty() || bgr_mat.type() != CV_8UC3) {
        LOG_ERROR("输入图像必须是BGR格式的CV_8UC3类型");
        throw std::runtime_error("输入图像必须是BGR格式的CV_8UC3类型");
    }

    
    // cv::cvtColor(bgr_mat, bgr_mat, cv::COLOR_BGR2RGB);
    memset(&m_src_image, 0, sizeof(m_src_image));
    memset(&m_results, 0, sizeof(m_results));
    // 填充输入图像数据
    //cv::rotate(bgr_mat, bgr_mat, cv::ROTATE_90_COUNTERCLOCKWISE);
    m_src_image.height = bgr_mat.rows;
    m_src_image.width = bgr_mat.cols;
    m_src_image.width_stride = bgr_mat.step[0];
    m_src_image.virt_addr = bgr_mat.data;
    m_src_image.format = IMAGE_FORMAT_RGB888;
    m_src_image.size = bgr_mat.total() * bgr_mat.elemSize();

    int ret = inference_ppocr_system_model(&rknn_app_ctx, &m_src_image, &m_params, &m_results);
    if(ret != 0){
        LOG_ERROR("当前帧检测失败");
        return results;
    }
    LOG_INFO("m_results.count: %d",m_results.count);
    for (int i = 0; i < m_results.count; ++i) {
        const ppocr_text_recog_result_t& text_result = m_results.text_result[i];
        const rknn_quad_t& quad_box = text_result.box;
        const ppocr_rec_result& rec_result = text_result.text;

        // 4.1 计算四边形的最小外接矩形（转换为DetectionObject的矩形框）
        float x1 = std::min({
            static_cast<float>(quad_box.left_top.x),
            static_cast<float>(quad_box.right_top.x),
            static_cast<float>(quad_box.left_bottom.x),
            static_cast<float>(quad_box.right_bottom.x)
        });
        float y1 = std::min({
            static_cast<float>(quad_box.left_top.y),
            static_cast<float>(quad_box.right_top.y),
            static_cast<float>(quad_box.left_bottom.y),
            static_cast<float>(quad_box.right_bottom.y)
        });
        float x2 = std::max({
            static_cast<float>(quad_box.left_top.x),
            static_cast<float>(quad_box.right_top.x),
            static_cast<float>(quad_box.left_bottom.x),
            static_cast<float>(quad_box.right_bottom.x)
        });
        float y2 = std::max({
            static_cast<float>(quad_box.left_top.y),
            static_cast<float>(quad_box.right_top.y),
            static_cast<float>(quad_box.left_bottom.y),
            static_cast<float>(quad_box.right_bottom.y)
        });

        // 4.2 创建DetectionObject并填充数据
        DetectionObject obj;
        obj.x1 = x1;
        obj.y1 = y1;
        obj.x2 = x2;
        obj.y2 = y2;
        obj.text = std::string(rec_result.str, rec_result.str_size);  // 使用str_size确保只复制有效文本
        std::cout << "DetectionObject: "
          << "x1=" << obj.x1 << ' '
          << "y1=" << obj.y1 << ' '
          << "x2=" << obj.x2 << ' '
          << "y2=" << obj.y2 << ' '
          << "text=\"" << obj.text << std::endl;
        // 4.3 添加到结果向量
        results.push_back(obj);
    }

    return results;
}
