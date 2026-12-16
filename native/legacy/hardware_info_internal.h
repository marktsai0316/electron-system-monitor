#ifndef HARDWARE_INFO_INTERNAL_H
#define HARDWARE_INFO_INTERNAL_H
#include "hardware_info.h"
#include <stdio.h>

void hw_text(char dst[HW_NAME], const char *src, size_t len);
void hw_cpu_vendor(hw_cpu_t *cpu, const char *id);
const char *hw_gpu_vendor(unsigned id);
bool hw_parse_smbios_memory(hardware_info_t *out, const uint8_t *buf, size_t len);
#ifndef _WIN32
void hw_linux_read_cpu(FILE *file, hw_cpu_t *out);
#endif
#endif
