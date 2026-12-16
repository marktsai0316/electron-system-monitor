#define WIN32_LEAN_AND_MEAN
#include <windows.h>

#include "system_usage.h"

static uint64_t filetime_ticks(FILETIME time)
{
    return ((uint64_t)time.dwHighDateTime << 32) | time.dwLowDateTime;
}

static cpu_ticks_t read_cpu(void)
{
    FILETIME idle, kernel, user;
    if (!GetSystemTimes(&idle, &kernel, &user)) return (cpu_ticks_t){0};
    const uint64_t kernel_ticks = filetime_ticks(kernel);
    const uint64_t user_ticks = filetime_ticks(user);
    if (UINT64_MAX - kernel_ticks < user_ticks) return (cpu_ticks_t){0};
    /* GetSystemTimes includes idle time in kernel time. */
    return (cpu_ticks_t){
        .total = kernel_ticks + user_ticks, .idle = filetime_ticks(idle), .valid = true,
    };
}

static capacity_t read_memory(void)
{
    MEMORYSTATUSEX memory = {0};
    memory.dwLength = sizeof memory;
    if (!GlobalMemoryStatusEx(&memory)) return (capacity_t){0};
    return usage_capacity(memory.ullTotalPhys, memory.ullAvailPhys);
}

static capacity_t read_storage(void)
{
    WCHAR windows_dir[MAX_PATH + 1];
    const UINT n = GetWindowsDirectoryW(windows_dir, (UINT)(sizeof windows_dir / sizeof windows_dir[0]));
    if (n == 0 || n >= sizeof windows_dir / sizeof windows_dir[0]) return (capacity_t){0};

    ULARGE_INTEGER free_for_user, total_for_user;
    if (!GetDiskFreeSpaceExW(windows_dir, &free_for_user, &total_for_user, NULL)) {
        return (capacity_t){0};
    }
    return usage_capacity(total_for_user.QuadPart, free_for_user.QuadPart);
}

void system_usage_read(system_usage_t *sample)
{
    sample->cpu = read_cpu();
    sample->memory = read_memory();
    sample->storage = read_storage();
}
