#include "board_info.h"
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

static bool blank(unsigned char c)
{
    return c <= 0x20 || c == 0x7f;
}

static bool equals_ascii_folded(const char *a, const char *b)
{
    while (*a && *b) {
        char x = *a++;
        if (x >= 'A' && x <= 'Z') x += 'a' - 'A';
        if (x != *b++) return false;
    }
    return !*a && !*b;
}

void board_text_set(char dst[BOARD_FIELD_SIZE], const unsigned char *src, size_t len)
{
    static const char *const generic[] = {
        "to be filled by o.e.m.", "to be filled by oem", "default string",
        "not specified", "not available", "not applicable", "unknown",
        "none", "n/a", "na", "system manufacturer", "system product name",
        "system version", "base board manufacturer", "base board product name",
        "base board version", "invalid", "undefined", "-"
    };
    dst[0] = '\0';
    if (!src) return;
    while (len && blank(*src)) { ++src; --len; }
    while (len && blank(src[len - 1])) --len;
    if (len >= BOARD_FIELD_SIZE) len = BOARD_FIELD_SIZE - 1;
    for (size_t i = 0; i < len; ++i) {
        unsigned char c = src[i];
        dst[i] = c >= 0x20 && c <= 0x7e ? (char)c : '?';
    }
    dst[len] = '\0';
    for (size_t i = 0; i < sizeof generic / sizeof generic[0]; ++i)
        if (equals_ascii_folded(dst, generic[i])) { dst[0] = '\0'; break; }
}

static int decimal(const char *text, size_t n)
{
    int result = 0;
    while (n--) {
        if (*text < '0' || *text > '9') return -1;
        result = result * 10 + *text++ - '0';
    }
    return result;
}

void board_bios_date_format(char dst[BIOS_DATE_SIZE], const char *raw)
{
    static const int month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int y, m, d;
    size_t n = strlen(raw);
    dst[0] = '\0';
    if ((n == 8 || n == 10) && raw[2] == '/' && raw[5] == '/') {
        m = decimal(raw, 2);
        d = decimal(raw + 3, 2);
        y = decimal(raw + 6, n - 6);
        if (n == 8 && y >= 0) y += 1900; /* Legacy SMBIOS dates explicitly mean 19yy. */
    } else if (n == 10 && raw[4] == '-' && raw[7] == '-') {
        y = decimal(raw, 4);
        m = decimal(raw + 5, 2);
        d = decimal(raw + 8, 2);
    } else {
        return;
    }
    if (y < 1900 || y > 9999 || m < 1 || m > 12 || d < 1 || d > 31) return;
    bool leap = y % 4 == 0 && (y % 100 != 0 || y % 400 == 0);
    if (d > month_days[m - 1] + (m == 2 && leap)) return;
    snprintf(dst, BIOS_DATE_SIZE, "%04d-%02d-%02d", y, m, d);
}

static void get_string(char dst[BOARD_FIELD_SIZE], const uint8_t *strings,
                       const uint8_t *last_nul, uint8_t index)
{
    if (!index) return;
    while (strings < last_nul && *strings) {
        size_t len = (size_t)(last_nul - strings);
        const uint8_t *end = memchr(strings, '\0', len);
        if (!end) end = last_nul;
        if (--index == 0) {
            board_text_set(dst, strings, (size_t)(end - strings));
            return;
        }
        strings = end == last_nul ? end : end + 1;
    }
}

void board_info_parse_smbios(const uint8_t *data, size_t len, board_info_t *out)
{
    *out = (board_info_t){0};
    bool picked = false, picked_motherboard = false;
    for (size_t pos = 0; data && len - pos >= 4;) {
        const uint8_t *record = data + pos;
        size_t formatted = record[1];
        if (formatted < 4 || formatted > len - pos) break;
        size_t end = pos + formatted;
        while (len - end >= 2 && (data[end] || data[end + 1])) ++end;
        if (len - end < 2) break;
        if (record[0] == 127) break;
        const uint8_t *strings = record + formatted;
        if (record[0] == 0 && formatted >= 6 && !out->firmware[0])
            get_string(out->firmware, strings, data + end, record[5]);
        /* SMBIOS Type 0, offset 08h is the release-date string index. */
        if (record[0] == 0 && formatted >= 9 && !out->bios_date[0]) {
            char raw[BOARD_FIELD_SIZE] = "";
            get_string(raw, strings, data + end, record[8]);
            board_bios_date_format(out->bios_date, raw);
        }
        if (record[0] == 2 && formatted >= 6) {
            /* Type 2 board type at 0x0D, 0x0A = motherboard. */
            const bool is_motherboard = formatted >= 14 && record[13] == 0x0a;
            if (!picked || (is_motherboard && !picked_motherboard)) {
                out->manufacturer[0] = out->model[0] = '\0';
                get_string(out->manufacturer, strings, data + end, record[4]);
                get_string(out->model, strings, data + end, record[5]);
                picked = true;
                picked_motherboard = is_motherboard;
            }
        }
        pos = end + 2;
    }
}
