#pragma once
/* Included by the movie player after Movie and mv have been defined.
   Only the producer touches the MPEG video decoder while it is running.
   The game thread owns the clock, input, audio decoder and display. */
#include <stdatomic.h>
#include "movie_blit.h"
#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#endif
enum { MOVIE_SLOTS=4 };
typedef struct {
    MoviePicture *slots;
    plm_t *decoder;
    _Atomic unsigned head,tail,stop,eof,due;
    unsigned output,late,empty,started;
    double rate;
    int thread,active;
} MoviePipe;
static MoviePipe pipe_movie;
extern void vita_movie_display(const MoviePicture *p);
extern void vita_movie_poll(void);

/* Only disposable B pictures can be omitted, and only once their display
   interval has already passed. Reference pictures must always decode. */
static int skip_b;
int rbo_movie_late_b(void){return skip_b;}
static int movie_worker(SceSize size,void *arg){
    (void)size;(void)arg;
    MoviePipe *q=&pipe_movie;
    unsigned head=0,index=0;
    while(!atomic_load(&q->stop)){
        if(head-atomic_load_explicit(&q->tail,memory_order_acquire)>=MOVIE_SLOTS){
            sceKernelDelayThread(1500);
            continue;
        }
        skip_b=index<atomic_load_explicit(&q->due,memory_order_relaxed);
        plm_frame_t *f=plm_decode_video(q->decoder);
        skip_b=0;
        if(!f)break;
        unsigned id=index++;
        if(id<atomic_load_explicit(&q->due,memory_order_relaxed))continue;
        if(f->width!=640 || f->height!=480 || f->y.width!=640 ||
           f->cb.width!=320 || f->cr.width!=320)break;
        MoviePicture *dst=q->slots+head%MOVIE_SLOTS;
        dst->index=id;
        memcpy(dst->y,f->y.data,sizeof dst->y);
        memcpy(dst->cb,f->cb.data,sizeof dst->cb);
        memcpy(dst->cr,f->cr.data,sizeof dst->cr);
        atomic_store_explicit(&q->head,++head,memory_order_release);
    }
    atomic_store(&q->eof,1);
    return 0;
}
static void movie_pipe_stop(void){
    MoviePipe *q=&pipe_movie;
    if(!q->active)return;
    atomic_store(&q->stop,1);
    sceKernelWaitThreadEnd(q->thread,NULL,NULL);
    sceKernelDeleteThread(q->thread);
    free(q->slots);q->slots=NULL;q->active=0;
    fprintf(stderr,"[Opening] shown=%u late=%u empty_polls=%u time=%.3f\n",
            q->output,q->late,q->empty,mv.played);
}
static void movie_pipe_begin(void){
    MoviePipe *q=&pipe_movie;
    if(q->active || mv.w!=640 || mv.h!=480 || mv.rate!=0 || !layer1_audio)return;
    double hz=plm_get_framerate(mv.plm);
    if(!(hz>=29.9 && hz<=30.1))return;
    q->slots=malloc(MOVIE_SLOTS*sizeof(MoviePicture));
    if(!q->slots)return;
    q->rate=hz;q->decoder=mv.plm;
    q->output=q->late=q->empty=q->started=0;
    atomic_store(&q->head,0);atomic_store(&q->tail,0);
    atomic_store(&q->due,0);atomic_store(&q->eof,0);atomic_store(&q->stop,0);
    q->thread=sceKernelCreateThread("rboMovie",movie_worker,0x10000100,128*1024,0,0,NULL);
    if(q->thread<0 || sceKernelStartThread(q->thread,0,NULL)<0){
        if(q->thread>=0)sceKernelDeleteThread(q->thread);
        free(q->slots);q->slots=NULL;
        return;
    }
    q->active=1;
    fprintf(stderr,"[Opening] decoder worker %.3f fps, %d slots\n",hz,MOVIE_SLOTS);
}
static void movie_pipe_pump(void){
    MoviePipe *q=&pipe_movie;
    uint64_t now=hle_now_us();
    if(mv.last_us && now>=mv.last_us && now-mv.last_us<2000)return;
    vita_movie_poll();
    unsigned tail=atomic_load_explicit(&q->tail,memory_order_relaxed);
    unsigned eof=atomic_load(&q->eof);
    unsigned head=atomic_load_explicit(&q->head,memory_order_acquire);
    if(!q->started){
        mv.last_us=now;
        if(head<3 && !eof){ds_tick();return;}
        ds_tick();
        movie_audio_pump(layer1_audio,0.10,(float)mv.gain,dx_movie_audio_push);
        mv.last_us=now=hle_now_us();q->started=1;
    }
    if(mv.last_us && now>mv.last_us){
        uint64_t dt=now-mv.last_us;
        /* Ignore long suspend gaps instead of advancing through the film. */
        if(dt<500000)mv.played+=dt/1000000.0;
    }
    mv.last_us=now;
    unsigned due=(unsigned)(mv.played*q->rate);
    atomic_store_explicit(&q->due,due,memory_order_relaxed);
    movie_audio_pump(layer1_audio,mv.played+0.10,(float)mv.gain,dx_movie_audio_push);
    ds_tick();
    if(tail<head && q->slots[tail%MOVIE_SLOTS].index<=due){
        while(tail+1<head && q->slots[(tail+1)%MOVIE_SLOTS].index<=due)tail++;
        MoviePicture *f=q->slots+tail%MOVIE_SLOTS;
        q->late+=f->index-(unsigned)mv.frames;
        mv.frames=(int)f->index+1;
        vita_movie_display(f);
        q->output++;
        atomic_store_explicit(&q->tail,tail+1,memory_order_release);
    }else if(tail==head && !eof)q->empty++;
    if((eof && tail==head && due>=(unsigned)mv.frames) ||
       (mv.duration>0 && mv.played>mv.duration+3.0) || mv.played>900.0){
        movie_pipe_stop();
        mv.ended=1;mv.ev_pending=1;
        if(mv.notify_hwnd)win_post_message(mv.notify_hwnd,mv.notify_msg,0,mv.notify_lparam);
    }
}
