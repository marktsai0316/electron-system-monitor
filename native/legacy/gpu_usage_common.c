#include "gpu_usage_internal.h"
#include <ctype.h>
#include <errno.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

void gpu_usage_reset(unsigned int percent[HW_MAX_GPU], bool available[HW_MAX_GPU])
{
    for(size_t i=0;i<HW_MAX_GPU;++i) { percent[i]=0; available[i]=false; }
}

bool gpu_usage_parse_percent(const char *text,unsigned int *out)
{
    while(isspace((unsigned char)*text)) ++text;
    if(!isdigit((unsigned char)*text)) return false;
    errno=0;
    char *end=NULL;
    unsigned long value=strtoul(text,&end,10);
    if(errno) return false;
    while(isspace((unsigned char)*end)) ++end;
    if(*end) return false;
    *out=value>100ul ? 100u : (unsigned)value;
    return true;
}

bool gpu_usage_valid_bdf(const char *bdf)
{
    if(strlen(bdf)!=12) return false;
    for(size_t i=0;i<12;++i) {
        char c=bdf[i];
        if(i==4 || i==7) { if(c!=':') return false; }
        else if(i==10) { if(c!='.') return false; }
        else if(i==11) { if(c<'0' || c>'7') return false; }
        else if(!isxdigit((unsigned char)c)) return false;
    }
    return true;
}

static bool prefix(const wchar_t **str,const wchar_t *expected)
{
    size_t n=wcslen(expected);
    if(wcsncmp(*str,expected,n)) return false;
    *str+=n;
    return true;
}

static bool parse_num(const wchar_t **str,unsigned base,uint32_t *out)
{
    const wchar_t *p=*str; uint32_t n=0;
    for(;;++p) {
        unsigned d;
        if(*p>=L'0' && *p<=L'9') d=(unsigned)(*p-L'0');
        else if(*p>=L'a' && *p<=L'f') d=(unsigned)(*p-L'a'+10);
        else if(*p>=L'A' && *p<=L'F') d=(unsigned)(*p-L'A'+10);
        else break;
        if(d>=base || n>(UINT32_MAX-d)/base) return false;
        n=n*base+d;
    }
    if(p==*str) return false;
    *str=p; *out=n;
    return true;
}

bool gpu_usage_engine_name(const wchar_t *name,char id[48],uint32_t *physical,uint32_t *engine)
{
    uint32_t pid, hi, lo, p, e;
    if(!name || !prefix(&name,L"pid_") || !parse_num(&name,10,&pid) ||
       !prefix(&name,L"_luid_0x") || !parse_num(&name,16,&hi) ||
       !prefix(&name,L"_0x") || !parse_num(&name,16,&lo) ||
       !prefix(&name,L"_phys_") || !parse_num(&name,10,&p) ||
       !prefix(&name,L"_eng_") || !parse_num(&name,10,&e) ||
       !prefix(&name,L"_engtype_") || !*name) return false;
    snprintf(id,48,"%08x_%08x",(unsigned)hi,(unsigned)lo);
    *physical=p; *engine=e;
    return true;
}

void gpu_usage_add_engine(gpu_engine_aggregate_t *agg,unsigned gpu,uint32_t physical,uint32_t engine,double value)
{
    if(gpu>=HW_MAX_GPU || !isfinite(value) || value<0.0) return;
    if(value>100.0) value=100.0;
    for(size_t i=0;i<agg->count;++i) {
        gpu_engine_sample_t *r=&agg->entries[i];
        if(r->gpu==gpu && r->physical==physical && r->engine==engine) {
            r->value+=value;
            if(r->value>100.0) r->value=100.0;
            return;
        }
    }
    if(agg->count>=GPU_ENGINE_MAX) { agg->overflow=true; return; }
    agg->entries[agg->count++]=(gpu_engine_sample_t){gpu,physical,engine,value};
}

void gpu_usage_get_busiest(const gpu_engine_aggregate_t *agg,unsigned int percent[HW_MAX_GPU],
                            bool available[HW_MAX_GPU])
{
    gpu_usage_reset(percent,available);
    if(agg->overflow) return;
    for(size_t i=0;i<agg->count;++i) {
        const gpu_engine_sample_t *r=&agg->entries[i];
        unsigned p=(unsigned)(r->value+0.5);
        if(!available[r->gpu] || p>percent[r->gpu]) percent[r->gpu]=p;
        available[r->gpu]=true;
    }
}
