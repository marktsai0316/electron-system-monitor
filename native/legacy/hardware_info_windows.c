#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN
#define COBJMACROS
#include <windows.h>
#include <dxgi.h>
#include <stdlib.h>
#include <string.h>
#if defined(_MSC_VER)
#include <intrin.h>
#elif defined(__i386__) || defined(__x86_64__)
#include <cpuid.h>
#endif
#include "hardware_info_internal.h"

#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
static void cpuid_regs(unsigned leaf, uint32_t r[4])
{
#if defined(_MSC_VER)
    int t[4];
    __cpuid(t,(int)leaf);
    memcpy(r,t,sizeof(t));
#else
    __cpuid(leaf,r[0],r[1],r[2],r[3]);
#endif
}

static void read_cpuid(hw_cpu_t *out)
{
    uint32_t r[4];
    char vendor[13]={0}, model[49]={0};
    cpuid_regs(0,r);
    memcpy(vendor,r+1,4);
    memcpy(vendor+4,r+3,4);
    memcpy(vendor+8,r+2,4);
    hw_cpu_vendor(out,vendor);
    cpuid_regs(0x80000000u,r);
    if(r[0]>=0x80000004u) {
        for(unsigned k=0;k<3;++k) {
            cpuid_regs(0x80000002u+k,r); memcpy(model+16*k,r,16);
        }
        hw_text(out->model,model,strlen(model));
    }
}
#endif

static void read_cpu(hw_cpu_t *cpu)
{
#if defined(_M_IX86) || defined(_M_X64) || defined(__i386__) || defined(__x86_64__)
    read_cpuid(cpu);
#endif
    cpu->logical_processors=GetActiveProcessorCount(ALL_PROCESSOR_GROUPS);
    DWORD cap=0;
    GetLogicalProcessorInformationEx(RelationProcessorCore,NULL,&cap);
    if(!cap || cap>8u*1024u*1024u) return;
    uint8_t *buf=malloc(cap);
    if(!buf) return;
    DWORD bytes=cap;
    if(GetLogicalProcessorInformationEx(RelationProcessorCore,(void *)buf,&bytes) && bytes<=cap) {
        DWORD at=0;
        uint32_t cores=0;
        while(bytes-at>=8) {
            DWORD type,size;
            memcpy(&type,buf+at,4);
            memcpy(&size,buf+at+4,4);
            if(size<8 || size>bytes-at) break;
            if(type==RelationProcessorCore) ++cores;
            at+=size;
        }
        if(at==bytes) cpu->physical_cores=cores;
    }
    free(buf);
}

static void read_gpus(hardware_info_t *out)
{
    static const IID factory_iid={0x770aae78,0xf26f,0x4dba,{0xa8,0x29,0x25,0x3c,0x83,0xd1,0xb3,0x87}};
    IDXGIFactory1 *factory=NULL;
    if(FAILED(CreateDXGIFactory1(&factory_iid,(void **)&factory)) || !factory) return;
    for(UINT n=0;n<256 && out->gpu_count<HW_MAX_GPU;++n) {
        IDXGIAdapter1 *a=NULL;
        if(FAILED(IDXGIFactory1_EnumAdapters1(factory,n,&a)) || !a) break;
        DXGI_ADAPTER_DESC1 desc;
        if(SUCCEEDED(IDXGIAdapter1_GetDesc1(a,&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE)) {
            hw_gpu_t *gpu=&out->gpus[out->gpu_count++];
            snprintf(gpu->sample_id,sizeof(gpu->sample_id),"%08x_%08x",
                     (unsigned)(uint32_t)desc.AdapterLuid.HighPart,(unsigned)(uint32_t)desc.AdapterLuid.LowPart);
            const char *vendor=hw_gpu_vendor(desc.VendorId);
            hw_text(gpu->vendor,vendor,strlen(vendor));
            char raw[512]={0};
            desc.Description[127]=0;
            if(WideCharToMultiByte(CP_UTF8,WC_ERR_INVALID_CHARS,desc.Description,-1,raw,sizeof(raw),NULL,NULL)) {
                size_t used=strlen(raw);
                if(used>=HW_NAME) {
                    used=HW_NAME-1;
                    while(used && ((unsigned char)raw[used]&0xc0u)==0x80u) --used;
                }
                hw_text(gpu->model,raw,used);
            }
            gpu->vram_known=true;
            gpu->dedicated_vram_bytes=(uint64_t)desc.DedicatedVideoMemory;
        }
        IDXGIAdapter1_Release(a);
    }
    IDXGIFactory1_Release(factory);
}

static void read_dimms(hardware_info_t *out)
{
    const DWORD provider=0x52534d42u; /* 'RSMB' */
    const UINT cap=GetSystemFirmwareTable(provider,0,NULL,0);
    if(cap<8 || cap>2u*1024u*1024u) return;
    uint8_t *raw=malloc(cap);
    if(!raw) return;
    UINT got=GetSystemFirmwareTable(provider,0,raw,cap);
    if(got>=8 && got<=cap) {
        uint32_t len=(uint32_t)raw[4] | (uint32_t)raw[5]<<8 | (uint32_t)raw[6]<<16 | (uint32_t)raw[7]<<24;
        if(len<=got-8) hw_parse_smbios_memory(out,raw+8,len);
    }
    free(raw);
}

void hardware_info_read(hardware_info_t *out)
{
    if(!out) return;
    memset(out,0,sizeof(*out));
    read_cpu(&out->cpu);
    read_gpus(out);
    read_dimms(out);
}
