#include "file_utils.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#define MAX_TEXT_LINE_LENGTH 1024

// 加载模型（C++ 适配版）
unsigned char* load_model(const std::string& filename, int* model_size) {
    FILE* fp = std::fopen(filename.c_str(), "rb");
    if (fp == nullptr) {
        std::fprintf(stderr, "fopen %s fail!\n", filename.c_str());
        return nullptr;
    }
    std::fseek(fp, 0, SEEK_END);
    int model_len = std::ftell(fp);
    unsigned char* model = reinterpret_cast<unsigned char*>(std::malloc(model_len));
    std::fseek(fp, 0, SEEK_SET);
    if (model_len != std::fread(model, 1, model_len, fp)) {
        std::fprintf(stderr, "fread %s fail!\n", filename.c_str());
        std::free(model);
        std::fclose(fp);
        return nullptr;
    }
    *model_size = model_len;
    std::fclose(fp);
    return model;
}

int read_data_from_file(const std::string& path, char** out_data) {
    FILE* fp = std::fopen(path.c_str(), "rb");
    if (fp == nullptr) {
        std::fprintf(stderr, "fopen %s fail!\n", path.c_str());
        return -1;
    }
    std::fseek(fp, 0, SEEK_END);
    int file_size = std::ftell(fp);
    char* data = reinterpret_cast<char*>(std::malloc(file_size + 1));
    data[file_size] = '\0'; // C++ 中字符串结束符
    std::fseek(fp, 0, SEEK_SET);
    if (file_size != std::fread(data, 1, file_size, fp)) {
        std::fprintf(stderr, "fread %s fail!\n", path.c_str());
        std::free(data);
        std::fclose(fp);
        return -1;
    }
    std::fclose(fp);
    *out_data = data;
    return file_size;
}

int write_data_to_file(const std::string& path, const char* data, unsigned int size) {
    FILE* fp = std::fopen(path.c_str(), "w");
    if (fp == nullptr) {
        std::fprintf(stderr, "open error: %s\n", path.c_str());
        return -1;
    }
    std::fwrite(data, 1, size, fp);
    std::fflush(fp);
    std::fclose(fp);
    return 0;
}

// 辅助函数：统计文件行数
static int count_lines(FILE* file) {
    int count = 0;
    char ch;
    while (!std::feof(file)) {
        ch = static_cast<char>(std::fgetc(file));
        if (ch == '\n') {
            count++;
        }
    }
    count += 1; // 最后一行可能没有换行符
    std::rewind(file);
    return count;
}

char** read_lines_from_file(const std::string& filename, int* line_count) {
    FILE* file = std::fopen(filename.c_str(), "r");
    if (file == nullptr) {
        std::fprintf(stderr, "Failed to open the file: %s\n", filename.c_str());
        return nullptr;
    }

    int num_lines = count_lines(file);
    std::fprintf(stdout, "num_lines=%d\n", num_lines);
    char** lines = reinterpret_cast<char**>(std::malloc(num_lines * sizeof(char*)));
    std::memset(lines, 0, num_lines * sizeof(char*));

    char buffer[MAX_TEXT_LINE_LENGTH];
    int line_index = 0;

    while (std::fgets(buffer, sizeof(buffer), file) != nullptr) {
        // 移除换行符
        buffer[std::strcspn(buffer, "\n")] = '\0';
        // 分配内存并复制字符串
        lines[line_index] = reinterpret_cast<char*>(std::malloc(std::strlen(buffer) + 1));
        std::strcpy(lines[line_index], buffer);
        line_index++;
    }

    std::fclose(file);
    *line_count = num_lines;
    return lines;
}

void free_lines(char** lines, int line_count) {
    for (int i = 0; i < line_count; i++) {
        if (lines[i] != nullptr) {
            std::free(lines[i]);
        }
    }
    std::free(lines);
}