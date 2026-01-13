#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <vector>
#include <mutex>
#include <numeric>
#include "ppocr_system.h"
#include "common.h"
#include "file_utils.h"
#include "image_utils.h"


// // 单帧时间统计结构体
// typedef struct {
//     // 检测模型(det)
//     long long det_pre;    
//     long long det_infer;  
//     long long det_post;   

//     // 识别模型(rec)（一累计总和）
//     long long rec_pre_total;  
//     long long rec_infer_total; 
//     long long rec_post_total;  

//     // 单帧总时间(ms)
//     long long total;
// } FrameTimeStats;

// static std::vector<FrameTimeStats> g_frame_stats_buffer;    // 全局缓冲区（存储最近10帧的统计数据）
// static int g_frame_count = 0;                   // 当前已统计的帧数
// const int per_frame = 30;
const int RK3588 = 3;
const int RK3576 = 2;

// Set the core of the model that needs to be bound
int get_core_num() {
  static int core_num = 0;
  static std::mutex mtx;
  std::lock_guard<std::mutex> lock(mtx);
  int temp = core_num % RK3576;
  core_num++;
  return temp;
}

bool CompareBox(const std::array<int, 8>& result1, const std::array<int, 8>& result2)
{
    if (result1[1] < result2[1]) 
    {
        return true;
    } else if (result1[1] == result2[1]) 
    {
        return result1[0] < result2[0];
    } else 
    {
        return false;
    }
}

void SortBoxes(std::vector<std::array<int, 8>>* boxes)
{
    std::sort(boxes->begin(), boxes->end(), CompareBox);

    if (boxes->size() == 0)
    {
        return;
    }
    
    for (int i = 0; i < boxes->size() - 1; i++) {
        for (int j = i; j >=0 ; j--){
            if (std::abs((*boxes)[j + 1][1] - (*boxes)[j][1]) < 10 && ((*boxes)[j + 1][0] < (*boxes)[j][0])) 
            {
                std::swap((*boxes)[i], (*boxes)[i + 1]);
            }
        }
    }

}

cv::Mat GetRotateCropImage(const cv::Mat& srcimage, const std::array<int, 8>& box)
{
    cv::Mat image;
    srcimage.copyTo(image);

    std::vector<std::vector<int>> points;

    for (int i = 0; i < 4; ++i) {
        std::vector<int> tmp;
        tmp.push_back(box[2 * i]);
        tmp.push_back(box[2 * i + 1]);
        points.push_back(tmp);
    }
    int x_collect[4] = {box[0], box[2], box[4], box[6]};
    int y_collect[4] = {box[1], box[3], box[5], box[7]};
    int left = int(*std::min_element(x_collect, x_collect + 4));
    int right = int(*std::max_element(x_collect, x_collect + 4));
    int top = int(*std::min_element(y_collect, y_collect + 4));
    int bottom = int(*std::max_element(y_collect, y_collect + 4));

    cv::Mat img_crop;
    image(cv::Rect(left, top, right - left, bottom - top)).copyTo(img_crop);

    for (int i = 0; i < points.size(); i++) {
        points[i][0] -= left;
        points[i][1] -= top;
    }

    int img_crop_width = int(sqrt(pow(points[0][0] - points[1][0], 2) +
                                    pow(points[0][1] - points[1][1], 2)));
    int img_crop_height = int(sqrt(pow(points[0][0] - points[3][0], 2) +
                                    pow(points[0][1] - points[3][1], 2)));

    cv::Point2f pts_std[4];
    pts_std[0] = cv::Point2f(0., 0.);
    pts_std[1] = cv::Point2f(img_crop_width, 0.);
    pts_std[2] = cv::Point2f(img_crop_width, img_crop_height);
    pts_std[3] = cv::Point2f(0.f, img_crop_height);

    cv::Point2f pointsf[4];
    pointsf[0] = cv::Point2f(points[0][0], points[0][1]);
    pointsf[1] = cv::Point2f(points[1][0], points[1][1]);
    pointsf[2] = cv::Point2f(points[2][0], points[2][1]);
    pointsf[3] = cv::Point2f(points[3][0], points[3][1]);

    cv::Mat M = cv::getPerspectiveTransform(pointsf, pts_std);

    cv::Mat dst_img;
    cv::warpPerspective(img_crop, dst_img, M,
                        cv::Size(img_crop_width, img_crop_height),
                        cv::BORDER_REPLICATE);

    if (float(dst_img.rows) >= float(dst_img.cols) * 1.5) {
        cv::Mat srcCopy = cv::Mat(dst_img.rows, dst_img.cols, dst_img.depth());
        cv::transpose(dst_img, srcCopy);
        cv::flip(srcCopy, srcCopy, 0);
        return srcCopy;
    } else {
        return dst_img;
    }
}

