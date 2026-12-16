#ifndef BOARD_INFO_H
#define BOARD_INFO_H

#include <stddef.h>
#include <stdint.h>

enum { BOARD_FIELD_SIZE = 128, BIOS_DATE_SIZE = 11 };
typedef struct {
    char manufacturer[BOARD_FIELD_SIZE];
    char model[BOARD_FIELD_SIZE];
    char firmware[BOARD_FIELD_SIZE];
    char bios_date[BIOS_DATE_SIZE];
} board_info_t;

void board_info_read(board_info_t *out);
void board_text_set(char dst[BOARD_FIELD_SIZE], const unsigned char *src, size_t len);
void board_bios_date_format(char dst[BIOS_DATE_SIZE], const char *raw);
void board_info_parse_smbios(const uint8_t *data, size_t len, board_info_t *out);
#ifndef _WIN32
void board_info_read_directory(const char *dir, board_info_t *out);
#endif
#endif
