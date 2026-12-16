#include "hardware_info_internal.h"
#include <ctype.h>
#include <dirent.h>
#include <errno.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

static bool number(const char *s, int base, uint64_t *out)
{
    while(isspace((unsigned char)*s)) ++s;
    if(*s=='-' || *s=='+') return false;
    errno=0;
    char *end;
    unsigned long long v=strtoull(s,&end,base);
    if(s==end || errno) return false;
    while(isspace((unsigned char)*end)) ++end;
    if(*end) return false;
    *out=(uint64_t)v;
    return true;
}

typedef struct { unsigned package, core; } core_t;

void hw_linux_read_cpu(FILE *file, hw_cpu_t *out)
{
    char line[512];
    core_t seen[8192];
    size_t used=0;
    unsigned package=0, core=0;
    bool have_package=false, have_core=false, have_processor=false, complete=true;
    for(;;) {
        bool eof=fgets(line,sizeof(line),file)==NULL;
        if(eof || line[0]=='\n' || line[0]=='\r') {
            if(have_processor) {
                ++out->logical_processors;
                if(!have_package || !have_core) complete=false;
                else {
                    bool exists=false;
                    for(size_t i=0;i<used;++i) {
                        if(seen[i].package==package && seen[i].core==core) { exists=true; break; }
                    }
                    if(!exists) {
                        if(used<sizeof(seen)/sizeof(*seen)) seen[used++]=(core_t){package,core};
                        else complete=false;
                    }
                }
            }
            if(eof) break;
            have_package=have_core=have_processor=false;
        } else {
            char *val=strchr(line,':');
            if(!val) continue;
            char key[HW_NAME], str[HW_NAME];
            hw_text(key,line,(size_t)(val-line));
            ++val;
            hw_text(str,val,strlen(val));
            uint64_t n;
            if(!strcmp(key,"processor") && number(str,10,&n)) have_processor=true;
            else if(!strcmp(key,"physical id") && number(str,10,&n) && n<=UINT32_MAX) { package=(unsigned)n; have_package=true; }
            else if(!strcmp(key,"core id") && number(str,10,&n) && n<=UINT32_MAX) { core=(unsigned)n; have_core=true; }
            else if((!strcmp(key,"vendor_id") || !strcmp(key,"CPU implementer")) && !out->vendor[0]) hw_cpu_vendor(out,str);
            else if((!strcmp(key,"model name") || !strcmp(key,"Processor")) && !out->model[0]) hw_text(out->model,str,strlen(str));
        }
    }
    if(complete) out->physical_cores=(uint32_t)used;
}

static bool read_num(const char *root,const char *name,int base,uint64_t *n)
{
    char path[512], line[128];
    int len=snprintf(path,sizeof(path),"%s/%s",root,name);
    if(len<0 || (size_t)len>=sizeof(path)) return false;
    FILE *file=fopen(path,"r");
    if(!file) return false;
    bool ok=fgets(line,sizeof(line),file) && number(line,base,n);
    fclose(file);
    return ok;
}

static void pci_name(unsigned vid,unsigned did, char model[HW_NAME])
{
    static const char *const all_paths[]={"/usr/share/hwdata/pci.ids","/usr/share/misc/pci.ids","/usr/share/pci.ids"};
    for(size_t p=0;p<sizeof(all_paths)/sizeof(*all_paths);++p) {
        FILE *f=fopen(all_paths[p],"r");
        if(!f) continue;
        char line[512], vendor[5], device[5];
        snprintf(vendor,sizeof(vendor),"%04x",vid);
        snprintf(device,sizeof(device),"%04x",did);
        bool wanted=false;
        while(fgets(line,sizeof(line),f)) {
            size_t n=strlen(line);
            if(n<6 || line[0]=='#' || line[0]=='\n') continue;
            if(line[0]!='\t') {
                if(wanted) break;
                wanted=!strncmp(line,vendor,4) && isspace((unsigned char)line[4]);
            } else if(wanted && line[1]!='\t' && !strncmp(line+1,device,4) && isspace((unsigned char)line[5])) {
                hw_text(model,line+6,n-6);
                break;
            }
        }
        fclose(f);
        if(model[0]) break;
    }
}

static void read_gpus(hardware_info_t *out)
{
    const char *base="/sys/bus/pci/devices";
    DIR *dir=opendir(base);
    if(!dir) return;
    const struct dirent *dev;
    while(out->gpu_count<HW_MAX_GPU && (dev=readdir(dir))!=NULL) {
        if(dev->d_name[0]=='.') continue;
        char path[512];
        int len=snprintf(path,sizeof(path),"%s/%s",base,dev->d_name);
        if(len<0 || (size_t)len>=sizeof(path)) continue;
        uint64_t cls=0, vid=0, did=0;
        if(!read_num(path,"class",16,&cls) || (cls>>16)!=0x03 ||
           !read_num(path,"vendor",16,&vid) || vid>0xffff ||
           !read_num(path,"device",16,&did) || did>0xffff) continue;
        hw_gpu_t *gpu=&out->gpus[out->gpu_count++];
        if(strlen(dev->d_name)<sizeof(gpu->sample_id))
            memcpy(gpu->sample_id,dev->d_name,strlen(dev->d_name)+1);
        const char *v=hw_gpu_vendor((unsigned)vid);
        hw_text(gpu->vendor,v,strlen(v));
        pci_name((unsigned)vid,(unsigned)did,gpu->model);
        if(!gpu->model[0])
            snprintf(gpu->model,sizeof(gpu->model),"PCI %04x:%04x",(unsigned)vid,(unsigned)did);
        /* Published by amdgpu when available; never count GTT, BAR size or shared RAM. */
        if(vid==0x1002 && read_num(path,"mem_info_vram_total",10,&gpu->dedicated_vram_bytes))
            gpu->vram_known=true;
    }
    closedir(dir);
}

void hardware_info_read(hardware_info_t *out)
{
    if(!out) return;
    memset(out,0,sizeof(*out));
    FILE *cpu=fopen("/proc/cpuinfo","r");
    if(cpu) { hw_linux_read_cpu(cpu,&out->cpu); fclose(cpu); }
    if(!out->cpu.logical_processors) {
        long n=sysconf(_SC_NPROCESSORS_ONLN);
        if(n>0 && (unsigned long)n<=UINT32_MAX) out->cpu.logical_processors=(uint32_t)n;
    }
    read_gpus(out);
    /* When tables are root-only, leave data unavailable. No sudo and no subprocess. */
    FILE *dmi=fopen("/sys/firmware/dmi/tables/DMI","rb");
    if(dmi) {
        const size_t cap=2u*1024u*1024u;
        uint8_t *buffer=malloc(cap);
        if(buffer) {
            size_t n=fread(buffer,1,cap,dmi);
            if(!ferror(dmi) && n<cap) hw_parse_smbios_memory(out,buffer,n);
            free(buffer);
        }
        fclose(dmi);
    }
}