static void dump_tensor_attr(rknn_tensor_attr* attr)
{
    printf("  index=%d, name=%s, n_dims=%d, dims=[%d, %d, %d, %d], n_elems=%d, size=%d, fmt=%s, type=%s, qnt_type=%s, "
            "zp=%d, scale=%f\n",
            attr->index, attr->name, attr->n_dims, attr->dims[0], attr->dims[1], attr->dims[2], attr->dims[3],
            attr->n_elems, attr->size, get_format_string(attr->fmt), get_type_string(attr->type),
            get_qnt_type_string(attr->qnt_type), attr->zp, attr->scale);
}


int init_ppocr_model(const char* model_path, rknn_app_context_t* app_ctx)
{
    int ret;
    int model_len = 0;
    char* model;
    rknn_context ctx = 0;

    // Load RKNN Model
    model_len = read_data_from_file(model_path, &model);
    if (model == NULL) {
        printf("load_model fail!\n");
        return -1;
    }

    ret = rknn_init(&ctx, model, model_len, 0, NULL);
    free(model);
    if (ret < 0) {
        printf("rknn_init fail! ret=%d\n", ret);
        return -1;
    }

    // Get Model Input Output Number
    rknn_input_output_num io_num;
    ret = rknn_query(ctx, RKNN_QUERY_IN_OUT_NUM, &io_num, sizeof(io_num));
    if (ret != RKNN_SUCC) {
        printf("rknn_query fail! ret=%d\n", ret);
        return -1;
    }
    printf("model input num: %d, output num: %d\n", io_num.n_input, io_num.n_output);

    // Get Model Input Info
    printf("input tensors:\n");
    rknn_tensor_attr input_attrs[io_num.n_input];
    memset(input_attrs, 0, sizeof(input_attrs));
    for (int i = 0; i < io_num.n_input; i++) {
        input_attrs[i].index = i;
        ret = rknn_query(ctx, RKNN_QUERY_INPUT_ATTR, &(input_attrs[i]), sizeof(rknn_tensor_attr));
        if (ret != RKNN_SUCC) {
            printf("rknn_query fail! ret=%d\n", ret);
            return -1;
        }
        dump_tensor_attr(&(input_attrs[i]));
    }


    // Get Model Output Info
    printf("output tensors:\n");
    rknn_tensor_attr output_attrs[io_num.n_output];
    memset(output_attrs, 0, sizeof(output_attrs));
    for (int i = 0; i < io_num.n_output; i++) {
        output_attrs[i].index = i;
        ret = rknn_query(ctx, RKNN_QUERY_OUTPUT_ATTR, &(output_attrs[i]), sizeof(rknn_tensor_attr));
        if (ret != RKNN_SUCC) {
            printf("rknn_query fail! ret=%d\n", ret);
            return -1;
        }
        dump_tensor_attr(&(output_attrs[i]));
    }

    // Set to context
    app_ctx->rknn_ctx = ctx;
    app_ctx->io_num = io_num;
    app_ctx->input_attrs = (rknn_tensor_attr*)malloc(io_num.n_input * sizeof(rknn_tensor_attr));
    memcpy(app_ctx->input_attrs, input_attrs, io_num.n_input * sizeof(rknn_tensor_attr));
    app_ctx->output_attrs = (rknn_tensor_attr*)malloc(io_num.n_output * sizeof(rknn_tensor_attr));
    memcpy(app_ctx->output_attrs, output_attrs, io_num.n_output * sizeof(rknn_tensor_attr));

    if (input_attrs[0].fmt == RKNN_TENSOR_NCHW) {
        printf("model is NCHW input fmt\n");
        app_ctx->model_channel = input_attrs[0].dims[1];
        app_ctx->model_height  = input_attrs[0].dims[2];
        app_ctx->model_width   = input_attrs[0].dims[3];
    } else {
        printf("model is NHWC input fmt\n");
        app_ctx->model_height  = input_attrs[0].dims[1];
        app_ctx->model_width   = input_attrs[0].dims[2];
        app_ctx->model_channel = input_attrs[0].dims[3];
    }
    printf("model input height=%d, width=%d, channel=%d\n",
        app_ctx->model_height, app_ctx->model_width, app_ctx->model_channel);

    return 0;
}

