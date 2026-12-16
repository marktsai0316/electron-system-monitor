#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdio.h>

#include "os_info.h"
#include "windows_version.h"

static const char *machine_name(WORD architecture)
{
    switch (architecture) {
    case PROCESSOR_ARCHITECTURE_AMD64: return "x86_64";
    case PROCESSOR_ARCHITECTURE_INTEL: return "x86";
    case PROCESSOR_ARCHITECTURE_ARM64: return "ARM64";
    case PROCESSOR_ARCHITECTURE_ARM: return "ARM";
    default: return "Unavailable";
    }
}

void os_info_read(os_info_t *info)
{
    SYSTEM_INFO system;
    GetNativeSystemInfo(&system);
    snprintf(info->architecture, sizeof info->architecture, "%s",
             machine_name(system.wProcessorArchitecture));

    /* resources/windows.manifest declares Windows 10/11 compatibility. */
    OSVERSIONINFOEXW version = {0};
    version.dwOSVersionInfoSize = sizeof version;
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable: 4996)
#endif
    const BOOL have_version = GetVersionExW((OSVERSIONINFOW *)&version);
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    if (have_version) {
        windows_version_format(version.dwMajorVersion, version.dwMinorVersion,
                               version.dwBuildNumber, version.wProductType == VER_NT_WORKSTATION,
                               info->distribution, sizeof info->distribution,
                               info->kernel, sizeof info->kernel);
    } else {
        snprintf(info->distribution, sizeof info->distribution, "%s", "Microsoft Windows");
        snprintf(info->kernel, sizeof info->kernel, "%s", "Unavailable");
    }
}
