#include "board_info.h"
#include <stdio.h>

static void read_field(const char *dir, const char *name, char out[BOARD_FIELD_SIZE])
{
    char path[512];
    int size = snprintf(path, sizeof path, "%s/%s", dir, name);
    if (size < 0 || (size_t)size >= sizeof path) return;
    FILE *file = fopen(path, "rb");
    if (!file) return;
    unsigned char raw[256];
    size_t count = fread(raw, 1, sizeof raw, file);
    if (!ferror(file)) board_text_set(out, raw, count);
    fclose(file);
}

void board_info_read_directory(const char *dir, board_info_t *out)
{
    *out = (board_info_t){0};
    read_field(dir, "board_vendor", out->manufacturer);
    read_field(dir, "board_name", out->model);
    read_field(dir, "bios_version", out->firmware);
    char date[BOARD_FIELD_SIZE] = "";
    read_field(dir, "bios_date", date);
    board_bios_date_format(out->bios_date, date);
}

void board_info_read(board_info_t *out)
{
    board_info_read_directory("/sys/class/dmi/id", out);
}
