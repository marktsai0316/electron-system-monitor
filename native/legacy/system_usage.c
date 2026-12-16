#include "system_usage.h"

#include <stdio.h>

#define KIB UINT64_C(1024)
#define MIB (KIB * KIB)
#define GIB (MIB * KIB)
#define TIB (GIB * KIB)

static unsigned int usage_percent(uint64_t used, uint64_t total)
{
    if (!total) return 0;
    if (used >= total) return 100;
    return (unsigned int)(100.0 * (double)used / (double)total + 0.5);
}

bool usage_cpu_percent(cpu_ticks_t before, cpu_ticks_t after, unsigned int *percent)
{
    if (!before.valid || !after.valid || after.total <= before.total ||
        after.idle < before.idle || after.idle > after.total || before.idle > before.total) {
        return false;
    }
    const uint64_t elapsed = after.total - before.total;
    const uint64_t idle = after.idle - before.idle;
    if (idle > elapsed) return false;
    *percent = usage_percent(elapsed - idle, elapsed);
    return true;
}

capacity_t usage_capacity(uint64_t total, uint64_t free_space)
{
    if (!total || free_space > total) return (capacity_t){0};
    return (capacity_t){.used = total - free_space, .total = total, .valid = true};
}

unsigned int usage_capacity_percent(capacity_t capacity)
{
    return capacity.valid ? usage_percent(capacity.used, capacity.total) : 0;
}

void usage_format_capacity(capacity_t capacity, char *out, size_t size)
{
    if (!capacity.valid) {
        snprintf(out, size, "%s", "Unavailable");
        return;
    }
    const char *suffix = capacity.total >= TIB ? "TiB" : capacity.total >= GIB ? "GiB" :
                         capacity.total >= MIB ? "MiB" : capacity.total >= KIB ? "KiB" : "B";
    const double divisor = capacity.total >= TIB ? (double)TIB : capacity.total >= GIB ? (double)GIB :
                           capacity.total >= MIB ? (double)MIB : capacity.total >= KIB ? (double)KIB : 1.0;
    snprintf(out, size, "%.1f / %.1f %s  (%u%%)", (double)capacity.used / divisor,
             (double)capacity.total / divisor, suffix, usage_capacity_percent(capacity));
}
