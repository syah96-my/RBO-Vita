#include "hle.h"
#include "state.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <stdint.h>

extern void (*g_host_present)(void*,const uint32_t*,int,int);
extern int g_audio_ring_on;
int compact=0,skip_video=0;
int plain_cpu=0;
#ifdef CHECK_SPRITES
unsigned sprite_hits[3];
#endif
uint32_t pe_load(const char*);
void rbo_install_hooks(void);
void dx_set_key(int,int);
void rbo_event(const char *fmt,...){}
void bgm_host_play(const char *name,int volume){}
void bgm_host_stop(void){}
void present_frame(const uint8_t *p,int w,int h,int pitch,int bpp,uint32_t r,uint32_t g,uint32_t b){}
static unsigned keys[9]={0xc8,0xd0,0xcb,0xcd,0x1e,0x1f,0x20,0x21,0x10};

#ifdef __vita__
#include "platform.h"
#else
static void show(void *ctx,const uint32_t *px,int w,int h){
    int n=getenv("STEP")?atoi(getenv("STEP")):50;
    if(g_frames!=1 && (n<=0 || g_frames%n))return;
    fprintf(stderr,"frame %d: %dx%d heap end %u MiB, %llu instructions\n",g_frames,w,h,hle_heap_top()>>20,(unsigned long long)cpu.icount);
    if(!getenv("DUMP")) return;
    char name[64]; snprintf(name,sizeof name,"frame%05d.ppm",g_frames);
    FILE *f=fopen(name,"wb"); if(!f)return;
    fprintf(f,"P6\n%d %d\n255\n",w,h);
    for(int i=0;i<w*h;i++){int j=compact&&w==640&&h==480?((i/w|1)*w+(i%w|1)):i;uint32_t c=px[j];fputc(c>>16,f);fputc(c>>8,f);fputc(c,f);}
    fclose(f);
}
void ctl_frame_hook(void){}
#endif
static int run_game(void){
    char file[512];
    snprintf(file,sizeof file,"%s/DATA/SaveData/KeyConfig.v4",g_root);
    FILE *kf=fopen(file,"rb");
    if(kf){
        unsigned tmp[9];
        if(fseek(kf,76,SEEK_SET)==0 && fread(tmp,4,9,kf)==9)
            for(int i=0;i<9;i++) if(tmp[i] && tmp[i]<256)keys[i]=tmp[i];
        fclose(kf);
    }
    fprintf(stderr,"[INPUT] P1 U=%02x D=%02x L=%02x R=%02x Cross=%02x Circle=%02x Square=%02x Triangle=%02x Start=%02x Select=01\n",
        keys[0],keys[1],keys[2],keys[3],keys[4],keys[5],keys[6],keys[7],keys[8]);
    snprintf(file,sizeof file,"%s/RBO_Ex3.exe",g_root);
    FILE *exe=fopen(file,"rb"); if(!exe)return 1;
    // Match the supplied Ex3 English v9 executable before using version-specific hooks.
    unsigned crc=~0u; unsigned char buf[4096];size_t total=0,n;
    while((n=fread(buf,1,sizeof buf,exe))){
        total+=n;
        for(size_t i=0;i<n;i++){crc^=buf[i]; for(int k=0;k<8;k++)crc=(crc>>1)^((crc&1)?0xedb88320u:0);}
    }
    fclose(exe);
    if(total!=671948 || ~crc!=0x3dbfcc81u)return 2;
    static const char *packs[]={"BG01.PAC","BG02.PAC","BGM.PAC","CG.PAC","DATA01.PAC",
        "DATA02.PAC","ETC.PAC","Ex1Disc.PAC","Ex2Disc.PAC","Ex3Disc.pac","SE.PAC","Update01.PAC"};
    for(unsigned i=0;i<sizeof packs/sizeof *packs;i++){
        char path[512];snprintf(path,sizeof path,"%s/DATA/%s",g_root,packs[i]);
        FILE *f=fopen(path,"rb");
        if(!f){fprintf(stderr,"Missing %s\n",path);return 5;}
        fclose(f);
    }
    g_host_present=show;
    cpu_init();hle_init();
    uint32_t entry=pe_load(file);
    rbo_install_hooks();
#ifdef RBO_NATIVE
    extern void init_blocks(void);
    extern void init_numeric_blocks(void);
    if(!plain_cpu){init_blocks();init_numeric_blocks();}
    fprintf(stderr,"[CPU] %s\n",plain_cpu?"interpreter fallback":"native blocks active");
#endif
    cpu.fs_base=0x100000;
    wr32(0x100000,0xffffffff);wr32(0x100004,MEM_SIZE-4096);wr32(0x100008,MEM_SIZE-0x100000);
    wr32(0x100018,0x100000);wr32(0x100030,0x101000);
    cpu.r[ESP]=MEM_SIZE-8192;wr32(cpu.r[ESP],EXIT_MAGIC);cpu.eip=entry;
    cpu_run(0xffffffff);
#ifdef CHECK_SPRITES
    fprintf(stderr,"[SPRITES] colors=%u rects=%u layers=%u\n",sprite_hits[0],sprite_hits[1],sprite_hits[2]);
#endif
    fprintf(stderr,"Stopped at frame %d. Peak guest address %u MiB\n",g_frames,hle_heap_top()>>20);
#ifdef RBO_NATIVE
    extern uint32_t rbo_slow_count;
    fprintf(stderr,"[CPU] instructions=%llu interpreted=%u\n",(unsigned long long)cpu.icount,rbo_slow_count);
#endif
    return 0;
}
#ifndef __vita__
int main(int argc,char **argv){
    if(argc<3)return 1;
    compact=!getenv("FULL");skip_video=!!getenv("SKIP");
    g_root=argv[1];g_max_frames=atoi(argv[2]);g_trace=getenv("TRACE")!=NULL;
    gmem=calloc(1,MEM_SIZE);
    if(!gmem)return 3;
    return run_game();
}
#else
int main(void){return vita_main(run_game);}
#endif

