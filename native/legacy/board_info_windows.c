#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdlib.h>
#include "board_info.h"

void board_info_read(board_info_t *out)
{
    *out = (board_info_t){0};
    /* The Windows provider signature is 'RSMB', represented without a
       compiler-dependent multi-character literal. */
    const DWORD rsmb = 0x52534d42u;
    const UINT header = 8;
    const UINT bytes = GetSystemFirmwareTable(rsmb, 0, NULL, 0);
    if (bytes < header || bytes > 16u * 1024u * 1024u) return;
    uint8_t *raw = malloc(bytes);
    if (!raw) return;
    const UINT read = GetSystemFirmwareTable(rsmb, 0, raw, bytes);
    if (read >= header && read <= bytes) {
        const uint32_t size = (uint32_t)raw[4] | (uint32_t)raw[5] << 8 |
                              (uint32_t)raw[6] << 16 | (uint32_t)raw[7] << 24;
        if (size <= read - header) board_info_parse_smbios(raw + header, size, out);
    }
    free(raw);
}
