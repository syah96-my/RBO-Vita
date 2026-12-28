#pragma once
#include <sys/stat.h>
#include <time.h>
#include <psp2/io/fcntl.h>
#include "player_job.h"
static int loaded_job=-1;
static int stage_active;
static unsigned rest_count;
extern unsigned archive_saved,archive_hits,archive_read;
static unsigned worst_us,worst_frame,stalls,worst_read,worst_saved;
static int worst_stage;
static char worst_file[96];
#define LOG_FILE ROOT "/vita.log"
#define OLD_FILE ROOT "/vita-previous.log"
#include "log_queue.h"
static atomic_int log_ready;
static int log_signal=-1;
static FILE *log_stream;
static unsigned stage_id;
extern unsigned load_reuses,load_busy;
static int write_logs(SceSize n,void *p){
    (void)n;(void)p;
    while(sceKernelWaitSema(log_signal,1,NULL)>=0){
        LogRecord *r=log_peek();
        if(!r)continue;
        uint64_t start=sceKernelGetProcessTimeWide();
        if(fwrite(r->text,1,r->size,log_stream)!=r->size)log_ready=0;
        last_write_us=(unsigned)(sceKernelGetProcessTimeWide()-start);
        log_complete();
    }
    return 0;
}
static void log_drain(void){
    /* Only on exit or a fatal error. */
    for(unsigned i=0;i<300 && atomic_load(&log_done)!=atomic_load(&log_sent);i++)
        sceKernelDelayThread(10000);
}
static char last_asset[96]="-";
static unsigned buttons,touch_count,touch_last;
static unsigned last_buttons;
static unsigned last_press_frame;
static unsigned int until_checkpoint;
extern uint32_t g_cur_ra;
extern int g_cur_th;

static void log_start(void){
    // Append across launches, even after a force-close. Rotate only at startup.
    struct stat st;
    if(stat(LOG_FILE,&st)==0 && st.st_size>=512*1024){
        remove(OLD_FILE);
        // If the rename fails, opening in append mode retains the original.
        rename(LOG_FILE,OLD_FILE);
    }
    FILE *check=fopen(LOG_FILE,"a");
    if(!check)return;
    fclose(check);
    FILE *f=freopen(LOG_FILE,"a",stderr);
    if(!f)return;
    setvbuf(f,NULL,_IONBF,0);
    time_t now=time(NULL);
    struct tm t={0};
    gmtime_r(&now,&t);
    log_ready=fprintf(f,"\n=== RBO - Vita 1.0.2 / RBOEX3001 / %04d-%02d-%02d %02d:%02d:%02d UTC ===\n",
        t.tm_year+1900,t.tm_mon+1,t.tm_mday,t.tm_hour,t.tm_min,t.tm_sec)>0;
    log_stream=f;
    if(!log_ready)return;
    log_signal=sceKernelCreateSema("rboLogs",0,0,LOG_SLOTS,NULL);
    if(log_signal<0)return;
    int th=sceKernelCreateThread("rboLogWriter",write_logs,0x10000100,64*1024,0,0,NULL);
    if(th<0 || sceKernelStartThread(th,0,NULL)<0){
        if(th>=0)sceKernelDeleteThread(th);
        sceKernelDeleteSema(log_signal);log_signal=-1;
    }
}

void vita_log_asset(const char *p){
    int job=player_job(p);
    if(job>=0)loaded_job=job;
    // Only keep the file name, never save data or a host directory path.
    const char *base=p;
    for(;*p;p++)if(*p=='/'||*p=='\\')base=p+1;
    unsigned i=0;
    for(;base[i] && i<sizeof last_asset-1;i++){
        unsigned char ch=base[i];
        last_asset[i]=ch>=32 && ch<127?ch:'?';
    }
    last_asset[i]=0;
    stage_active=stage_update(stage_active,last_asset);
    if(!stage_active)stage_id=0;
    else if(stage_script(last_asset))
        stage_id=!strcasecmp(last_asset,"arena50.fob")?50u:
                 (unsigned)((last_asset[5]-'0')*10+last_asset[6]-'0');
}

