#ifndef HELLO_WINDOWS_VERSION_H
#define HELLO_WINDOWS_VERSION_H

#include <stdbool.h>
#include <stddef.h>

void windows_version_format(unsigned long major, unsigned long minor, unsigned long build,
                            bool workstation, char *name, size_t name_size,
                            char *version, size_t version_size);

#endif