int init_ppocr_model(const char* model_path, rknn_app_context_t* app_ctx,rknn_context* ctx_in, bool copy_weight)
{
    int ret;
    int model_len = 0;
    char* model;
    rknn_context ctx = 0;

    // Load RKNN Model
    model_len = read_data_from_file(model_path, &model);
    if (model == NULL) {
        printf("load_model fail!\n");
        return -1;
    }

    // check copy context
    if(copy_weight){
        ret = rknn_dup_context(ctx_in,&ctx);
        if (ret != RKNN_SUCC) {
            printf("rknn_dup_context failed! error code = {%d}", ret);
            return -1;
        }
    }else{
        ret = rknn_init(&ctx,model,model_len,0,nullptr);
        if (ret != RKNN_SUCC) {
            printf("rknn_init failed! error code = {%d}", ret);
            return -1;
        }
    }
    free(model);
    // set core mask
    rknn_core_mask core_mask;
    switch (get_core_num()) {
        case 0:
        core_mask = RKNN_NPU_CORE_0;
        break;
        case 1:
        core_mask = RKNN_NPU_CORE_1;
        break;
        case 2:
        core_mask = RKNN_NPU_CORE_2;
        break;
    } 

    ret = rknn_set_core_mask(ctx,core_mask);
    if (ret < 0) {
        printf("rknn_set_core_mask failed! error code = {%d}", ret);
        return -1;
    }

    // Get Model Input Output Number
    rknn_input_output_num io_num;
    ret = rknn_query(ctx, RKNN_QUERY_IN_OUT_NUM, &io_num, sizeof(io_num));
    if (ret != RKNN_SUCC) {
        printf("rknn_query fail! ret=%d\n", ret);
        return -1;
    }
    printf("model input num: %d, output num: %d\n", io_num.n_input, io_num.n_output);

    // Get Model Input Info
    printf("input tensors:\n");
    rknn_tensor_attr input_attrs[io_num.n_input];
    memset(input_attrs, 0, sizeof(input_attrs));
    for (int i = 0; i < io_num.n_input; i++) {
        input_attrs[i].index = i;
        ret = rknn_query(ctx, RKNN_QUERY_INPUT_ATTR, &(input_attrs[i]), sizeof(rknn_tensor_attr));
        if (ret != RKNN_SUCC) {
            printf("rknn_query fail! ret=%d\n", ret);
            return -1;
        }
        dump_tensor_attr(&(input_attrs[i]));
    }


    // Get Model Output Info
    printf("output tensors:\n");
    rknn_tensor_attr output_attrs[io_num.n_output];
    memset(output_attrs, 0, sizeof(output_attrs));
    for (int i = 0; i < io_num.n_output; i++) {
        output_attrs[i].index = i;
        ret = rknn_query(ctx, RKNN_QUERY_OUTPUT_ATTR, &(output_attrs[i]), sizeof(rknn_tensor_attr));
        if (ret != RKNN_SUCC) {
            printf("rknn_query fail! ret=%d\n", ret);
            return -1;
        }
        dump_tensor_attr(&(output_attrs[i]));
    }

    // Set to context
    app_ctx->rknn_ctx = ctx;
    app_ctx->io_num = io_num;
    app_ctx->input_attrs = (rknn_tensor_attr*)malloc(io_num.n_input * sizeof(rknn_tensor_attr));
    memcpy(app_ctx->input_attrs, input_attrs, io_num.n_input * sizeof(rknn_tensor_attr));
    app_ctx->output_attrs = (rknn_tensor_attr*)malloc(io_num.n_output * sizeof(rknn_tensor_attr));
    memcpy(app_ctx->output_attrs, output_attrs, io_num.n_output * sizeof(rknn_tensor_attr));

    if (input_attrs[0].fmt == RKNN_TENSOR_NCHW) {
        printf("model is NCHW input fmt\n");
        app_ctx->model_channel = input_attrs[0].dims[1];
        app_ctx->model_height  = input_attrs[0].dims[2];
        app_ctx->model_width   = input_attrs[0].dims[3];
    } else {
        printf("model is NHWC input fmt\n");
        app_ctx->model_height  = input_attrs[0].dims[1];
        app_ctx->model_width   = input_attrs[0].dims[2];
        app_ctx->model_channel = input_attrs[0].dims[3];
    }
    printf("model input height=%d, width=%d, channel=%d\n",
        app_ctx->model_height, app_ctx->model_width, app_ctx->model_channel);

    return 0;
}

int release_ppocr_model(rknn_app_context_t* app_ctx)
{
    if (app_ctx->input_attrs != NULL) {
        free(app_ctx->input_attrs);
        app_ctx->input_attrs = NULL;
    }
    if (app_ctx->output_attrs != NULL) {
        free(app_ctx->output_attrs);
        app_ctx->output_attrs = NULL;
    }
    if (app_ctx->rknn_ctx != 0) {
        rknn_destroy(app_ctx->rknn_ctx);
        app_ctx->rknn_ctx = 0;
    }
    return 0;
}


#include <chrono>
#include <iostream>
using namespace std::chrono;