static void snapshot(const char *tag){
    LogRecord record={0};
    SceKernelFreeMemorySizeInfo free_mem={.size=sizeof free_mem};
    int available=sceKernelGetFreeMemorySize(&free_mem)<0?-1:free_mem.size_user/1024;
    unsigned ms=(unsigned)(sceKernelGetProcessTimeWide()/1000);
    log_add(&record,"[%s] ms=%u frame=%d guest_end=%uKiB free=%dKiB mode=%s skip=%d movie=%d "
        "EIP=%08x HLE=%s ret=%08x thread=%d held=%08x last=%08x@%u file=%s\n",
        tag,ms,g_frames,hle_heap_top()/1024,available,gpu_ready?(wide?"GXM-wide":"GXM-4x3"):(compact?"compact":"full"),skip_video,
        dshow_movie_active(),cpu.eip,hle_name(g_cur_idx),g_cur_ra,g_cur_th,
        buttons,last_buttons,last_press_frame,last_asset);
    if(worst_us){
        log_add(&record,"[PEAK] us=%u frame=%u over50ms=%u stage=%d file=%s read_KiB=%u cached_KiB=%u hits_total=%u rests_total=%u\n",
            worst_us,worst_frame,stalls,worst_stage,worst_file,worst_read>>10,worst_saved>>10,archive_hits,rest_count);
        worst_us=stalls=0;
    }
    static unsigned prior_taps;
    if(prior_taps!=touch_count){
        log_add(&record,"[SKILL] activations=%u last_row=%u last_slot=%u\n",touch_count,1+touch_last/4,1+touch_last%4);
        prior_taps=touch_count;
    }
    static unsigned prev_ms,prev_frame,prev_video,prev_uploads,prev_submit;
    if(prev_ms && ms!=prev_ms){
        unsigned fps=(g_frames-prev_frame)*10000u/(ms-prev_ms);
        unsigned shown=(video_frames-prev_video)*10000u/(ms-prev_ms);
        log_add(&record,"[RATE] game_fps=%u.%u display_fps=%u.%u uploads=%u draws=%u textures_KiB=%u missed_total=%u\n",
            fps/10,fps%10,shown/10,shown%10,uploads-prev_uploads,submissions-prev_submit,texture_bytes>>10,missed);
    }
#ifdef RBO_NATIVE
    extern unsigned rbo_slow_count,rbo_misses[],gpu_wait_us;
    static unsigned prev_slow,prev_wait;
    static uint64_t prev_count,prev_idle;
    uint64_t total=cpu.icount-prev_count;
    unsigned slow=rbo_slow_count-prev_slow;
    unsigned peak=0,pc=0;
    for(unsigned j=0;j<0x850;j++){
        if(rbo_misses[j]>peak){peak=rbo_misses[j];pc=0x401000+(j<<8);}
        rbo_misses[j]=0;
    }
    if(prev_ms && g_frames>prev_frame && total && total>=slow)
        log_add(&record,"[CPU] guest_per_frame=%u native_pct=%u wait_gpu_ms=%u idle_ms=%u fallback_pc=%08x\n",
            (unsigned)(total/(g_frames-prev_frame)),(unsigned)((total-slow)*100/total),
            (gpu_wait_us-prev_wait)/1000,(unsigned)((g_stat_idle_us-prev_idle)/1000),pc);
    // Time one frame in sixteen to keep the timer out of the hot loop.
    extern unsigned rbo_cpu_us,present_us;
    static unsigned was_cpu,was_present;
    unsigned samples=((g_frames+12)>>4)-((prev_frame+12)>>4);
    if(prev_ms && samples && g_frames>prev_frame){
        log_add(&record,"[TIME] frame_us=%u cpu_sample_us=%u samples=%u swap_us=%u\n",
            (ms-prev_ms)*1000u/(g_frames-prev_frame),(rbo_cpu_us-was_cpu)/samples,
            samples,(present_us-was_present)/(g_frames-prev_frame));
    }
    was_cpu=rbo_cpu_us;was_present=present_us;
    prev_count=cpu.icount;prev_slow=rbo_slow_count;prev_wait=gpu_wait_us;prev_idle=g_stat_idle_us;
#endif
    prev_ms=ms;prev_frame=g_frames;prev_video=video_frames;prev_uploads=uploads;prev_submit=submissions;
    log_add(&record,"[PORT] stage_id=%u last_log_us=%u skipped_logs=%u load_uses=%u load_busy=%u\n",
            stage_id,atomic_load(&last_write_us),log_skipped,load_reuses,load_busy);
    if(!strcmp(tag,"STOP")){
        if(fwrite(record.text,1,record.size,stderr)!=record.size)log_ready=0;
    }else if(log_ready && log_signal>=0 && log_push(&record)){
        if(sceKernelSignalSema(log_signal,1)<0)log_ready=0;
    }
    until_checkpoint=ms+3000;
}

static void heartbeat(void){
    static uint64_t last;
    static unsigned prior_read,prior_saved;
    uint64_t now=sceKernelGetProcessTimeWide();
    if(last){
        uint64_t dt=now-last;
        if(dt>=50000)stalls++;
        if(dt>worst_us){
            worst_us=dt>UINT32_MAX?UINT32_MAX:(unsigned)dt;
            worst_frame=g_frames;worst_stage=stage_active;
            worst_read=archive_read-prior_read;
            worst_saved=archive_saved-prior_saved;
            memcpy(worst_file,last_asset,sizeof worst_file);
        }
    }
    prior_read=archive_read;prior_saved=archive_saved;last=now;
    if(g_frames==1||g_frames==30||
       (int32_t)((uint32_t)(now/1000)-until_checkpoint)>=0)
        snapshot("PLAY");
}

_Noreturn void vita_fail(const char *file,const char *fn,int line){
    log_drain();
    fprintf(stderr,"[FATAL] %s:%d %s instructions=%llu\n",file,line,fn,(unsigned long long)cpu.icount);
    snapshot("STOP");
    fprintf(stderr,"EAX=%08x ECX=%08x EDX=%08x EBX=%08x ESP=%08x EBP=%08x ESI=%08x EDI=%08x\n",
        cpu.r[EAX],cpu.r[ECX],cpu.r[EDX],cpu.r[EBX],cpu.r[ESP],cpu.r[EBP],cpu.r[ESI],cpu.r[EDI]);
    if(fflush(stderr)!=0||ferror(stderr))log_ready=0;
    if(log_ready)sceIoSync("ux0:",0);
    if(screen){
        card("GAME STOPPED",log_ready?"SEND UX0:DATA/RBO/VITA.LOG    CIRCLE TO EXIT":"LOG WRITE FAILED    CIRCLE TO EXIT");
        // Do not dismiss the report if Circle was down when the fault occurred.
        int up=0;
        for(;;){
            SceCtrlData p={0};
            if(sceCtrlPeekBufferPositive(0,&p,1)>0){
                if(!(p.buttons&SCE_CTRL_CIRCLE))up=1;
                else if(up)break;
            }
            sceDisplayWaitVblankStart();
        }
    }
    sceKernelExitProcess(1);
    for(;;)sceKernelDelayThread(1000000);
}
