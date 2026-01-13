#include "rknn_pool.h"
#include "ocr_rec_model.h"
#include "image_utils.h"
#include "logger.h"

RknnPool::RknnPool(const std::string& model_path,const int& thread_num):
    m_model_path(model_path),
    m_thread_num(thread_num),
    m_id(0)
{
    init();
}

RknnPool::~RknnPool(){
    release();
}

bool RknnPool::init(){
    try
    {
        // configure threadpool
        m_pool = std::make_unique<ThreadPool>(m_thread_num);

        // load a model for each thread
        for(int i=0;i < m_thread_num;++i){
            m_models.push_back(std::make_shared<OcrRecModel>(m_model_path));
        }

    }
    catch (const std::bad_alloc &e) {
        LOG_ERROR("Out of memory: {%c}", e.what());
        return false;
    }
    
    // initialize model
    for(int i=0;i < m_thread_num;++i){
        auto ret = m_models[i]->init(m_models[0]->get_rknn_context(),i!=0);
        if(!ret){
            LOG_ERROR("models{%d} init failed",i);
            return false;
        }
    }
    return true;

}
void RknnPool::release(){
    
}

void RknnPool::add_inference_task(std::shared_ptr<cv::Mat> crop_img, const std::array<int, 8>& box,const int& index){
    add_task_count();

    m_pool->enqueue([this,box,index](std::shared_ptr<cv::Mat> img){

        // 准备识别输入的图像
        image_buffer_t text_img;
        memset(&text_img,0,sizeof(image_buffer_t));
        text_img.width = img->cols;
        text_img.height = img->rows;
        text_img.format = IMAGE_FORMAT_RGB888;
        text_img.size = get_image_size(&text_img);
        text_img.virt_addr = (unsigned char*)malloc(text_img.size);
        if (!text_img.virt_addr) {
            LOG_ERROR("Failed to malloc for text_img");
            return;
        }
        memcpy((void*)text_img.virt_addr,img->data,text_img.size);

        auto model_id = get_model_id();
        ppocr_rec_result text_result;
        text_result.score = 1.0;
        long long rec_pre, rec_infer, rec_post;
        int ret = m_models[model_id]->inference(
            &text_img,
            &text_result,
            &rec_pre,
            &rec_infer,
            &rec_post
        );

        if (text_img.virt_addr != NULL) {
            free(text_img.virt_addr);
        }

        if (ret == 0 && text_result.score >= TEXT_SCORE) {
            auto result = std::make_shared<RecResult>();
            result->index = index;
            result->box = box;
            result->rec_result = text_result;

            std::lock_guard<std::mutex> lock(m_results_mutex);
            m_results.push(std::move(result));
        }
        finish_task();
    },std::move(crop_img));
    
}
std::vector<std::shared_ptr<RecResult>> RknnPool::get_results(){
    std::lock_guard<std::mutex> lock(m_results_mutex);
    std::vector<std::shared_ptr<RecResult>> results;
    while (!m_results.empty()) {
        results.push_back(std::move(m_results.front()));
        m_results.pop();
    }
    return std::move(results);
}
int RknnPool::get_task_size(){
    return m_pool->tasks_size();
}

int RknnPool::get_model_id(){
    std::lock_guard<std::mutex> lock(m_id_mutex);
    int model_id = m_id;
    m_id++;
    if(m_id == m_thread_num){
        m_id = 0;
    }

    return model_id;
}

void RknnPool::add_task_count()
{
    std::lock_guard<std::mutex> lock(m_task_mutex);
    m_task_total++;
}

void RknnPool::finish_task()
{
    std::lock_guard<std::mutex> lock(m_task_mutex);
    m_task_completed++;
    // 所有任务完成时，通知条件变量
    if (m_task_completed >= m_task_total)
    {
        m_task_cv.notify_all();
    }
}

void RknnPool::wait_all_tasks()
{
    std::unique_lock<std::mutex> lock(m_task_mutex);
    m_task_cv.wait(lock, [this]()
                   { return m_task_completed >= m_task_total || m_task_total == 0; });
    // 重置计数
    m_task_total = 0;
    m_task_completed = 0;
}
