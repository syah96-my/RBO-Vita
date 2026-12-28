#pragma once
#include <psp2/ctrl.h>
#include <psp2/display.h>
#include <psp2/audioout.h>
#include <psp2/power.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/io/stat.h>
#include <unistd.h>
#include <stdatomic.h>

unsigned int _newlib_heap_size_user=60u<<20;
int wide=1,gpu_ready=0;
unsigned video_frames, uploads, missed, texture_bytes, submissions;
int rbo_gpu_init(void);
unsigned int sceUserMainThreadStackSize=2u<<20;
#define ROOT "ux0:data/rbo"
static uint32_t *screen;
static int back;
int toggle_time, show_fps;
static void flip(void){
    SceDisplayFrameBuf f={sizeof f,screen+back*524288,960,SCE_DISPLAY_PIXELFORMAT_A8B8G8R8,960,544};
    sceDisplaySetFrameBuf(&f,SCE_DISPLAY_SETBUF_NEXTFRAME);
    sceDisplayWaitVblankStart();
    back^=1;
}
const uint8_t letters[][5]={
    {126,9,9,9,126},{127,73,73,73,54},{62,65,65,65,34},{127,65,65,34,28},
    {127,73,73,73,65},{127,9,9,9,1},{62,65,73,73,122},{127,8,8,8,127},
    {65,65,127,65,65},{32,64,65,63,1},{127,8,20,34,65},{127,64,64,64,64},
    {127,2,12,2,127},{127,4,8,16,127},{62,65,65,65,62},{127,9,9,9,6},
    {62,65,81,33,94},{127,9,25,41,70},{70,73,73,73,49},{1,1,127,1,1},
    {63,64,64,64,63},{31,32,64,32,31},{127,32,24,32,127},{99,20,8,20,99},
    {3,4,120,4,3},{97,81,73,69,67},{62,81,73,69,62},{0,66,127,64,0},
    {98,81,73,73,70},{34,65,73,73,54},{24,20,18,127,16},{39,69,69,69,57},
    {62,73,73,73,50},{1,113,9,5,3},{54,73,73,73,54},{38,73,73,73,62},
    {0,0,96,0,0},{64,32,8,4,2},{0,0,54,0,0},{8,8,8,8,8}
};
static void text_line(const char *s,int y,int size,uint32_t color){
    int x=(960-6*size*(int)strlen(s))/2;
    uint32_t *dst=screen+back*524288;
    for(;*s;s++,x+=6*size){
        int c=*s>='A'&&*s<='Z'?*s-'A':*s>='0'&&*s<='9'?26+*s-'0':*s=='.'?36:*s=='/'?37:*s==':'?38:*s=='-'?39:-1;
        if(c<0)continue;
        for(int j=0;j<7*size;j++)for(int i=0;i<5*size;i++)
            if(letters[c][i/size]&(1<<(j/size)))dst[(y+j)*960+x+i]=color;
    }
}
static void card(const char *status,const char *detail){
    uint32_t *p=screen+back*524288;
    for(int i=0;i<960*544;i++)p[i]=0xff241713;
    text_line("RBO - VITA 1.0.2",153,5,0xff9ddaff);
    text_line(status,257,4,0xffffffff);
    text_line(detail,330,3,0xffbec5d1);
    flip();
}
#include "diagnostics.h"
static void poll_pad(void);
static void show(void *ctx,const uint32_t *px,int w,int h){
    static int lastW,lastH,lastC,cols[726];
    static int notice;
    static int cleared;
    if(cleared<2){memset(screen+back*524288,0,2<<20);cleared++;}
    int movie=dshow_movie_active();
    if(movie){poll_pad();heartbeat();}
    int small=!movie && compact && w==640 && h==480;
    if(w<=0||h<=0)return;
    if(w!=lastW || h!=lastH || small!=lastC){
        for(int i=0;i<726;i++)cols[i]=(i*w/726)|small;
        lastW=w;lastH=h;lastC=small;
        if(g_frames>4)notice=45;
    }
    uint32_t *out=screen+back*524288+117;
    for(int j=0;j<544;j++,out+=960){
        const uint32_t *row=px+((j*h/544)|small)*w;
        for(int i=0;i<726;i++){
            uint32_t v=row[cols[i]];
            out[i]=(v&0xff00ff00u)|((v&255)<<16)|((v>>16)&255);
        }
    }
    if(notice>0){text_line(small?"COMPACT":"FULL",20,3,0xffffffff);notice--;}
    if(toggle_time>0){text_line(skip_video?"FRAME SKIP ON":"FRAME SKIP OFF",490,3,0xffffffff);toggle_time--;}
#ifdef PAD_TEST
    if(g_frames==10 || g_frames==280 || g_frames%200==0){
        char name[96];snprintf(name,sizeof name,ROOT "/test%05d.rgba",g_frames);
        FILE *snap=fopen(name,"wb");
        if(snap){fwrite(screen+back*524288,4,960*544,snap);fclose(snap);}
    }
#endif
    flip();
    video_frames++;
}
#include "padmap.h"
#include "touchbar.h"
int guide_page;
static void poll_pad(void){
    SceCtrlData p={0};
    if(sceCtrlPeekBufferPositive(0,&p,1)<=0)return;
#ifdef PAD_TEST
    p.buttons=0;p.lx=p.ly=128;
    if(g_frames>=40 && (g_frames<=130 || g_frames>=420) && g_frames<=945 && (g_frames-40)%45<6)p.buttons=SCE_CTRL_CROSS;
    if(g_frames==305)p.buttons=SCE_CTRL_DOWN;
    if(g_frames==365)p.buttons=SCE_CTRL_UP;
    if(g_frames>=955 && g_frames<962)p.buttons=SCE_CTRL_LEFT;
    if(g_frames>=990 && g_frames<996)p.buttons=SCE_CTRL_UP;
    if(g_frames>=1030 && (g_frames-1030)%45<6)p.buttons=SCE_CTRL_CROSS;
    static int map_start;
    if(!map_start && g_frames>1400 && strstr(last_asset,"Ex3Disc."))map_start=g_frames;
    if(map_start){
        int age=g_frames-map_start;
        if(age<250)p.buttons=(age>=145 && age<151)?SCE_CTRL_RIGHT:0;
        if(age>=760 && age<1690)p.buttons|=SCE_CTRL_RIGHT;
    }
#endif
    unsigned b=p.buttons;
    static MoveGuide guide;
    static int novice;
    if(loaded_job>=0){
        novice=loaded_job==6;
        if(!novice)guide.index=loaded_job;
        loaded_job=-1;
        close_bar();
    }
    if(!dshow_movie_active()){
        int down=!guide.open && guide.armed && p.rx>=65 && p.rx<=190 && p.ry>=210;
        int prior=guide.index;
        if(gpu_ready)guide_input(&guide,p.rx,p.ry);
        if(guide.index!=prior)novice=0;
        b=touch_controls(&guide,b,p.lx,p.ly,down,novice);
        guide_page=guide.open?guide.index+1:0;
    }else{
        close_bar();guide_page=guide.open=0;
        shortcut_input(&shortcut_pad,guide.index,0,&b);
        b=pad_directions(b,p.lx,p.ly);
    }
    if(b && b!=buttons){last_buttons=b;last_press_frame=g_frames;}
    buttons=b;
    pad_keys(b,keys);
}
#include "rest.h"
void ctl_frame_hook(void){
    static RestTimer rest;
    poll_pad();
    if(rest_frame(&rest,stage_active && !dshow_movie_active(),sceKernelGetProcessTimeWide()))
        rest_count++;
    heartbeat();
#ifdef RBO_LOG_TEST
    if(g_frames==35)gfault("diagnostic test only",MEM_SIZE);
#endif
}

