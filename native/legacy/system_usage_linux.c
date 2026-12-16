#include "system_usage.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include <sys/statvfs.h>

static cpu_ticks_t read_cpu(void)
{
    FILE *stream = fopen("/proc/stat", "r");
    if (!stream) return (cpu_ticks_t){0};
    char line[512];
    uint64_t tick[8] = {0};
    char cpu[8];
    int count = 0;
    if (fgets(line, sizeof line, stream)) {
        count = sscanf(line, "%7s %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64
                       " %" SCNu64 " %" SCNu64 " %" SCNu64 " %" SCNu64,
                       cpu, &tick[0], &tick[1], &tick[2], &tick[3],
                       &tick[4], &tick[5], &tick[6], &tick[7]);
    }
    fclose(stream);
    if (count < 5 || strcmp(cpu, "cpu") != 0) return (cpu_ticks_t){0};

    uint64_t total = 0;
    for (size_t i = 0; i < 8; ++i) {
        if (UINT64_MAX - total < tick[i]) return (cpu_ticks_t){0};
        total += tick[i];
    }
    /* user/nice already include guest time. Treat iowait as non-busy. */
    return (cpu_ticks_t){.total = total, .idle = tick[3] + tick[4], .valid = true};
}

static capacity_t read_memory(void)
{
    FILE *stream = fopen("/proc/meminfo", "r");
    if (!stream) return (capacity_t){0};
    char line[256];
    uint64_t total = 0, available = 0;
    bool have_available = false;
    while (fgets(line, sizeof line, stream)) {
        char field[32], unit[8];
        uint64_t n;
        if (sscanf(line, "%31[^:]: %" SCNu64 " %7s", field, &n, unit) != 3 ||
            strcmp(unit, "kB") != 0 || n > UINT64_MAX / 1024) continue;
        if (strcmp(field, "MemTotal") == 0) total = n * 1024;
        if (strcmp(field, "MemAvailable") == 0) {
            available = n * 1024;
            have_available = true;
        }
        if (total && have_available) break;
    }
    fclose(stream);
    return have_available ? usage_capacity(total, available) : (capacity_t){0};
}

static capacity_t read_storage(void)
{
    struct statvfs fs;
    if (statvfs("/", &fs) != 0) return (capacity_t){0};
    const uint64_t block_size = fs.f_frsize ? fs.f_frsize : fs.f_bsize;
    if (!block_size || fs.f_blocks > UINT64_MAX / block_size || fs.f_bfree > fs.f_blocks) {
        return (capacity_t){0};
    }
    return usage_capacity((uint64_t)fs.f_blocks * block_size, (uint64_t)fs.f_bfree * block_size);
}

void system_usage_read(system_usage_t *sample)
{
    sample->cpu = read_cpu();
    sample->memory = read_memory();
    sample->storage = read_storage();
}
