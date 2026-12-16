#include "windows_version.h"

#include <stdio.h>

void windows_version_format(unsigned long major, unsigned long minor, unsigned long build,
                            bool workstation, char *name, size_t name_size,
                            char *version, size_t version_size)
{
    const char *product = "Microsoft Windows";
    if (!workstation) {
        product = "Microsoft Windows Server";
    } else if (major == 10 && minor == 0) {
        product = build >= 22000UL ? "Microsoft Windows 11" : "Microsoft Windows 10";
    }
    snprintf(name, name_size, "%s", product);
    snprintf(version, version_size, "%lu.%lu (Build %lu)", major, minor, build);
}