// 文本检测函数：统计预处理、推理、后处理耗时
int inference_ppocr_det_model(rknn_app_context_t* app_ctx, image_buffer_t* src_img, 
                             ppocr_det_postprocess_params* params, ppocr_det_result* out_result,
                             long long* det_pre_ms,  // 输出：det预处理时间
                             long long* det_infer_ms,  // 输出：det推理时间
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
    img.width = app_ctx->model_width;
    img.height = app_ctx->model_height;
    img.format = IMAGE_FORMAT_RGB888;
    img.size = get_image_size(&img);
    img.virt_addr = (unsigned char*)malloc(img.size);
    if (img.virt_addr == NULL) {
        printf("malloc buffer size:%d fail!\n", img.size);
        return -1;
    }

    ret = convert_image(src_img, &img, NULL, NULL, 0);
    if (ret < 0) {
        printf("convert_image fail! ret=%d\n", ret);
        return -1;
    }

    // 设置输入数据
    inputs[0].index = 0;
    inputs[0].type  = RKNN_TENSOR_UINT8;
    inputs[0].fmt   = RKNN_TENSOR_NHWC;
    inputs[0].size  = app_ctx->model_width * app_ctx->model_height * app_ctx->model_channel;
    inputs[0].buf   = img.virt_addr;

    float scale_w = (float)src_img->width / (float)img.width;
    float scale_h = (float)src_img->height / (float)img.height;

    ret = rknn_inputs_set(app_ctx->rknn_ctx, 1, inputs);
    if (ret < 0) {
        printf("rknn_input_set fail! ret=%d\n", ret);
        return -1;
    }
    preprocess_end = high_resolution_clock::now();
    *det_pre_ms = duration_cast<milliseconds>(preprocess_end - preprocess_start).count();
    printf("Detect preprocess time: %lld ms\n", *det_pre_ms);

    // 推理阶段
    infer_start = high_resolution_clock::now();
    ret = rknn_run(app_ctx->rknn_ctx, nullptr);
    infer_end = high_resolution_clock::now();
    *det_infer_ms = duration_cast<milliseconds>(infer_end - infer_start).count();
    //printf("Detect inference time: %lld ms\n", *det_infer_ms);
    if (ret < 0) {
        printf("rknn_run fail! ret=%d\n", ret);
        return -1;
    }

    // 后处理阶段
    postprocess_start = high_resolution_clock::now();
    outputs[0].want_float = 1;
    ret = rknn_outputs_get(app_ctx->rknn_ctx, 1, outputs, NULL);
    if (ret < 0) {
        printf("rknn_outputs_get fail! ret=%d\n", ret);
        goto out;
    }

    ret = dbnet_postprocess((float*)outputs[0].buf, app_ctx->model_width, app_ctx->model_height, 
                                            params->threshold, params->box_threshold, params->use_dilate, params->db_score_mode, 
                                            params->db_unclip_ratio, params->db_box_type,
                                            scale_w, scale_h, out_result);
    
    rknn_outputs_release(app_ctx->rknn_ctx, 1, outputs);
    postprocess_end = high_resolution_clock::now();
    *det_post_ms = duration_cast<milliseconds>(postprocess_end - postprocess_start).count();
    //printf("Detect postprocess time: %lld ms\n", *det_post_ms);

out:
    if (img.virt_addr != NULL) {
        free(img.virt_addr);
    }

    return ret;
}

// 文本识别函数：统计预处理、推理、后处理耗时
int inference_ppocr_rec_model(rknn_app_context_t* app_ctx, image_buffer_t* src_img, 
                             ppocr_rec_result* out_result,
                             long long* rec_pre_ms,     // 输出：当前rec预处理时间
                             long long* rec_infer_ms,  // 输出：当前rec推理时间
                             long long* rec_post_ms)   // 输出：当前rec后处理时间
{
    int ret;
    rknn_input inputs[1];
    rknn_output outputs[1];
    int allow_slight_change = 1;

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
    float ratio = src_img->width / float(src_img->height);
    int resized_w;
    int imgW = app_ctx->model_width, imgH = app_ctx->model_height;
    if (std::ceil(imgH*ratio) > imgW) {
        resized_w = imgW;
    }
    else {
        resized_w = std::ceil(imgH*ratio);
    }

    cv::Mat img_M = cv::Mat(src_img->height, src_img->width, CV_8UC3,(uint8_t*)src_img->virt_addr);
    cv::resize(img_M, img_M, cv::Size(resized_w, imgH));
    img_M.convertTo(img_M, CV_32FC3);
    img_M = (img_M - 127.5)/127.5;
    if (resized_w < imgW) {
        copyMakeBorder(img_M, img_M, 0, 0, 0, imgW- resized_w, cv::BORDER_CONSTANT, 0);
    }

    // 设置输入数据
    inputs[0].index = 0;
    inputs[0].type  = RKNN_TENSOR_FLOAT32;
    inputs[0].fmt   = RKNN_TENSOR_NHWC;
    inputs[0].size  = app_ctx->model_width * app_ctx->model_height * app_ctx->model_channel * sizeof(float);
    inputs[0].buf = malloc(inputs[0].size);
    memcpy(inputs[0].buf, img_M.data, inputs[0].size);

    ret = rknn_inputs_set(app_ctx->rknn_ctx, 1, inputs);
    if (ret < 0) {
        printf("rknn_input_set fail! ret=%d\n", ret);
        return -1;
    }
    preprocess_end = high_resolution_clock::now();
    *rec_pre_ms = duration_cast<milliseconds>(preprocess_end - preprocess_start).count();
    //printf("Recog preprocess time: %lld ms\n", *rec_pre_ms);

    // 推理阶段
    infer_start = high_resolution_clock::now();
    ret = rknn_run(app_ctx->rknn_ctx, nullptr);
    infer_end = high_resolution_clock::now();
    *rec_infer_ms = duration_cast<milliseconds>(infer_end - infer_start).count();
    //printf("Recog inference time: %lld ms\n", *rec_infer_ms);
    if (ret < 0) {
        printf("rknn_run fail! ret=%d\n", ret);
        return -1;
    }

    // 后处理阶段
    postprocess_start = high_resolution_clock::now();
    int out_len_seq = app_ctx->model_width / 8;
    outputs[0].want_float = 1;
    ret = rknn_outputs_get(app_ctx->rknn_ctx, 1, outputs, NULL);
    if (ret < 0) {
        printf("rknn_outputs_get fail! ret=%d\n", ret);
        goto out;
    }

    ret = rec_postprocess((float*)outputs[0].buf, MODEL_OUT_CHANNEL, out_len_seq, out_result);
    
    rknn_outputs_release(app_ctx->rknn_ctx, 1, outputs);
    postprocess_end = high_resolution_clock::now();
    *rec_post_ms = duration_cast<milliseconds>(postprocess_end - postprocess_start).count();
    //printf("Recog postprocess time: %lld ms\n", *rec_post_ms);

out:
    if (inputs[0].buf != NULL) {
        free(inputs[0].buf);
    }

    return ret;
}

