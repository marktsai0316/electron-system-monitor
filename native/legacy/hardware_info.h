#ifndef HARDWARE_INFO_H
#define HARDWARE_INFO_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define HW_NAME 128
#define HW_MAX_GPU 8
#define HW_MAX_DIMM 16

typedef enum { HW_DIMM_UNKNOWN, HW_DIMM_EMPTY, HW_DIMM_PRESENT } hw_dimm_state_t;
typedef struct {
    char vendor[HW_NAME], model[HW_NAME];
    uint32_t physical_cores, logical_processors;
} hw_cpu_t;
typedef struct {
    char vendor[HW_NAME], model[HW_NAME];
    uint64_t dedicated_vram_bytes;
    bool vram_known;
    char sample_id[48]; /* Internal regional identifier for matching utilization. */
} hw_gpu_t;
typedef struct {
    char slot[HW_NAME], vendor[HW_NAME];
    hw_dimm_state_t state;
} hw_dimm_t;
typedef struct {
    hw_cpu_t cpu;
    hw_gpu_t gpus[HW_MAX_GPU];
    hw_dimm_t dimms[HW_MAX_DIMM];
    size_t gpu_count, dimm_count;
} hardware_info_t;

void hardware_info_read(hardware_info_t *out);
#endif
