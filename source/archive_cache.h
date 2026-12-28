/* One owned prefix of a large, immutable EX3 resource. The game often
   reopens an archive and reads the same texture a second time. Never use
   a guest buffer as storage. Guest writes may change it immediately.
   Access is serialized by the guest scheduler, including its audio jobs. */
#pragma once
#ifdef __vita__
#include <psp2/kernel/sysmem.h>
#endif
enum { PAC_CAP=8<<20, PAC_MIN=1<<20 };
unsigned archive_read,archive_saved,archive_hits;
static struct {
    unsigned char *data;
    char path[512];
    off_t start;
    unsigned length,skipped;
    int attempted;
} pac;

static void pac_init(void){
    pac.attempted=1;
#ifdef __vita__
    /* Optional, after the display, renderer and guest allocations. Keep at
       least 16 MiB of free user memory. Outside the newlib heap. */
    SceKernelFreeMemorySizeInfo info={.size=sizeof info};
    if(sceKernelGetFreeMemorySize(&info)<0 || info.size_user<PAC_CAP+(16<<20))return;
    int id=sceKernelAllocMemBlock("rboArchive",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,PAC_CAP,NULL);
    if(id<0)return;
    void *base=NULL;
    if(sceKernelGetMemBlockBase(id,&base)<0){sceKernelFreeMemBlock(id);return;}
    pac.data=base;
#else
    pac.data=malloc(PAC_CAP);
#endif
}
static int pac_archive(const char *host){
    size_t len=strlen(host);
    return len>4 && len<sizeof pac.path-1 && !strcasecmp(host+len-4,".pac");
}
static ssize_t resource_read(int i,unsigned char *dst,unsigned n){
    int fd=hs[i].fd;
    const char *path=hs[i].host;
    if(n>=PAC_MIN && hs[i].flags==O_RDONLY && pac_archive(path)){
        if(!pac.attempted)pac_init();
        off_t at=pac.data?lseek(fd,0,SEEK_CUR):(off_t)-1;
        if(at>=0){
            unsigned size=n<PAC_CAP?n:PAC_CAP;
            if(pac.length>=size && pac.start==at && !strcmp(path,pac.path) &&
               lseek(fd,size,SEEK_CUR)>=0){
                /* If the uncached tail fails, leave the descriptor where
                   the caller expects it on a failed read. */
                ssize_t tail=n>size?read(fd,dst+size,n-size):0;
                if(tail<0){lseek(fd,at,SEEK_SET);return -1;}
                memcpy(dst,pac.data,size);
                archive_saved+=size;archive_hits++;pac.skipped=1;
                archive_read+=(unsigned)tail;
                return size+tail;
            }
            ssize_t r=read(fd,dst,n);
            if(r>0)archive_read+=(unsigned)r;
            /* A smaller companion resource often separates the two texture
               reads. Retain a larger pending texture across just one. */
            if(r==(ssize_t)n && !pac.skipped && size<pac.length){
                pac.skipped=1;
            }else if(r==(ssize_t)n){
                pac.skipped=0;
                memcpy(pac.data,dst,size);
                strcpy(pac.path,path);
                pac.start=at;pac.length=size;
            }
            return r;
        }
    }
    ssize_t r=read(fd,dst,n);
    if(r>0)archive_read+=(unsigned)r;
    return r;
}
