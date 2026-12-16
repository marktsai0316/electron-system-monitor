#ifndef HELLO_OS_INFO_H
#define HELLO_OS_INFO_H

#include <stddef.h>
#include <stdio.h>

typedef struct {
    char distribution[192];
    char kernel[128];
    char architecture[96];
} os_info_t;

/* Exported for fixture tests. Reads the stream without spawning a shell. */
#ifdef __linux__
void os_release_display_name(FILE *release, char *out, size_t capacity);
#endif
void os_info_read(os_info_t *info);

#endif
