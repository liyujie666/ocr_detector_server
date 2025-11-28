#include "ocr_detector.h"
#include "logger.h"
#include "numpy/arrayobject.h"
OcrDetector::OcrDetector(const std::string& script_path,const std::string& model_path):
    m_script_path(script_path),
    m_model_path(model_path),
    m_is_initialized(false),
    m_ocr_model(nullptr),
    m_init_ocr_func(nullptr),
    m_run_ocr_func(nullptr)
{
    
}
OcrDetector::~OcrDetector(){
    Py_XDECREF(m_init_ocr_func);
    Py_XDECREF(m_run_ocr_func);
    Py_XDECREF(m_ocr_model);
    if(Py_IsInitialized()){
        Py_Finalize();
    }
}

bool OcrDetector::init(){
    PyGILState_STATE gstate;
    try
    {
        gstate = PyGILState_Ensure();
        // 初始化numpy
        import_array();
        
        // 添加Python脚本路径到sys.path
        PyObject* sys_module = PyImport_ImportModule("sys");
        PyObject* sys_path = PyObject_GetAttrString(sys_module,"path");
        PyList_Append(sys_path, PyUnicode_FromString("/usr/lib/python3/dist-packages"));
        PyList_Append(sys_path,PyUnicode_FromString(m_script_path.c_str()));
        Py_DECREF(sys_path);
        Py_DECREF(sys_module);

        // 导入OCR脚本模块
        m_ocr_model = PyImport_ImportModule("rknn_ocr_infer");
        if(!m_ocr_model){
            PyErr_Print();
            PyGILState_Release(gstate); 
            LOG_ERROR("导入rknn_ocr_infer.py失败");
            return false;
        }

        // 获取init_ocr函数
        m_init_ocr_func = PyObject_GetAttrString(m_ocr_model,"init_ocr");
        if(!m_init_ocr_func || !PyCallable_Check(m_init_ocr_func)){
            PyErr_Print();
            PyGILState_Release(gstate); 
            LOG_ERROR("获取init_ocr函数失败");
            return false;
        }

        // 调用init_ocr加载模型
        PyObject* args = PyTuple_New(1);
        PyTuple_SetItem(args,0,PyUnicode_FromString(m_model_path.c_str()));
        PyObject* ret = PyObject_CallObject(m_init_ocr_func,args);
        Py_DECREF(args);

        if(!ret || ret == Py_False){
            PyErr_Print();
            PyGILState_Release(gstate); 
            LOG_ERROR("RKNN模型加载失败");
            return false;
        }
        Py_DECREF(ret);

        // 获取run_ocr函数
        m_run_ocr_func = PyObject_GetAttrString(m_ocr_model,"run_ocr");
        if(!m_run_ocr_func || !PyCallable_Check(m_run_ocr_func)){
            PyErr_Print();
            PyGILState_Release(gstate); 
            LOG_ERROR("获取run_ocr函数失败");
            return false;
        }

        m_is_initialized = true;

        PyGILState_Release(gstate); 
        return true;
    }
    catch(const std::exception& e)
    {
        if (PyGILState_Check()) {
            PyGILState_Release(gstate);
        } 
        std::cerr << "初始化失败：" << e.what() << std::endl;
        PyErr_Print(); // 打印Python侧错误信息
        return false;
    }
    
    
}

std::vector<DetectionObject> OcrDetector::detect(const cv::Mat& bgr_mat,uint32_t& infer_time){
    PyGILState_STATE gstate = PyGILState_Ensure();
    std::vector<DetectionObject> results;
    std::vector<float> pointsVec4;
    if(!m_is_initialized){
        throw std::runtime_error("OCR未初始化，请先调用init()");
    }

    if (bgr_mat.empty() || bgr_mat.type() != CV_8UC3) {
        throw std::runtime_error("输入图像必须是BGR格式的CV_8UC3类型");
    }
    
    try {

        // cv::Mat转换为numpy数组
        // 维度：[高度, 宽度, 通道数]，数据类型：uint8
        npy_intp dims[3] = {bgr_mat.rows, bgr_mat.cols, bgr_mat.channels()};
        PyObject* numpy_array = PyArray_SimpleNewFromData(
            3,                 
            dims,               
            NPY_UINT8,         
            bgr_mat.data           
        );

        if (!numpy_array) {
            throw std::runtime_error("cv::Mat转numpy数组失败");
        }

        // 构造run_ocr函数参数
        PyObject* args = PyTuple_New(1);
        PyTuple_SetItem(args, 0, numpy_array);  

        auto start = std::chrono::high_resolution_clock::now();
        // 调用run_ocr函数
        PyObject* ret = PyObject_CallObject(m_run_ocr_func, args);
        auto end = std::chrono::high_resolution_clock::now();
        Py_DECREF(args);  
        infer_time = std::chrono::duration_cast<std::chrono::milliseconds>(end - start).count();
        LOG_INFO("run_ocr模型推理耗时：%.2f ms", infer_time / 1.0);
        if (!ret) {
            throw std::runtime_error("调用run_ocr失败");
        }

        // 解析返回结果
        if (PyList_Check(ret)) {
            int count = PyList_Size(ret);
            LOG_INFO("本次OCR检测到 %d 个结果", count); 
            for (int i = 0; i < count; ++i) {
                PyObject* item = PyList_GetItem(ret, i);
                if (PyDict_Check(item)) {
                    DetectionObject res;
                    // 提取文本
                    PyObject* text_obj = PyDict_GetItemString(item, "text");
                    if (text_obj) {
                        res.text = PyUnicode_AsUTF8(text_obj);
                    }
                    // 提取检测框
                    pointsVec4.clear();
                    PyObject* box_obj = PyDict_GetItemString(item, "box");
                    if (box_obj && PyList_Check(box_obj)) {
                        for (int j = 0; j < PyList_Size(box_obj); ++j) {
                            PyObject* num_obj = PyList_GetItem(box_obj, j);
                            pointsVec4.push_back(PyFloat_AsDouble(num_obj));
                        }
                    }

                    res.x1 = pointsVec4[0];
                    res.y1 = pointsVec4[1];
                    res.x2 = pointsVec4[2];
                    res.y2 = pointsVec4[3];

                    results.push_back(res);
                    // LOG_INFO(
                    //     "结果[%d]：文本='%s' | 坐标(x1,y1,x2,y2)=(%.2f, %.2f, %.2f, %.2f)",
                    //     i, res.text.c_str(), res.x1, res.y1, res.x2, res.y2
                    // );
                }
            }
        }
        Py_DECREF(ret);

    } catch (const std::exception& e) {
        std::cerr << "识别失败：" << e.what() << std::endl;
        PyGILState_Release(gstate); 
        PyErr_Print();
    }
    PyGILState_Release(gstate); 
    return results;

}