// void calculate_frame_average() {
//     if (g_frame_stats_buffer.size() != per_frame) {
//         return; // 确保缓冲区有10帧数据
//     }

//     // 累加10帧的各阶段时间
//     long long det_pre_sum = 0, det_infer_sum = 0, det_post_sum = 0;
//     long long rec_pre_sum = 0, rec_infer_sum = 0, rec_post_sum = 0;
//     long long total_sum = 0;

//     for (const auto& frame_stats : g_frame_stats_buffer) {
//         det_pre_sum += frame_stats.det_pre;
//         det_infer_sum += frame_stats.det_infer;
//         det_post_sum += frame_stats.det_post;

//         rec_pre_sum += frame_stats.rec_pre_total;
//         rec_infer_sum += frame_stats.rec_infer_total;
//         rec_post_sum += frame_stats.rec_post_total;

//         total_sum += frame_stats.total;
//     }

//     // 计算平均值
//     printf("\n====== 30 Frames Average Time ======\n");
//     printf("Detection:\n");
//     printf("  Preprocess:  %.1f ms\n", det_pre_sum / (float)per_frame);
//     printf("  Inference:   %.1f ms\n", det_infer_sum / (float)per_frame);
//     printf("  Postprocess: %.1f ms\n", det_post_sum / (float)per_frame);

//     printf("Recognition (per frame total):\n");
//     printf("  Preprocess:  %.1f ms\n", rec_pre_sum / (float)per_frame);
//     printf("  Inference:   %.1f ms\n", rec_infer_sum / (float)per_frame);
//     printf("  Postprocess: %.1f ms\n", rec_post_sum / (float)per_frame);

//     printf("Total (per frame): %.1f ms\n", total_sum / (float)per_frame);
//     printf("====================================\n\n");

//     // 清空缓冲区，准备下一轮统计
//     g_frame_stats_buffer.clear();
//     g_frame_count = 0;
// }

