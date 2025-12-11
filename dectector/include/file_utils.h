#ifndef _RKNN_MODEL_ZOO_FILE_UTILS_H_
#define _RKNN_MODEL_ZOO_FILE_UTILS_H_

#include <cstdio>
#include <cstdlib>
#include <string>

/**
 * @brief 从文件读取数据
 * @param path 文件路径
 * @param out_data 输出数据（需手动释放内存）
 * @return 成功返回数据大小，失败返回 -1
 */
int read_data_from_file(const std::string& path, char** out_data);

/**
 * @brief 将数据写入文件
 * @param path 文件路径
 * @param data 待写入数据
 * @param size 数据大小
 * @return 成功返回 0，失败返回 -1
 */
int write_data_to_file(const std::string& path, const char* data, unsigned int size);

/**
 * @brief 从文本文件读取所有行
 * @param path 文件路径
 * @param line_count 输出行数
 * @return 字符串数组（需调用 free_lines 释放）
 */
char** read_lines_from_file(const std::string& path, int* line_count);

/**
 * @brief 释放 read_lines_from_file 分配的内存
 * @param lines 字符串数组
 * @param line_count 行数
 */
void free_lines(char** lines, int line_count);

#endif // _RKNN_MODEL_ZOO_FILE_UTILS_H_