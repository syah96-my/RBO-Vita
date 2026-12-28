/* Included in the D3D7 translation unit. EX3 renders sprites to surface 1
 * and copies it to the primary at the end of each frame. Keep the device
 * tests and any other CPU-readable surfaces on the software path. */
#include "../v2/vita2d.h"
#include <psp2/ctrl.h>
#include "../skillbar.h"
#include <psp2/kernel/processmgr.h>
unsigned gpu_wait_us,present_us;
extern int wide, gpu_ready;
extern unsigned video_frames, uploads, missed, texture_bytes, submissions;
extern int dshow_movie_active(void);

enum { SLOT_COUNT=128, CACHE_LIMIT=64<<20 };
typedef struct {
    vita2d_texture *image;
    unsigned stamp, last, bytes;
    int w,h;
} ImageSlot;
static ImageSlot images[SLOT_COUNT];
/* A hint only. Stamps invalidate entries when surfaces change or slots
   are recycled. Collisions fall back to the original full lookup. */
static ImageSlot *by_stamp[256];
static unsigned serial, epoch;
static int drawing, fullscreen;
static vita2d_texture_vertex *pending;
static vita2d_texture *bound;
static unsigned count, tint;
static int additive;
static vita2d_texture *labels;
extern int toggle_time;

static vita2d_texture *shortcuts;
extern int bar_display(int *,int *);
static int load_shortcuts(void){
    const unsigned height=2*BAR_ROWS*BAR_H+24,bytes=BAR_W*height*4;
    FILE *f=fopen("app0:skills.bgra","rb");
    if(!f)return 0;
    shortcuts=vita2d_create_empty_texture_format(BAR_W,height,SCE_GXM_TEXTURE_FORMAT_A8R8G8B8);
    if(shortcuts && fread(vita2d_texture_get_datap(shortcuts),1,bytes,f)!=bytes){
        vita2d_free_texture(shortcuts);shortcuts=NULL;
    }
    fclose(f);return shortcuts!=NULL;
}
int bar_ready(void){return shortcuts!=NULL;}
static void draw_shortcuts(void){
    int pressed,left;
    int row=bar_display(&pressed,&left);
    if(row<0 || !shortcuts || vita2d_pool_free_space()<4096)return;
    BarLayout l=bar_layout(fullscreen);
    int source=(row+(fullscreen?0:BAR_ROWS))*BAR_H;
    vita2d_draw_texture_part(shortcuts,l.x,BAR_Y,0,source,l.w,BAR_H);
    vita2d_draw_texture_part(shortcuts,l.x+2,BAR_Y+6,left?24:0,2*BAR_ROWS*BAR_H,24,24);
    if(pressed){
        int x=l.x+l.head+(pressed-1)*l.slot;
        vita2d_draw_rectangle(x+2,BAR_Y+BAR_H-4,l.slot-4,4,0xffdbee63);
        vita2d_draw_rectangle(x+2,BAR_Y+1,l.slot-4,BAR_H-5,0x38faffbb);
    }
}
int rbo_gpu_init(void){
    if(!vita2d_init_advanced(1<<20))return 0;
    vita2d_set_clear_color(0xff000000);
    FILE *file=fopen("app0:labels.bgra","rb");
    if(file){
        size_t bytes=320*432*4;
        unsigned char *data=malloc(bytes);
        if(data && fread(data,1,bytes,file)==bytes){
            labels=vita2d_create_empty_texture_format(320,432,SCE_GXM_TEXTURE_FORMAT_A8R8G8B8);
            if(labels)memcpy(vita2d_texture_get_datap(labels),data,bytes);
        }
        free(data);fclose(file);
    }
    fprintf(stderr,"[GXM] menu=%s\n",labels?"large English":"original");
    fprintf(stderr,"[GXM] skill bar=%d\n",load_shortcuts());
    return 1;
}
static ImageSlot *oldest_image(void){
    ImageSlot *old=NULL;
    for(int i=0;i<SLOT_COUNT;i++){
        ImageSlot *p=images+i;
        if(p->image && p->last!=epoch && (!old||p->last<old->last))old=p;
    }
    return old;
}
static void release_image(ImageSlot *p){
    vita2d_free_texture(p->image);
    texture_bytes-=p->bytes;
    memset(p,0,sizeof *p);
}
static vita2d_texture *image_for(Surf *s){
    int w=s->w,h=s->h,stride=(w+7)&~7;
    if(w<=0||h<=0||w>4096||h>4096)return NULL;
    ImageSlot *hint=by_stamp[s->ggen&255];
    if(s->ggen && hint && hint->stamp==s->ggen && hint->image){
        hint->last=epoch;
        return hint->image;
    }
    ImageSlot *slot=NULL,*recycle=NULL;
    for(int i=0;i<SLOT_COUNT;i++){
        ImageSlot *p=images+i;
        if(!p->image){if(!slot)slot=p;continue;}
        if(s->ggen && p->stamp==s->ggen){by_stamp[s->ggen&255]=p;p->last=epoch;return p->image;}
        if(p->last!=epoch && p->w==w && p->h==h &&
           (!recycle||p->last<recycle->last))recycle=p;
    }
    unsigned bytes=(stride*h*4+262143u)&~262143u;
    if(recycle && (!slot || texture_bytes+bytes>CACHE_LIMIT || epoch-recycle->last>60)){
        slot=recycle;
    }else{
        while(!slot||texture_bytes+bytes>CACHE_LIMIT){
            ImageSlot *old=oldest_image();
            if(!old)return NULL;
            release_image(old);
            slot=old;
        }
        while(!(slot->image=vita2d_create_empty_texture_format(w,h,SCE_GXM_TEXTURE_FORMAT_A8R8G8B8))){
            ImageSlot *old=oldest_image();
            if(!old)return NULL;
            release_image(old);
        }
        slot->w=w;slot->h=h;slot->bytes=bytes;
        texture_bytes+=bytes;
        vita2d_texture_set_filters(slot->image,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR);
    }
    uint32_t *dst=vita2d_texture_get_datap(slot->image);
    if(s->bpp==32 && s->rmask==0xff0000 && s->gmask==0xff00 && s->bmask==255 &&
       s->amask==0xff000000 && s->pitch==stride*4 && !rc.use_key){
        memcpy(dst,gmem+s->pix,stride*h*4);
    }else{
        const Fmt *f=fmt_of(s);
        for(int y=0;y<h;y++)for(int x=0;x<w;x++){
            uint32_t px=raw_px(s,x,y);
            dst[y*stride+x]=(rc.use_key && px>=s->ck_lo && px<=s->ck_hi)?0:to_argb_f(f,px);
        }
    }
    slot->last=epoch;
    slot->stamp=s->ggen=++serial;
    by_stamp[serial&255]=slot;
    uploads++;
    return slot->image;
}
static inline unsigned abgr(unsigned c){
    return (c&0xff00ff00u)|((c>>16)&255)|((c&255)<<16);
}
static void submit_sprites(void){
    if(!count)return;
    if(additive)vita2d_set_blend_mode_add(1);
    vita2d_draw_array_textured(bound,SCE_GXM_PRIMITIVE_TRIANGLES,pending,count,tint);
    if(additive)vita2d_set_blend_mode_add(0);
    submissions++;count=0;
}
// Match only the five EX3 title quads by destination AND sprite atlas UV.
// The game still handles input, transitions and which option is selected.
static int title_text(void){
    if(!labels || !rc.tex_on || ntris!=2 || rc.tw!=1024 || rc.th!=1024)return 0;
    const Vtx *v=&tris[0].a;
    if(v->x!=216 || v->y<240 || v->y>368)return 0;
    int row=((int)v->y-240)/32;
    static const int uv_y[5]={448,448,480,368,240};
    if(v->y!=240+32*row || v->u*1024!=(row==0?208:0) || v->v*1024!=uv_y[row])return 0;
    submit_sprites();
    int selected=(v->col&255)>192;
    unsigned alpha=v->col>>24;
    if(!selected){alpha=alpha*5/4;if(alpha>255)alpha=255;}
    vita2d_draw_texture_tint_part(labels,320,272+row*36,0,(row+5*selected)*36,320,36,
        (alpha<<24)|0xffffff);
    submissions++;
    return 1;
}
static inline vita2d_texture_vertex *reserve_sprites(unsigned n,unsigned c,int add){
    vita2d_texture *tx=image_for(surf_of(D.tex[0]));
    if(!tx){missed++;return NULL;}
    if(count && (bound!=tx||tint!=c||additive!=add||count+n>65535))submit_sprites();
    vita2d_texture_vertex *sprite=vita2d_pool_memalign(n*sizeof(*sprite),4);
    if(count && sprite!=pending+count)submit_sprites();
    if(!count){pending=sprite;bound=tx;tint=c;additive=add;}
    return sprite;
}
#include "strip.h"
/* A normal EX3 sprite only needs four coordinate conversions. Bypass
   the software vertex buffer and both intermediate triangle records. */