// 系统函数：仅统计总耗时
int inference_ppocr_system_model(ppocr_system_app_context* sys_app_ctx, image_buffer_t* src_img, ppocr_det_postprocess_params* params, ppocr_text_recog_array_result_t* out_result)
{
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
    if (ret != 0) {
        printf("inference_ppocr_det_model fail! ret=%d\n", ret);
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
        
        // 准备识别输入图像
        image_buffer_t text_img;
        memset(&text_img, 0, sizeof(image_buffer_t));
        text_img.width = crop_image.cols;
        text_img.height = crop_image.rows;
        text_img.format = IMAGE_FORMAT_RGB888;
        text_img.size = get_image_size(&text_img);
        text_img.virt_addr = (unsigned char*)malloc(text_img.size);
        if (text_img.virt_addr == NULL) {
            printf("malloc buffer size:%d fail!\n", text_img.size);
            return -1;
        }
        memcpy((void *)text_img.virt_addr, crop_image.data, text_img.size);
        
        // 单框识别
        ppocr_rec_result text_result;
        text_result.score = 1.0;
        long long rec_pre, rec_infer, rec_post;
        ret = inference_ppocr_rec_model(&sys_app_ctx->rec_context, &text_img, &text_result,
                                           &rec_pre, &rec_infer, &rec_post);

        rec_pre_total += rec_pre;
        rec_infer_total += rec_infer;
        rec_post_total += rec_post;
        // 释放资源
        if (text_img.virt_addr != NULL) {
            free(text_img.virt_addr);
        }

        if (ret != 0) {
            printf("inference_ppocr_rec_model fail! ret=%d\n", ret);
            return -1;
        }

        if (text_result.score < TEXT_SCORE) {
            continue;
        }

        // 填充输出结果
        out_result->text_result[out_result->count].box.left_top.x = boxes_result[i][0];
        out_result->text_result[out_result->count].box.left_top.y = boxes_result[i][1];
        out_result->text_result[out_result->count].box.right_top.x = boxes_result[i][2];
        out_result->text_result[out_result->count].box.right_top.y = boxes_result[i][3];
        out_result->text_result[out_result->count].box.right_bottom.x = boxes_result[i][4];
        out_result->text_result[out_result->count].box.right_bottom.y = boxes_result[i][5];
        out_result->text_result[out_result->count].box.left_bottom.x = boxes_result[i][6];
        out_result->text_result[out_result->count].box.left_bottom.y = boxes_result[i][7];
        out_result->text_result[out_result->count].text = text_result;
        out_result->count ++;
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
    // FrameTimeStats current_frame_stats = {
    //     .det_pre = det_pre,
    //     .det_infer = det_infer,
    //     .det_post = det_post,
    //     .rec_pre_total = rec_pre_total,
    //     .rec_infer_total = rec_infer_total,
    //     .rec_post_total = rec_post_total,
    //     .total = total_ms
    // };
    // g_frame_stats_buffer.push_back(current_frame_stats);
    // g_frame_count++;

    // // 每10帧计算一次平均值
    // if (g_frame_count >= per_frame) {
    //     calculate_frame_average();
    // }
    return ret;
}


// #include <chrono>  // 包含chrono头文件
// #include <iostream>
// using namespace std::chrono;

// // 文本检测函数：统计预处理、推理、后处理耗时
// int inference_ppocr_det_model(rknn_app_context_t* app_ctx, image_buffer_t* src_img, ppocr_det_postprocess_params* params, ppocr_det_result* out_result)
// {
//     int ret;
//     image_buffer_t img;
//     rknn_input inputs[1];
//     rknn_output outputs[1];

//     memset(&img, 0, sizeof(image_buffer_t));
//     memset(inputs, 0, sizeof(inputs));
//     memset(outputs, 0, sizeof(outputs));

//     // 时间点定义
//     auto preprocess_start = high_resolution_clock::now();
//     auto preprocess_end = high_resolution_clock::now();
//     auto infer_start = high_resolution_clock::now();
//     auto infer_end = high_resolution_clock::now();
//     auto postprocess_start = high_resolution_clock::now();
//     auto postprocess_end = high_resolution_clock::now();
//     long long postprocess_ms;

//     // 预处理阶段
//     preprocess_start = high_resolution_clock::now();
//     img.width = app_ctx->model_width;
//     img.height = app_ctx->model_height;
//     img.format = IMAGE_FORMAT_RGB888;
//     img.size = get_image_size(&img);
//     img.virt_addr = (unsigned char*)malloc(img.size);
//     if (img.virt_addr == NULL) {
//         printf("malloc buffer size:%d fail!\n", img.size);
//         return -1;
//     }

//     ret = convert_image(src_img, &img, NULL, NULL, 0);
//     if (ret < 0) {
//         printf("convert_image fail! ret=%d\n", ret);
//         return -1;
//     }

//     // 设置输入数据
//     inputs[0].index = 0;
//     inputs[0].type  = RKNN_TENSOR_UINT8;
//     inputs[0].fmt   = RKNN_TENSOR_NHWC;
//     inputs[0].size  = app_ctx->model_width * app_ctx->model_height * app_ctx->model_channel;
//     inputs[0].buf   = img.virt_addr;

//     float scale_w = (float)src_img->width / (float)img.width;
//     float scale_h = (float)src_img->height / (float)img.height;

//     ret = rknn_inputs_set(app_ctx->rknn_ctx, 1, inputs);
//     if (ret < 0) {
//         printf("rknn_input_set fail! ret=%d\n", ret);
//         return -1;
//     }
//     preprocess_end = high_resolution_clock::now();
//     auto preprocess_ms = duration_cast<milliseconds>(preprocess_end - preprocess_start).count();
//     printf("Detect preprocess time: %lld ms\n", preprocess_ms);

//     // 推理阶段
//     infer_start = high_resolution_clock::now();
//     ret = rknn_run(app_ctx->rknn_ctx, nullptr);
//     infer_end = high_resolution_clock::now();
//     auto infer_ms = duration_cast<milliseconds>(infer_end - infer_start).count();
//     printf("Detect inference time: %lld ms\n", infer_ms);
//     if (ret < 0) {
//         printf("rknn_run fail! ret=%d\n", ret);
//         return -1;
//     }

//     // 后处理阶段
//     postprocess_start = high_resolution_clock::now();
//     outputs[0].want_float = 1;
//     ret = rknn_outputs_get(app_ctx->rknn_ctx, 1, outputs, NULL);
//     if (ret < 0) {
//         printf("rknn_outputs_get fail! ret=%d\n", ret);
//         goto out;
//     }

//     ret = dbnet_postprocess((float*)outputs[0].buf, app_ctx->model_width, app_ctx->model_height, 
//                                             params->threshold, params->box_threshold, params->use_dilate, params->db_score_mode, 
//                                             params->db_unclip_ratio, params->db_box_type,
//                                             scale_w, scale_h, out_result);
    
//     rknn_outputs_release(app_ctx->rknn_ctx, 1, outputs);
//     postprocess_end = high_resolution_clock::now();
//     postprocess_ms = duration_cast<milliseconds>(postprocess_end - postprocess_start).count();
//     printf("Detect postprocess time: %lld ms\n", postprocess_ms);

// out:
//     if (img.virt_addr != NULL) {
//         free(img.virt_addr);
//     }

//     return ret;
// }

// // 文本识别函数：统计预处理、推理、后处理耗时
// int inference_ppocr_rec_model(rknn_app_context_t* app_ctx, image_buffer_t* src_img, ppocr_rec_result* out_result)
// {
//     int ret;
//     rknn_input inputs[1];
//     rknn_output outputs[1];
//     int allow_slight_change = 1;

//     memset(inputs, 0, sizeof(inputs));
//     memset(outputs, 0, sizeof(outputs));

//     // 时间点定义
//     auto preprocess_start = high_resolution_clock::now();
//     auto preprocess_end = high_resolution_clock::now();
//     auto infer_start = high_resolution_clock::now();
//     auto infer_end = high_resolution_clock::now();
//     auto postprocess_start = high_resolution_clock::now();
//     auto postprocess_end = high_resolution_clock::now();
//     long long postprocess_ms;

//     // 预处理阶段
//     preprocess_start = high_resolution_clock::now();
//     float ratio = src_img->width / float(src_img->height);
//     int resized_w;
//     int imgW = app_ctx->model_width, imgH = app_ctx->model_height;
//     if (std::ceil(imgH*ratio) > imgW) {
//         resized_w = imgW;
//     }
//     else {
//         resized_w = std::ceil(imgH*ratio);
//     }

//     cv::Mat img_M = cv::Mat(src_img->height, src_img->width, CV_8UC3,(uint8_t*)src_img->virt_addr);
//     cv::resize(img_M, img_M, cv::Size(resized_w, imgH));
//     img_M.convertTo(img_M, CV_32FC3);
//     img_M = (img_M - 127.5)/127.5;
//     if (resized_w < imgW) {
//         copyMakeBorder(img_M, img_M, 0, 0, 0, imgW- resized_w, cv::BORDER_CONSTANT, 0);
//     }

//     // 设置输入数据
//     inputs[0].index = 0;
//     inputs[0].type  = RKNN_TENSOR_FLOAT32;
//     inputs[0].fmt   = RKNN_TENSOR_NHWC;
//     inputs[0].size  = app_ctx->model_width * app_ctx->model_height * app_ctx->model_channel * sizeof(float);
//     inputs[0].buf = malloc(inputs[0].size);
//     memcpy(inputs[0].buf, img_M.data, inputs[0].size);

//     ret = rknn_inputs_set(app_ctx->rknn_ctx, 1, inputs);
//     if (ret < 0) {
//         printf("rknn_input_set fail! ret=%d\n", ret);
//         return -1;
//     }
//     preprocess_end = high_resolution_clock::now();
//     auto preprocess_ms = duration_cast<milliseconds>(preprocess_end - preprocess_start).count();
//     printf("Recog preprocess time: %lld ms\n", preprocess_ms);

//     // 推理阶段
//     infer_start = high_resolution_clock::now();
//     ret = rknn_run(app_ctx->rknn_ctx, nullptr);
//     infer_end = high_resolution_clock::now();
//     auto infer_ms = duration_cast<milliseconds>(infer_end - infer_start).count();
//     printf("Recog inference time: %lld ms\n", infer_ms);
//     if (ret < 0) {
//         printf("rknn_run fail! ret=%d\n", ret);
//         return -1;
//     }

//     // 后处理阶段
//     postprocess_start = high_resolution_clock::now();
//     int out_len_seq = app_ctx->model_width / 8;
//     outputs[0].want_float = 1;
//     ret = rknn_outputs_get(app_ctx->rknn_ctx, 1, outputs, NULL);
//     if (ret < 0) {
//         printf("rknn_outputs_get fail! ret=%d\n", ret);
//         goto out;
//     }

//     ret = rec_postprocess((float*)outputs[0].buf, MODEL_OUT_CHANNEL, out_len_seq, out_result);
    
//     rknn_outputs_release(app_ctx->rknn_ctx, 1, outputs);
//     postprocess_end = high_resolution_clock::now();
//     postprocess_ms = duration_cast<milliseconds>(postprocess_end - postprocess_start).count();
//     printf("Recog postprocess time: %lld ms\n", postprocess_ms);

// out:
//     if (inputs[0].buf != NULL) {
//         free(inputs[0].buf);
//     }

//     return ret;
// }

// // 系统函数：仅统计总耗时
// int inference_ppocr_system_model(ppocr_system_app_context* sys_app_ctx, image_buffer_t* src_img, ppocr_det_postprocess_params* params, ppocr_text_recog_array_result_t* out_result)
// {
//     int ret;
//     // 仅统计总耗时
//     auto total_start = high_resolution_clock::now();
//     auto total_end = high_resolution_clock::now();

//     total_start = high_resolution_clock::now();

//     // 文本检测
//     ppocr_det_result det_results;
//     ret = inference_ppocr_det_model(&sys_app_ctx->det_context, src_img, params, &det_results);
//     if (ret != 0) {
//         printf("inference_ppocr_det_model fail! ret=%d\n", ret);
//         return -1;
//     }

//     // 初始化输出结果
//     out_result->count = 0;
//     if (det_results.count == 0) {           // 未检测到文本
//         total_end = high_resolution_clock::now();
//         auto total_ms = duration_cast<milliseconds>(total_end - total_start).count();
//         printf("Total inference time: %lld ms\n", total_ms);
//         return 0;
//     }

//     // 转换检测框格式
//     std::vector<std::array<int, 8>> boxes_result;
//     for (int i = 0; i < det_results.count; i++) {
//         std::array<int, 8> new_box;
//         new_box[0] = det_results.box[i].left_top.x;
//         new_box[1] = det_results.box[i].left_top.y;
//         new_box[2] = det_results.box[i].right_top.x;
//         new_box[3] = det_results.box[i].right_top.y;
//         new_box[4] = det_results.box[i].right_bottom.x;
//         new_box[5] = det_results.box[i].right_bottom.y;
//         new_box[6] = det_results.box[i].left_bottom.x;
//         new_box[7] = det_results.box[i].left_bottom.y;
//         boxes_result.emplace_back(new_box);
//     }

//     // 排序文本框
//     SortBoxes(&boxes_result);

//     // 文本识别
//     for (int i = 0; i < boxes_result.size(); i++) {
//         // 裁剪图像
//         cv::Mat in_image = cv::Mat(src_img->height, src_img->width, CV_8UC3, (uint8_t*)src_img->virt_addr);
//         cv::Mat crop_image = GetRotateCropImage(in_image, boxes_result[i]);
        
//         // 准备识别输入图像
//         image_buffer_t text_img;
//         memset(&text_img, 0, sizeof(image_buffer_t));
//         text_img.width = crop_image.cols;
//         text_img.height = crop_image.rows;
//         text_img.format = IMAGE_FORMAT_RGB888;
//         text_img.size = get_image_size(&text_img);
//         text_img.virt_addr = (unsigned char*)malloc(text_img.size);
//         if (text_img.virt_addr == NULL) {
//             printf("malloc buffer size:%d fail!\n", text_img.size);
//             return -1;
//         }
//         memcpy((void *)text_img.virt_addr, crop_image.data, text_img.size);
        
//         // 单框识别
//         ppocr_rec_result text_result;
//         text_result.score = 1.0;
//         ret = inference_ppocr_rec_model(&sys_app_ctx->rec_context, &text_img, &text_result);

//         // 释放资源
//         if (text_img.virt_addr != NULL) {
//             free(text_img.virt_addr);
//         }

//         if (ret != 0) {
//             printf("inference_ppocr_rec_model fail! ret=%d\n", ret);
//             return -1;
//         }

//         if (text_result.score < TEXT_SCORE) {
//             continue;
//         }

//         // 填充输出结果
//         out_result->text_result[out_result->count].box.left_top.x = boxes_result[i][0];
//         out_result->text_result[out_result->count].box.left_top.y = boxes_result[i][1];
//         out_result->text_result[out_result->count].box.right_top.x = boxes_result[i][2];
//         out_result->text_result[out_result->count].box.right_top.y = boxes_result[i][3];
//         out_result->text_result[out_result->count].box.right_bottom.x = boxes_result[i][4];
//         out_result->text_result[out_result->count].box.right_bottom.y = boxes_result[i][5];
//         out_result->text_result[out_result->count].box.left_bottom.x = boxes_result[i][6];
//         out_result->text_result[out_result->count].box.left_bottom.y = boxes_result[i][7];
//         out_result->text_result[out_result->count].text = text_result;
//         out_result->count ++;
//     }

//     // 计算总耗时
//     total_end = high_resolution_clock::now();
//     auto total_ms = duration_cast<milliseconds>(total_end - total_start).count();
//     printf("Total inference time: %lld ms\n", total_ms);

//     return ret;
// }