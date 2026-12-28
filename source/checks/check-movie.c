/* Windows host test with the user's local opening.mpg. The test decodes
   in memory and reports counters. No guest code, media or saves are written.
   Build in source/ after generation with a native Clang compiler
   clang -O2 -fwrapv -I. -Icore checks/check-movie.c core/movie_audio.c -o check-movie.exe
   Run check-movie.exe with the full path to DATA/Movie/opening.mpg. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
#include <string.h>
#include <math.h>
#include "movie_audio.h"
#define __vita__ 1
#define RBO_MOVIE_LAYER1 1
#define PL_MPEG_IMPLEMENTATION
#include "pl_mpeg.h"
#undef __vita__
typedef unsigned SceSize;
static int (*worker)(SceSize,void *);
static HANDLE thread;
static DWORD WINAPI launch(LPVOID arg){return worker(0,NULL);}
int sceKernelCreateThread(char *name,int (*fn)(SceSize,void*),int a,int b,int c,int d,void *p){worker=fn;return 1;}
int sceKernelStartThread(int id,int n,void *data){thread=CreateThread(NULL,0,launch,NULL,0,NULL);return thread?0:-1;}
int sceKernelDeleteThread(int id){return CloseHandle(thread);}
int sceKernelWaitThreadEnd(int id,void *a,void *b){assert(WaitForSingleObject(thread,10000)==0);return 0;}
void sceKernelDelayThread(int n){SwitchToThread();}
static struct {int w,h,rate,frames,ended,ev_pending,notify_hwnd,notify_msg,notify_lparam;uint64_t last_us;plm_t *plm;double played,gain,duration;}mv;
static MovieAudio *layer1_audio;
static uint64_t clockus=10000000;
static unsigned samples=0,total=0,hashes[4000],shown=0;
static uint64_t hle_now_us(void){return clockus;}
static void ds_tick(void){}
static void dx_movie_audio_push(const float *s,int n){samples+=n;}
static void win_post_message(int a,int b,int c,int d){}
#include "movie_queue.h"
void vita_movie_poll(void){}
static unsigned picture_hash(const unsigned char *y,const unsigned char *u,const unsigned char *v){
 unsigned hash=0;
 for(unsigned i=0;i<76800;i+=17) hash=hash*127+y[i]*71+y[76800+i]*73+y[153600+i]*79+y[230400+i]*83+u[i]*89+v[i]*97;
 return hash;
}
void vita_movie_display(const MoviePicture *p){
 assert(p->index<total);
 assert(hashes[p->index]==picture_hash(p->y[0],p->cb[0],p->cr[0]));
 shown++;
}
static void open_file(const char *path){
 memset(&mv,0,sizeof mv);
 mv.plm=plm_create_with_filename(path);
 assert(mv.plm);assert(plm_probe(mv.plm,5000*1024) || plm_has_headers(mv.plm));
 mv.w=plm_get_width(mv.plm);mv.h=plm_get_height(mv.plm);mv.duration=plm_get_duration(mv.plm);mv.rate=plm_get_samplerate(mv.plm);
 mv.gain=1;plm_set_audio_enabled(mv.plm,0);
 layer1_audio=movie_audio_open(path);assert(layer1_audio);
}
static void close_file(void){movie_pipe_stop();movie_audio_close(layer1_audio);plm_destroy(mv.plm);}
int main(int argc,char **argv){
 if(argc!=2)return 2;
 open_file(argv[1]);
 plm_frame_t *f;
 while((f=plm_decode_video(mv.plm))!=NULL){assert(total<4000);hashes[total++]=picture_hash(f->y.data,f->cb.data,f->cr.data);}
 fprintf(stderr,"Reference frames %u duration %.3f\n",total,mv.duration);
 close_file();
 for(int test=0;test<3;test++){
   open_file(argv[1]);samples=shown=0;movie_pipe_begin();assert(pipe_movie.active);
   int n=0;
   while(!mv.ended && n<60000){
     if(test!=2)while(!atomic_load(&pipe_movie.eof) && atomic_load(&pipe_movie.head)-atomic_load(&pipe_movie.tail)<3)SwitchToThread();
     clockus+=test==1 && n%77==45?190000:4000;
     movie_pipe_pump();
     ++n;
     if(test==2 && n==30)break;
   }
   fprintf(stderr,"Mode %d shown %u samples %u end %d n %d\n",test,shown,samples,mv.ended,n);
   if(test<2){assert(mv.ended && mv.ev_pending && mv.played>95 && mv.played<98);assert(samples>4000000);}
   if(!test)assert(total==shown);
   if(test==1)assert(shown<total && shown>1200);
   close_file();
 }
 puts("PASS");
}
