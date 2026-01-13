#pragma once

#include "opencv2/opencv.hpp"
#include "queue"
#include "thread_pool.h"
#include "ppocr_system.h"

struct RecResult {
    int index;
    std::array<int, 8> box;          // 文本框坐标
    ppocr_rec_result rec_result;     // 识别结果（文本+分数）
};
class OcrRecModel;
class RknnPool{

public:
    RknnPool(const std::string& model_path,const int& thread_num);
    ~RknnPool();

    bool init();
    void release();
    void add_inference_task(std::shared_ptr<cv::Mat> src_img,const std::array<int, 8>& box,const int& index);
    
    std::vector<std::shared_ptr<RecResult>> get_results();
    int get_model_id();
    int get_task_size();
    void add_task_count();
    void finish_task();
    void wait_all_tasks();

private:
    int m_thread_num;
    std::string m_model_path;
    uint32_t m_id;
    std::unique_ptr<ThreadPool> m_pool;
    std::queue<std::shared_ptr<RecResult>> m_results;
    std::vector<std::shared_ptr<OcrRecModel>> m_models;
    std::mutex m_id_mutex;
    std::mutex m_results_mutex;

    int m_task_total = 0;       
    int m_task_completed = 0;  
    std::mutex m_task_mutex;
    std::condition_variable m_task_cv;

};