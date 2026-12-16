/* Read-only JSONL bridge: one snapshot per 'sample' received on stdin. */
#include "board_info.h"
#include "gpu_usage.h"
#include "hardware_info.h"
#include "os_info.h"
#include "system_usage.h"
#include <inttypes.h>
#include <stdio.h>
#include <string.h>

static void quoted(const char *str)
{
    putchar('"');
    for (const unsigned char *p = (const unsigned char *)str; *p; ++p) {
        if (*p == '"' || *p == '\\') { putchar('\\'); putchar(*p); }
        else if (*p < 32) printf("\\u%04x", (unsigned)*p);
        else putchar(*p);
    }
    putchar('"');
}

static void field(const char *name, const char *str)
{
    quoted(name);
    putchar(':');
    quoted(str[0] ? str : "Unavailable");
}

static void maybe_percent(bool known, unsigned value)
{
    if (known && value <= 100) printf("%u", value);
    else fputs("null", stdout);
}

static void capacity(const char *name, capacity_t c)
{
    quoted(name);
    if (!c.valid) { fputs(":null", stdout); return; }
    printf(":{\"used\":%" PRIu64 ",\"total\":%" PRIu64 ",\"percent\":%u}",
           c.used, c.total, usage_capacity_percent(c));
}

int main(void)
{
    board_info_t board = {0};
    os_info_t os = {0};
    hardware_info_t hw = {0};
    system_usage_t before = {0};
    char request[32];
    board_info_read(&board);
    os_info_read(&os);
    hardware_info_read(&hw);
    gpu_usage_monitor_t *gpu = gpu_usage_create(&hw);
    while (fgets(request, sizeof(request), stdin)) {
        if (strcmp(request, "sample\n") && strcmp(request, "sample\r\n")) continue;
        system_usage_t now = {0};
        unsigned cpu = 0, gpu_values[HW_MAX_GPU] = {0};
        bool available[HW_MAX_GPU] = {0};
        system_usage_read(&now);
        const bool cpu_valid = usage_cpu_percent(before.cpu, now.cpu, &cpu);
        before = now;
        if (gpu) gpu_usage_read(gpu, gpu_values, available);
        fputs("{\"schema\":1,\"cpuUsage\":", stdout); maybe_percent(cpu_valid, cpu);
        putchar(','); capacity("memory", now.memory);
        putchar(','); capacity("storage", now.storage);
        fputs(",\"board\":{", stdout);
        field("manufacturer", board.manufacturer); putchar(',');
        field("model", board.model); putchar(',');
        field("firmware", board.firmware); putchar(',');
        field("biosDate", board.bios_date);
        fputs("},\"os\":{", stdout);
        field("distribution", os.distribution); putchar(',');
        field("kernel", os.kernel); putchar(',');
        field("arch", os.architecture);
        fputs("},\"cpu\":{", stdout);
        field("vendor", hw.cpu.vendor); putchar(',');
        field("model", hw.cpu.model);
        printf(",\"physical\":%" PRIu32 ",\"logical\":%" PRIu32 "},\"gpus\":[",
               hw.cpu.physical_cores, hw.cpu.logical_processors);
        for (size_t i = 0; i < hw.gpu_count && i < HW_MAX_GPU; ++i) {
            if(i) putchar(',');
            putchar('{'); field("vendor", hw.gpus[i].vendor); putchar(',');
            field("model", hw.gpus[i].model);
            fputs(",\"vram\":", stdout);
            if (hw.gpus[i].vram_known) printf("%" PRIu64, hw.gpus[i].dedicated_vram_bytes);
            else fputs("null", stdout);
            fputs(",\"usage\":", stdout); maybe_percent(available[i], gpu_values[i]);
            putchar('}');
        }
        fputs("],\"dimms\":[", stdout);
        for (size_t i = 0; i < hw.dimm_count && i < HW_MAX_DIMM; ++i) {
            if(i) putchar(',');
            putchar('{'); field("slot", hw.dimms[i].slot); putchar(',');
            const bool empty = hw.dimms[i].state == HW_DIMM_EMPTY;
            field("vendor", empty ? "Empty" : hw.dimms[i].vendor); putchar(',');
            field("state", empty ? "empty" : hw.dimms[i].state == HW_DIMM_PRESENT ? "present" : "unknown");
            putchar('}');
        }
        if (fputs("]}\n", stdout) == EOF || fflush(stdout) == EOF) break;
    }
    if (gpu) gpu_usage_destroy(gpu);
    return 0;
}
