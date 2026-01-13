#include "ocr_detector.h"
#include "ocr_det_model.h"
#include "rknn_pool.h"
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

// 单帧时间统计结构体
typedef struct {
    // 检测模型(det)
    long long det_pre;    
    long long det_infer;  
    long long det_post;   

    // 识别模型(rec)（一累计总和）
    long long rec_pre_total;  
    long long rec_infer_total; 
    long long rec_post_total;  

    // 单帧总时间(ms)
    long long total;
} FrameTimeStats;

static std::vector<FrameTimeStats> g_frame_stats_buffer;    // 全局缓冲区（存储最近10帧的统计数据）
static int g_frame_count = 0;                   // 当前已统计的帧数
const int per_frame = 30;


void calculate_frame_average() {
    if (g_frame_stats_buffer.size() != per_frame) {
        return; // 确保缓冲区有10帧数据
    }

    // 累加10帧的各阶段时间
    long long det_pre_sum = 0, det_infer_sum = 0, det_post_sum = 0;
    long long rec_pre_sum = 0, rec_infer_sum = 0, rec_post_sum = 0;
    long long total_sum = 0;

    for (const auto& frame_stats : g_frame_stats_buffer) {
        det_pre_sum += frame_stats.det_pre;
        det_infer_sum += frame_stats.det_infer;
        det_post_sum += frame_stats.det_post;

        rec_pre_sum += frame_stats.rec_pre_total;
        rec_infer_sum += frame_stats.rec_infer_total;
        rec_post_sum += frame_stats.rec_post_total;

        total_sum += frame_stats.total;
    }

    // 计算平均值
    printf("\n====== 30 Frames Average Time ======\n");
    printf("Detection:\n");
    printf("  Preprocess:  %.1f ms\n", det_pre_sum / (float)per_frame);
    printf("  Inference:   %.1f ms\n", det_infer_sum / (float)per_frame);
    printf("  Postprocess: %.1f ms\n", det_post_sum / (float)per_frame);

    printf("Recognition (per frame total):\n");
    printf("  Preprocess:  %.1f ms\n", rec_pre_sum / (float)per_frame);
    printf("  Inference:   %.1f ms\n", rec_infer_sum / (float)per_frame);
    printf("  Postprocess: %.1f ms\n", rec_post_sum / (float)per_frame);

    printf("Total (per frame): %.1f ms\n", total_sum / (float)per_frame);
    printf("====================================\n\n");

    // 清空缓冲区，准备下一轮统计
    g_frame_stats_buffer.clear();
    g_frame_count = 0;
}

// 构造函数（移除脚本路径参数）
OcrDetector::OcrDetector(const std::string& det_model_path,const std::string& rec_model_path,const int& thread_num):
    m_det_model_path(det_model_path),
    m_rec_model_path(rec_model_path),
    m_thread_num(thread_num),
    m_is_initialized(false)
{
   
}

// 析构函数（释放RKNN资源）
OcrDetector::~OcrDetector(){
    release();
}



