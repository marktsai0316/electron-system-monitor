#ifndef HELLO_SYSTEM_USAGE_H
#define HELLO_SYSTEM_USAGE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint64_t total;
    uint64_t idle;
    bool valid;
} cpu_ticks_t;

typedef struct {
    uint64_t used;
    uint64_t total;
    bool valid;
} capacity_t;

typedef struct {
    cpu_ticks_t cpu;
    capacity_t memory;
    capacity_t storage;
} system_usage_t;

void system_usage_read(system_usage_t *sample);
bool usage_cpu_percent(cpu_ticks_t before, cpu_ticks_t after, unsigned int *percent);
capacity_t usage_capacity(uint64_t total, uint64_t free_space);
unsigned int usage_capacity_percent(capacity_t capacity);
void usage_format_capacity(capacity_t capacity, char *out, size_t size);

#endif
