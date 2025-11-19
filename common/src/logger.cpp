#include "logger.h"

FILE* Logger::fp_ = nullptr;
std::mutex Logger::mtx_;