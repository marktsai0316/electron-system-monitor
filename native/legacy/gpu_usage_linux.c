#include "gpu_usage_internal.h"
#include <dlfcn.h>
#include <stdlib.h>
#include <string.h>

/* Small declarations for stable NVML C ABI; optional driver library at run time. */
typedef struct nvmlDevice_st *nvml_device_t;
typedef struct { unsigned int gpu,memory; } nvml_utilization_t;
typedef int (*nvml_init_t)(void);
typedef int (*nvml_shutdown_t)(void);
typedef int (*nvml_handle_t)(const char *,nvml_device_t *);
typedef int (*nvml_get_utilization_t)(nvml_device_t,nvml_utilization_t *);

struct gpu_usage_monitor {
    size_t count;
    char ids[HW_MAX_GPU][48];
    nvml_device_t devices[HW_MAX_GPU];
    void *library;
    nvml_shutdown_t stop;
    nvml_get_utilization_t utilization;
};

static bool read_busy(const char *id,unsigned *percent)
{
    static const char *const pattern[]={
        "/sys/bus/pci/devices/%s/gpu_busy_percent",
        "/sys/bus/pci/devices/%s/device/gpu_busy_percent"
    };
    for(size_t i=0;i<sizeof(pattern)/sizeof(*pattern);++i) {
        char path[160],line[64];
        int n=snprintf(path,sizeof(path),pattern[i],id);
        if(n<0 || (size_t)n>=sizeof(path)) continue;
        FILE *f=fopen(path,"r");
        if(!f) continue;
        bool ok=fgets(line,sizeof(line),f) && (strchr(line,'\n') || feof(f)) &&
                gpu_usage_parse_percent(line,percent);
        fclose(f);
        if(ok) return true;
    }
    return false;
}

gpu_usage_monitor_t *gpu_usage_create(const hardware_info_t *info)
{
    if(!info || !info->gpu_count) return NULL;
    gpu_usage_monitor_t *m=calloc(1,sizeof(*m));
    if(!m) return NULL;
    m->count=info->gpu_count<=HW_MAX_GPU ? info->gpu_count : HW_MAX_GPU;
    bool nvidia=false;
    for(size_t i=0;i<m->count;++i) {
        const hw_gpu_t *g=&info->gpus[i];
        if(gpu_usage_valid_bdf(g->sample_id)) {
            snprintf(m->ids[i],sizeof(m->ids[i]),"%s",g->sample_id);
            if(!strcmp(g->vendor,"NVIDIA")) nvidia=true;
        }
    }
    if(!nvidia) return m;
    m->library=dlopen("libnvidia-ml.so.1",RTLD_LOCAL|RTLD_LAZY);
    if(!m->library) return m;
    nvml_init_t init=(nvml_init_t)dlsym(m->library,"nvmlInit_v2");
    m->stop=(nvml_shutdown_t)dlsym(m->library,"nvmlShutdown");
    nvml_handle_t handle=(nvml_handle_t)dlsym(m->library,"nvmlDeviceGetHandleByPciBusId_v2");
    m->utilization=(nvml_get_utilization_t)dlsym(m->library,"nvmlDeviceGetUtilizationRates");
    if(!init || !m->stop || !handle || !m->utilization || init()!=0) {
        dlclose(m->library);m->library=NULL;m->utilization=NULL;
        return m;
    }
    for(size_t i=0;i<m->count;++i) {
        if(!m->ids[i][0] || strcmp(info->gpus[i].vendor,"NVIDIA")) continue;
        nvml_device_t device=NULL;
        if(handle(m->ids[i],&device)==0) m->devices[i]=device;
    }
    return m;
}

void gpu_usage_read(gpu_usage_monitor_t *m,unsigned int percent[HW_MAX_GPU],bool available[HW_MAX_GPU])
{
    gpu_usage_reset(percent,available);
    if(!m) return;
    for(size_t i=0;i<m->count;++i) {
        if(!m->ids[i][0]) continue;
        unsigned value=0;
        if(read_busy(m->ids[i],&value)) {
            percent[i]=value; available[i]=true;
        } else if(m->devices[i] && m->utilization) {
            nvml_utilization_t sample={0};
            if(m->utilization(m->devices[i],&sample)==0) {
                percent[i]=sample.gpu>100u ? 100u : sample.gpu; available[i]=true;
            }
        }
    }
}
void gpu_usage_destroy(gpu_usage_monitor_t *m)
{
    if(!m) return;
    if(m->library) { m->stop(); dlclose(m->library); }
    free(m);
}