// 初始化RKNN模型
bool OcrDetector::init() {

    int ret;
    memset(&rknn_app_ctx, 0, sizeof(ppocr_system_app_context));
    memset(&m_results, 0, sizeof(ppocr_text_recog_array_result_t));

    // 初始化det模型
    m_det_model = std::make_unique<OcrDetModel>(m_det_model_path);
    
    if(!m_det_model->init(&rknn_app_ctx.det_context)){
        LOG_ERROR("m_det_model init failed");
        return false;
    }

    // 初始化rec模型（采用线程池推理）
    m_rec_pool = std::make_unique<RknnPool>(m_rec_model_path,m_thread_num);

    // //初始化文本检测模型
    // ret = init_ppocr_model(m_det_model_path.c_str(),&rknn_app_ctx.det_context);
    // if(ret != 0){
    //     LOG_ERROR("文件检测模型初始化失败：%s",m_det_model_path);
    //     return false;
    // }

    //     //初始化文本识别模型
    // ret = init_ppocr_model(m_rec_model_path.c_str(),&rknn_app_ctx.rec_context);
    // if(ret != 0){
    //     LOG_ERROR("文件识别模型初始化失败：%s",m_rec_model_path);
    //     return false;
    // }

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

    int ret = inference(&rknn_app_ctx, &m_src_image, &m_params, &m_results);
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

using namespace std::chrono;
int OcrDetector::inference(ppocr_system_app_context* sys_app_ctx, image_buffer_t* src_img, ppocr_det_postprocess_params* params, ppocr_text_recog_array_result_t* out_result){
    int ret;
    // 仅统计总耗时
    auto total_start = high_resolution_clock::now();
    auto total_end = high_resolution_clock::now();

    total_start = high_resolution_clock::now();

    // 文本检测
    ppocr_det_result det_results;
    long long det_pre, det_infer, det_post; // det各阶段时间
    ret = inference_ppocr_det_model(&sys_app_ctx->det_context, src_img, params, &det_results,
                                    &det_pre, &det_infer, &det_post);
    //ret = m_det_model->inference(src_img,params,&det_results,&det_pre, &det_infer, &det_post);                           
    if (ret != 0) {
        LOG_ERROR("inference_ppocr_det_model fail! ret=%d", ret);
        return -1;
    }

    

    // 2. 初始化识别时间累计变量
    long long rec_pre_total = 0;    // 一帧中所有rec的预处理总时间
    long long rec_infer_total = 0;  // 一帧中所有rec的推理总时间
    long long rec_post_total = 0;   // 一帧中所有rec的后处理总时间

    // 初始化输出结果
    out_result->count = 0;
    if (det_results.count == 0) {           // 未检测到文本
        total_end = high_resolution_clock::now();
        auto total_ms = duration_cast<milliseconds>(total_end - total_start).count();
        printf("Total inference time: %lld ms\n", total_ms);
        return 0;
    }

    // 转换检测框格式
    std::vector<std::array<int, 8>> boxes_result;
    for (int i = 0; i < det_results.count; i++) {
        std::array<int, 8> new_box;
        new_box[0] = det_results.box[i].left_top.x;
        new_box[1] = det_results.box[i].left_top.y;
        new_box[2] = det_results.box[i].right_top.x;
        new_box[3] = det_results.box[i].right_top.y;
        new_box[4] = det_results.box[i].right_bottom.x;
        new_box[5] = det_results.box[i].right_bottom.y;
        new_box[6] = det_results.box[i].left_bottom.x;
        new_box[7] = det_results.box[i].left_bottom.y;
        boxes_result.emplace_back(new_box);
    }

    // 排序文本框
    SortBoxes(&boxes_result);

    // 文本识别
    for (int i = 0; i < boxes_result.size(); i++) {
        // 裁剪图像
        cv::Mat in_image = cv::Mat(src_img->height, src_img->width, CV_8UC3, (uint8_t*)src_img->virt_addr);
        cv::Mat crop_image = GetRotateCropImage(in_image, boxes_result[i]);
        auto crop_img_ptr = std::make_shared<cv::Mat>(crop_image);

        // 加入线程池中
        m_rec_pool->add_inference_task(crop_img_ptr,boxes_result[i],i);

    }

    // 等待异步任务完成
    m_rec_pool->wait_all_tasks();
    // 获取识别结果
    auto rec_results = m_rec_pool->get_results();

    for(int i=0;i < rec_results.size();++i){
        auto& result_with_box = rec_results[i];
        auto& index = result_with_box->index;
        auto& text_result = result_with_box->rec_result;
        auto& box_array = result_with_box->box;
        ppocr_text_recog_result_t& target_result = out_result->text_result[index];
        // 填充文本框坐标
        target_result.box.left_top.x = box_array[0];
        target_result.box.left_top.y = box_array[1];
        target_result.box.right_top.x = box_array[2];
        target_result.box.right_top.y = box_array[3];
        target_result.box.left_bottom.x = box_array[6];
        target_result.box.left_bottom.y = box_array[7];
        target_result.box.right_bottom.x = box_array[4];
        target_result.box.right_bottom.y = box_array[5];
    
        // 填充识别文本结果
        target_result.text = text_result;
        out_result->count++;
    }

    
        
    // 计算总耗时
    total_end = high_resolution_clock::now();
    auto total_ms = duration_cast<milliseconds>(total_end - total_start).count();
    //printf("Total inference time: %lld ms\n", total_ms);

    // printf("Recognition (per frame average):\n");
    // printf("  Preprocess:  %.1f ms\n", rec_pre_total / (float)det_results.count);
    // printf("  Inference:   %.1f ms\n", rec_infer_total / (float)det_results.count);
    // printf("  Postprocess: %.1f ms\n", rec_post_total / (float)det_results.count);

    // 保存当前帧的统计数据到缓冲区
    FrameTimeStats current_frame_stats = {
        .det_pre = det_pre,
        .det_infer = det_infer,
        .det_post = det_post,
        .rec_pre_total = rec_pre_total,
        .rec_infer_total = rec_infer_total,
        .rec_post_total = rec_post_total,
        .total = total_ms
    };
    g_frame_stats_buffer.push_back(current_frame_stats);
    g_frame_count++;

    // 每10帧计算一次平均值
    if (g_frame_count >= per_frame) {
        calculate_frame_average();
    }
    return ret;
}


void OcrDetector::release(){
    int ret = release_ppocr_model(&rknn_app_ctx.det_context);
    if(ret != 0){
        LOG_WARN("release_ppocr_model det_context failed!");
    }

    // ret = release_ppocr_model(&rknn_app_ctx.rec_context);
    // if(ret != 0){
    //     LOG_WARN("release_ppocr_model rec_context failed!");
    // }

    // if (m_src_image.virt_addr != NULL) {
    //     free(m_src_image.virt_addr);
    // }

    m_is_initialized = false;
}
