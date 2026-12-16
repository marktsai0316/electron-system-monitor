#ifndef GPU_USAGE_H
#define GPU_USAGE_H
#include "hardware_info.h"

typedef struct gpu_usage_monitor gpu_usage_monitor_t;
gpu_usage_monitor_t *gpu_usage_create(const hardware_info_t *info);
void gpu_usage_read(gpu_usage_monitor_t *monitor, unsigned int percent[HW_MAX_GPU],
                    bool available[HW_MAX_GPU]);
void gpu_usage_destroy(gpu_usage_monitor_t *monitor);
#endif
