#pragma once
#include <cstdio>

#define ESP_LOGD(tag, ...) do { (void) (tag); if (false) std::printf(__VA_ARGS__); } while (false)
#define ESP_LOGCONFIG ESP_LOGD
#define ESP_LOGE ESP_LOGD
#define ESP_LOGW ESP_LOGD
