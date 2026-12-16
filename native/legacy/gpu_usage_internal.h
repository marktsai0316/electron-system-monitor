#ifndef GPU_USAGE_INTERNAL_H
#define GPU_USAGE_INTERNAL_H
#include "gpu_usage.h"
#include <wchar.h>
#include <stdio.h>

#define GPU_ENGINE_MAX 1024u
typedef struct { unsigned gpu; uint32_t physical, engine; double value; } gpu_engine_sample_t;
typedef struct { size_t count; bool overflow; gpu_engine_sample_t entries[GPU_ENGINE_MAX]; } gpu_engine_aggregate_t;

void gpu_usage_reset(unsigned int percent[HW_MAX_GPU], bool available[HW_MAX_GPU]);
bool gpu_usage_parse_percent(const char *text, unsigned *percent);
bool gpu_usage_valid_bdf(const char *bdf);
bool gpu_usage_engine_name(const wchar_t *name, char id[48], uint32_t *physical, uint32_t *engine);
void gpu_usage_add_engine(gpu_engine_aggregate_t *agg, unsigned gpu, uint32_t physical,
                          uint32_t engine, double value);
void gpu_usage_get_busiest(const gpu_engine_aggregate_t *agg, unsigned int percent[HW_MAX_GPU],
                            bool available[HW_MAX_GPU]);
#endif