static int draw_strip(uint32_t vp,uint32_t idxp){
    if(!drawing || !rc.tex_on || D.rs[22]!=1 || D.vpx || D.vpy ||
       D.vpw!=640 || D.vph!=480)return 0;
    if(rc.blend && rc.sf==1 && rc.df==2)return 1;
    StripPoint p[4];
    int winding=strip_quad(p,vp,idxp);
    if(!winding)return 0;
    if(labels && rc.tw==1024 && rc.th==1024 && p[0].x==216)return 0;
    unsigned color=rd32(vp+16);
    if(rc.blend && rc.sf==5 && rc.aop==4 && !(color>>24))return 0;
    if(vita2d_pool_free_space()<1144){missed++;return 1;}
    vita2d_texture_vertex *dest=reserve_sprites(6,abgr(color),rc.blend && rc.sf==5 && rc.df==2);
    if(!dest)return 1;
    const float sx=fullscreen?1.5f:726.f/640,offset=fullscreen?0:117;
    vita2d_texture_vertex v[4];
    #pragma GCC unroll 4
    for(int i=0;i<4;i++){
        float uv[2];
        memcpy(uv,gmem+vp+32*i+24,8);
        v[i]=(vita2d_texture_vertex){p[i].x*sx+offset,p[i].y*(544.f/480),.5f,uv[0],uv[1]};
    }
    dest[0]=v[0];dest[3]=v[2];
    if(winding>0){
        dest[1]=v[1];dest[2]=v[2];dest[4]=v[1];dest[5]=v[3];
    }else{
        dest[1]=v[2];dest[2]=v[1];dest[4]=v[3];dest[5]=v[1];
    }
    count+=6;
    return 1;
}
static void rbo_draw_batch(void){
    if(!drawing){
        // Never recycle the previous frame's textures or vertices in flight.
        unsigned before=(unsigned)sceKernelGetProcessTimeWide();
        vita2d_wait_rendering_done();
        gpu_wait_us+=(unsigned)sceKernelGetProcessTimeWide()-before;
        epoch++;fullscreen=wide;
        vita2d_start_drawing();
        vita2d_clear_screen();
        drawing=1;
    }
    if(!ntris || (rc.blend && rc.sf==1 && rc.df==2))return;
    if(ntris>21845 || vita2d_pool_free_space()<ntris*60+1024){missed++;return;}
    if(rc.blend && rc.sf==5 && rc.aop==4 && tris[0].flat && ntris==2 &&
       tris[1].flat && !(tris[0].a.col>>24) && !(tris[1].a.col>>24))return;
    if(title_text())return;
    float sx=fullscreen?1.5f:726.f/640, offset=fullscreen?0:117;
    int add=rc.blend && rc.sf==5 && rc.df==2;
    unsigned c=abgr(tris[0].a.col);
    vita2d_color_vertex *solid=NULL;
    vita2d_texture_vertex *sprite=NULL;
    if(rc.tex_on){
        sprite=reserve_sprites(3*ntris,c,add);
        if(!sprite)return;
    }else{
        submit_sprites();
        solid=vita2d_pool_memalign(ntris*3*sizeof(*solid),4);
    }
    for(size_t i=0;i<ntris;i++){
        const Vtx *v[3]={&tris[i].a,&tris[i].b,&tris[i].c};
        for(int j=0;j<3;j++){
            float x=v[j]->x*sx+offset,y=v[j]->y*(544.f/480);
            if(sprite)*sprite++=(vita2d_texture_vertex){x,y,.5f,v[j]->u,v[j]->v};
            else solid[3*i+j]=(vita2d_color_vertex){x,y,.5f,abgr(v[j]->col)};
        }
    }
    if(sprite)count+=3*ntris;
    else{
        if(add)vita2d_set_blend_mode_add(1);
        vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLES,solid,ntris*3);
        if(add)vita2d_set_blend_mode_add(0);
        submissions++;
    }
}
// Read the submitted frame rate from the Vita's monotonic timer. One
// batch for the whole counter, independent of the game's own FPS field.
static void frame_meter(void){
    extern const uint8_t letters[][5];
    extern int show_fps;
    static unsigned start,base,rate;
    unsigned now=(unsigned)sceKernelGetProcessTimeWide();
    if(!start){start=now;base=video_frames;}
    if(now-start>=1000000u){
        rate=(unsigned)(((uint64_t)(video_frames-base)*1000000+(now-start)/2)/(now-start));
        start=now;base=video_frames;
    }
    if(!show_fps || vita2d_pool_free_space()<22000)return;
    if(rate>99)rate=99;
    const unsigned glyphs[]={26+rate/10,26+rate%10,5,15,18};
    int left=fullscreen?0:117;
    vita2d_draw_rectangle(left,0,116,20,0xee231c15);
    vita2d_color_vertex *v=vita2d_pool_memalign(5*5*7*6*sizeof(*v),4);
    unsigned n=0;
    for(int i=0;i<5;i++)for(int j=0;j<5;j++)for(int k=0;k<7;k++){
        if(!(letters[glyphs[i]][j]&(1<<k)))continue;
        float x=left+24+12*i+2*j+(i>=2?8:0),y=3+2*k;
        static const int dx[]={0,2,0,2,2,0},dy[]={0,0,2,0,2,2};
        for(int q=0;q<6;q++)v[n++]=(vita2d_color_vertex){x+dx[q],y+dy[q],.5f,i<2?0xff9bf7ff:0xffffffff};
    }
    vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLES,v,n);
}
/* The first batch has already waited for the prior GPU frame.
   Only one page occupies texture memory, and only after first use. */
