#include "hardware_info_internal.h"
#include <ctype.h>
#include <string.h>

void hw_text(char dst[HW_NAME], const char *src, size_t len)
{
    static const char *const placeholders[] = {
        "unknown", "not specified", "not available", "none", "n/a",
        "not present", "no dimm", "empty", "undefined",
        "to be filled by o.e.m.", "default string"
    };
    char folded[HW_NAME];
    while(len && isspace((unsigned char)*src)) { ++src; --len; }
    while(len && isspace((unsigned char)src[len - 1])) --len;
    if(len >= HW_NAME) len = HW_NAME - 1;
    for(size_t i = 0; i < len; ++i) {
        unsigned char c = (unsigned char)src[i];
        dst[i] = c < 32 || c == 127 ? ' ' : (char)c;
        folded[i] = (char)tolower(c);
    }
    dst[len] = folded[len] = '\0';
    for(size_t i = 0; i < sizeof(placeholders) / sizeof(*placeholders); ++i) {
        if(!strcmp(folded, placeholders[i])) { dst[0] = '\0'; return; }
    }
}

void hw_cpu_vendor(hw_cpu_t *cpu, const char *id)
{
    const char *name = id;
    if(!strcmp(id, "GenuineIntel") || !strcmp(id,"0x41")) name = !strcmp(id,"0x41") ? "Arm" : "Intel";
    else if(!strcmp(id, "AuthenticAMD") || !strcmp(id, "AMDisbetter!")) name = "AMD";
    else if(!strcmp(id, "CentaurHauls") || !strcmp(id, "VIA VIA VIA ")) name = "VIA";
    else if(!strcmp(id, "GenuineTMx86") || !strcmp(id, "TransmetaCPU")) name = "Transmeta";
    else if(!strcmp(id, "HygonGenuine")) name = "Hygon";
    else if(!strcmp(id, "  Shanghai  ")) name = "Zhaoxin";
    else if(!strcmp(id, "0x4e")) name = "NVIDIA";
    else if(!strcmp(id, "0x51")) name = "Qualcomm";
    else if(!strcmp(id, "0x61")) name = "Apple";
    else if(!strcmp(id, "0xc0")) name = "Ampere";
    hw_text(cpu->vendor,name,strlen(name));
}

const char *hw_gpu_vendor(unsigned id)
{
    switch(id) {
        case 0x10de: return "NVIDIA";
        case 0x1002: case 0x1022: return "AMD";
        case 0x8086: return "Intel";
        case 0x106b: return "Apple";
        case 0x5143: return "Qualcomm";
        case 0x1a03: return "ASPEED";
        case 0x1af4: return "Red Hat";
        case 0x15ad: return "VMware";
        case 0x1234: return "QEMU";
        case 0x1414: return "Microsoft";
        default: return "";
    }
}

static void smbios_string(char dst[HW_NAME], const uint8_t *str, const uint8_t *end, uint8_t index)
{
    if(index == 0) return;
    while(str < end) {
        const uint8_t *z = memchr(str, 0, (size_t)(end - str) + 1);
        if(!z || z == str) return;
        if(--index == 0) {
            hw_text(dst, (const char *)str, (size_t)(z - str));
            return;
        }
        str = z + 1;
    }
}

/* Accept a raw structure table (not an entry point or the Windows header).
 * End-of-table is optional on older firmware; a malformed record yields no
 * DIMM data instead of interpreting unrelated trailing bytes as slots. */
bool hw_parse_smbios_memory(hardware_info_t *out, const uint8_t *buf, size_t len)
{
    if(!out || !buf) return false;
    out->dimm_count = 0;
    memset(out->dimms, 0, sizeof(out->dimms));
    for(size_t p = 0; p < len;) {
        if(len-p < 4) goto malformed;
        unsigned type = buf[p], formatted = buf[p+1];
        if(formatted < 4 || formatted > len-p) goto malformed;
        size_t end=p+formatted;
        while(end+1<len && (buf[end] || buf[end+1])) ++end;
        if(end+1>=len) goto malformed;
        if(type==127) break;
        if(type==17 && formatted>=17 && out->dimm_count < HW_MAX_DIMM) {
            hw_dimm_t slot = {0};
            smbios_string(slot.slot,buf+p+formatted,buf+end,buf[p+16]);
            unsigned size = (unsigned)buf[p+12] | (unsigned)buf[p+13]<<8;
            if(size==0) slot.state=HW_DIMM_EMPTY;
            else {
                slot.state=size==0xffffu ? HW_DIMM_UNKNOWN : HW_DIMM_PRESENT;
                if(formatted>=24) smbios_string(slot.vendor,buf+p+formatted,buf+end,buf[p+23]);
            }
            /* A firmware-reported memory device can lack a locator. Preserve
             * that row and let the UI indicate the label is unavailable. */
            out->dimms[out->dimm_count++]=slot;
        }
        p=end+2;
    }
    return true;
malformed:
    out->dimm_count=0;
    memset(out->dimms,0,sizeof(out->dimms));
    return false;
}
