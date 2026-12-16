#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0601
#endif
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <stdlib.h>
#include <string.h>
#include "gpu_usage_internal.h"

struct gpu_usage_monitor {
    size_t count;
    char ids[HW_MAX_GPU][48];
    PDH_HQUERY query;
    PDH_HCOUNTER counter;
    bool primed;
    gpu_engine_aggregate_t agg;
};
gpu_usage_monitor_t *gpu_usage_create(const hardware_info_t *info)
{
    if(!info || !info->gpu_count) return NULL;
    gpu_usage_monitor_t *m=calloc(1,sizeof(*m));
    if(!m) return NULL;
    m->count=info->gpu_count<=HW_MAX_GPU ? info->gpu_count : HW_MAX_GPU;
    for(size_t i=0;i<m->count;++i)
        snprintf(m->ids[i],sizeof(m->ids[i]),"%s",info->gpus[i].sample_id);
    /* English object and counter names translate even on localized Windows.
     * FormattedCounterArray reads dynamic instances directly from the wildcard. */
    if(PdhOpenQueryW(NULL,0,&m->query)!=ERROR_SUCCESS ||
       PdhAddEnglishCounterW(m->query,L"\\GPU Engine(*)\\Utilization Percentage",0,&m->counter)!=ERROR_SUCCESS) {
        gpu_usage_destroy(m);
        return NULL;
    }
    return m;
}

void gpu_usage_read(gpu_usage_monitor_t *m,unsigned int percent[HW_MAX_GPU],bool available[HW_MAX_GPU])
{
    gpu_usage_reset(percent,available);
    if(!m) return;
    const bool primed=m->primed;
    if(PdhCollectQueryData(m->query)!=ERROR_SUCCESS) { m->primed=false;return; }
    m->primed=true;
    if(!primed) return;
    DWORD size=0,items=0;
    if(PdhGetFormattedCounterArrayW(m->counter,PDH_FMT_DOUBLE|PDH_FMT_NOCAP100,
                                    &size,&items,NULL)!=(PDH_STATUS)PDH_MORE_DATA ||
       !size || size>8u*1024u*1024u) return;
    const DWORD allocated=size;
    PDH_FMT_COUNTERVALUE_ITEM_W *rows=malloc(size);
    if(!rows) return;
    if(PdhGetFormattedCounterArrayW(m->counter,PDH_FMT_DOUBLE|PDH_FMT_NOCAP100,
                                    &size,&items,rows)==ERROR_SUCCESS &&
       items<=allocated/sizeof(*rows)) {
        m->agg.count=0;m->agg.overflow=false;
        for(DWORD j=0;j<items;++j) {
            const DWORD status=rows[j].FmtValue.CStatus;
            if(status!=PDH_CSTATUS_VALID_DATA && status!=PDH_CSTATUS_NEW_DATA) continue;
            char id[48];uint32_t phys,engine;
            if(!gpu_usage_engine_name(rows[j].szName,id,&phys,&engine)) continue;
            for(size_t i=0;i<m->count;++i) {
                if(!strcmp(id,m->ids[i])) {
                    gpu_usage_add_engine(&m->agg,(unsigned)i,phys,engine,rows[j].FmtValue.doubleValue);
                    break;
                }
            }
        }
        gpu_usage_get_busiest(&m->agg,percent,available);
    }
    free(rows);
}

void gpu_usage_destroy(gpu_usage_monitor_t *m)
{
    if(!m) return;
    if(m->query) PdhCloseQuery(m->query);
    free(m);
}