extern int guide_page;
static void draw_guide(void){
    static vita2d_texture *sheet;
    static int loaded;
    const int bytes=800*448*4;
    if(-guide_page==loaded)return;
    if(guide_page!=loaded){
        if(!sheet)sheet=vita2d_create_empty_texture_format(800,448,SCE_GXM_TEXTURE_FORMAT_A8R8G8B8);
        FILE *f=sheet?fopen("app0:guide.bgra","rb"):NULL;
        int ok=f && !fseek(f,(guide_page-1)*bytes,SEEK_SET) &&
            fread(vita2d_texture_get_datap(sheet),1,bytes,f)==bytes;
        if(f)fclose(f);
        fprintf(stderr,"[GUIDE] page=%d loaded=%d\n",guide_page,ok);
        loaded=ok?guide_page:-guide_page;
        if(!ok)return;
    }
    vita2d_draw_texture(sheet,80,48);
}
int rbo_gpu_present(void){
    if(!drawing)return 0;
    submit_sprites();
    if(!fullscreen){
        vita2d_draw_rectangle(0,0,117,544,0xff000000);
        vita2d_draw_rectangle(843,0,117,544,0xff000000);
    }
    if(toggle_time>0 && labels){
        vita2d_draw_texture_part(labels,320,492,0,(10+skip_video)*36,320,36);
        toggle_time--;
    }
    frame_meter();
    if(!dshow_movie_active()){
        if(guide_page)draw_guide();
        else if(!toggle_time)draw_shortcuts();
    }
    vita2d_end_drawing();
    drawing=0;
    if(dshow_movie_active())return 1;
    unsigned started=(unsigned)sceKernelGetProcessTimeWide();
    vita2d_swap_buffers();
    present_us+=(unsigned)sceKernelGetProcessTimeWide()-started;
    video_frames++;
#ifdef PAD_TEST
    if(g_frames==10 || g_frames==280 || g_frames==350 || g_frames%200==0){
        vita2d_wait_rendering_done();
        char file[80];snprintf(file,sizeof file,"ux0:data/rbo/test%05d.rgba",g_frames);
        FILE *f=fopen(file,"wb");
        if(f){uint32_t *buf=malloc(960*544*4);if(buf){memcpy(buf,vita2d_get_current_fb(),960*544*4);fwrite(buf,4,960*544,f);free(buf);}fclose(f);}
    }
#endif
    return 1;
}
