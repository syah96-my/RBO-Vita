"""Apply the Vita opening player to the pinned upstream generator output."""
def patch_movie(core):
    path=core/'dshow.c'
    s=path.read_text(encoding='utf-8')
    def edit(original,replacement):
        nonlocal s
        assert s.count(original)==1,original
        s=s.replace(original,replacement)
    edit('static Movie mv = { .gain = 1.0 };','''static Movie mv = { .gain = 1.0 };
#if defined(__vita__) && defined(RBO_MOVIE_LAYER1)
#define VITA_MOVIE_PIPE
#include "../movie_queue.h"
#endif''')
    edit('static void movie_close(void){','''static void movie_close(void){
#ifdef VITA_MOVIE_PIPE
    movie_pipe_stop();
#endif''')
    edit('    if(!mv.open||!mv.running||mv.paused||mv.ended) return;','''    if(!mv.open||!mv.running||mv.paused||mv.ended) return;
#ifdef VITA_MOVIE_PIPE
    if(pipe_movie.active){movie_pipe_pump();return;}
#endif''')
    edit('static double movie_time(void){ return mv.plm?plm_get_time(mv.plm):0.0; }','''static double movie_time(void){
#ifdef VITA_MOVIE_PIPE
    if(pipe_movie.active)return mv.played;
#endif
    return mv.plm?plm_get_time(mv.plm):0.0;
}
static double movie_hz(void){
#ifdef VITA_MOVIE_PIPE
    if(pipe_movie.active)return pipe_movie.rate;
#endif
    return plm_get_framerate(mv.plm);
}''')
    edit('mv.open?1.0/plm_get_framerate(mv.plm):0.0','mv.open?1.0/movie_hz():0.0')
    edit('        if(mv.paused) mv.paused=0; else if(!mv.running){ mv.running=1; mv.last_us=0; mv.ended=0; mv.played=0; mv.frames=0; }','''        if(mv.paused){mv.paused=0;mv.last_us=0;}
        else if(!mv.running){
            mv.running=1; mv.last_us=0; mv.ended=0; mv.played=0; mv.frames=0;
#ifdef VITA_MOVIE_PIPE
            movie_pipe_begin();
#endif
        }''')
    edit('    if(mv.open){ mv.running=0; mv.paused=0; mv.last_us=0;','''    if(mv.open){
#ifdef VITA_MOVIE_PIPE
        if(pipe_movie.active){
            movie_pipe_stop();
            plm_rewind(mv.plm); movie_audio_rewind(layer1_audio);
        }
#endif
        mv.running=0; mv.paused=0; mv.last_us=0;''')
    edit('static void movie_rewind(void){','''static void movie_rewind(void){
#ifdef VITA_MOVIE_PIPE
    movie_pipe_stop();
#endif''')
    edit('mv.rs_pos=0; dx_movie_audio_clear();','''mv.rs_pos=0; dx_movie_audio_clear();
#ifdef VITA_MOVIE_PIPE
    if(mv.running)movie_pipe_begin();
#endif''')
    path.write_text(s,encoding='utf-8')
    path=core/'pl_mpeg.h'
    s=path.read_text(encoding='utf-8')
    edit('// Forward full_px, f_code','''#if defined(__vita__) && defined(RBO_MOVIE_LAYER1)
    extern int rbo_movie_late_b(void);
    if(self->picture_type==PLM_VIDEO_PICTURE_TYPE_B && rbo_movie_late_b()){
        /* Let the normal picture search advance to the next header.
           The caller discards this expired B output without reading it. */
        self->start_code=-1;
        return;
    }
#endif
    // Forward full_px, f_code''')
    path.write_text(s,encoding='utf-8')
    path=core/'movie_audio.c'
    s=path.read_text(encoding='utf-8')
    edit('        int count = (int)ceil','''        /* Native-rate stereo already has the correct sample spacing.
           Avoid double precision interpolation for every sample. */
        if(info.hz==44100 && info.channels==2){
            if(gain!=1.0f)for(int i=0;i<2*n;i++)pcm[i]*=gain;
            sink(pcm,n);
            a->position+=(double)n/info.hz;
            continue;
        }
        int count = (int)ceil''')
    path.write_text(s,encoding='utf-8')