// All workers finish before the renderer mutates its draw state or surfaces.
typedef void (*Band)(void*,size_t);
static _Atomic(Band) task;
static int go[2],done,workers;
static int paint(SceSize n,void *param){
    int id=*(int*)param;
    while(sceKernelWaitSema(go[id],1,NULL)>=0){
        Band work=atomic_load(&task);
        work(NULL,id);
        atomic_thread_fence(memory_order_release);
        sceKernelSignalSema(done,1);
    }
    return 0;
}
void vita_bands(Band work){
    atomic_store(&task,work);
    for(int i=0;i<workers;i++)sceKernelSignalSema(go[i],1);
    for(int i=workers;i<3;i++)work(NULL,i);
    if(workers)sceKernelWaitSema(done,workers,NULL);
    atomic_thread_fence(memory_order_acquire);
}
#include "movie_blit.h"
static const MoviePicture *opening_frame;
static uint32_t *opening_target;
static void opening_band(void *ctx,size_t id){
    (void)ctx;
    movie_band(opening_frame,opening_target,(int)id);
}
void vita_movie_poll(void){
    poll_pad();
    heartbeat();
}
void vita_movie_display(const MoviePicture *frame){
    static unsigned initialized;
    opening_frame=frame;
    opening_target=screen+back*524288;
    if(!(initialized&(1u<<back))){
        memset(opening_target,0,960*544*4);
        initialized|=1u<<back;
    }
    vita_bands(opening_band);
    flip();
    video_frames++;
}
int rbo_audio_pull(int16_t*,int);
static int sound(SceSize n,void *param){
    int port=sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM,1024,44100,SCE_AUDIO_OUT_MODE_STEREO);
    fprintf(stderr,"audio port %d\n",port);
    if(port<0)return port;
    int16_t pcm[2048];
    do{rbo_audio_pull(pcm,1024);}while(sceAudioOutOutput(port,pcm)>=0);
    sceAudioOutReleasePort(port);
    return 0;
}
static void start_workers(void){
    done=sceKernelCreateSema("rboDone",0,0,2,NULL);
    for(int i=0;i<2 && done>=0;i++){
        go[i]=sceKernelCreateSema("rboGo",0,0,1,NULL);
        int th=sceKernelCreateThread("rboDraw",paint,0x10000100,128*1024,0,0,NULL);
        if(go[i]<0||th<0||sceKernelStartThread(th,sizeof i,&i)<0)break;
        workers++;
    }
    int th=sceKernelCreateThread("rboAudio",sound,0x10000100,64*1024,0,0,NULL);
    if(th>=0 && sceKernelStartThread(th,0,NULL)>=0)g_audio_ring_on=1;
    fprintf(stderr,"workers %d sound thread %d\n",workers,g_audio_ring_on);
}
static int vita_main(int (*run)(void)){
    sceIoMkdir("ux0:data",0777);
    sceIoMkdir(ROOT,0777);
    g_root=ROOT;
    log_start();
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    scePowerSetArmClockFrequency(444);
    int fb=sceKernelAllocMemBlock("rboDisplay",SCE_KERNEL_MEMBLOCK_TYPE_USER_CDRAM_RW,4<<20,NULL);
    if(fb<0 || sceKernelGetMemBlockBase(fb,(void**)&screen)<0){
        fprintf(stderr,"[ERROR] display allocation failed block=%d\n",fb);return 4;
    }
    // A8B8G8R8 scanout uses R,G,B,A bytes on the little-endian Vita.
    // Draw into the existing back buffer and keep loading immediately.
    FILE *splash=fopen("app0:splash.rgba","rb");
    size_t pixels=splash?fread(screen+back*524288,4,960*544,splash):0;
    if(splash)fclose(splash);
    if(pixels==960*544 && log_ready)flip();
    else card("LOADING EX3",log_ready?"CROSS TO CONFIRM    CIRCLE TO GO BACK":"LOG UNAVAILABLE    CHECK FREE SPACE");
    int mem=sceKernelAllocMemBlock("rboGuest",SCE_KERNEL_MEMBLOCK_TYPE_USER_RW,MEM_SIZE,NULL);
    fprintf(stderr,"[BOOT] display=%d guest_block=%d guest_MiB=%u\n",fb,mem,MEM_SIZE>>20);
    int result=3;
    if(mem>=0 && sceKernelGetMemBlockBase(mem,(void**)&gmem)>=0){
        memset(gmem,0,MEM_SIZE);
        fprintf(stderr,"[BOOT] initializing GXM\n");
        gpu_ready=rbo_gpu_init();
        if(gpu_ready){
            touch_start();
            scePowerSetGpuClockFrequency(222);
            scePowerSetGpuXbarClockFrequency(166);
        }else compact=1;
        fprintf(stderr,"[BOOT] renderer=%s CPU=%d GPU=%d\n",gpu_ready?"GXM 960x544":"software",scePowerGetArmClockFrequency(),scePowerGetGpuClockFrequency());
        start_workers();
        result=run();
    }
    if(result){
        fprintf(stderr,"[ERROR] startup code=%d %s\n",result,
            result==1?"missing RBO_Ex3.exe":result==2?"wrong EX3 version":result==5?"missing game archive":"low memory");
        card(result==1?"RBO EX3 EXE MISSING":result==2?"EX3 VERSION MISMATCH":result==5?"MISSING GAME DATA":"LOW MEMORY",
             result==3?"CLOSE OTHER APPS AND TRY AGAIN":"COPY YOUR GAME TO UX0:DATA/RBO");
        for(;;){SceCtrlData pad={0};sceCtrlPeekBufferPositive(0,&pad,1);if(pad.buttons&SCE_CTRL_CIRCLE)break;sceDisplayWaitVblankStart();}
    }
    log_drain();
    fprintf(stderr,"[END] result=%d frame=%d\n",result,g_frames);
    sceKernelExitProcess(result);
    return result;
}
