"""Create a Vita build tree from a pinned Android/iOS interpreter checkout."""
from pathlib import Path
import subprocess,sys
rev='6a65d4264bc8560e0a2b41e1ba43126e5454e825'
repo=Path(sys.argv[1] if len(sys.argv)>1 else 'android')
if not repo.exists():
    subprocess.run(['git','init','-q',str(repo)],check=True)
    git=['git','-C',str(repo)]
    subprocess.run(git+['sparse-checkout','init','--no-cone'],check=True)
    subprocess.run(git+['sparse-checkout','set','--no-cone','/RBOFFios_project/*.h','/RBOFFios_project/*.c',
                    '/Android/vulkan/native/movie_audio.c','/Android/vulkan/native/movie_audio.h',
                    '/Android/vulkan/vendor/minimp3/minimp3.h'],check=True)
    subprocess.run(git+['remote','add','origin','https://github.com/nightmoon-kill/RBO-Android-Ports.git'],check=True)
    subprocess.run(git+['config','remote.origin.promisor','true'],check=True)
    subprocess.run(git+['config','remote.origin.partialclonefilter','blob:none'],check=True)
    subprocess.run(git+['fetch','--depth=1','--filter=blob:none','origin',rev],check=True)
    subprocess.run(git+['checkout','--detach',rev],check=True)
assert subprocess.check_output(['git','-C',str(repo),'rev-parse','HEAD'],text=True).strip()==rev
out=Path('core')
out.mkdir(exist_ok=True)
for path in (repo/'RBOFFios_project').glob('*'):
    if path.suffix=='.h' or path.name in 'cpu.c hle.c win.c dx.c d3d.c dshow.c plm_impl.c sched.c pe.c hooks.c'.split():
        s=path.read_text(encoding='utf-8')
        def edit(a,b):
            global s
            assert a in s,a
            s=s.replace(a,b)
        if path.name=='cpu.h':
            edit("void     gfault(", "__attribute__((noreturn,cold)) void gfault(")
            edit('0x20000000u      /* 512MB guest address space */','(GUEST_MB * 1048576u)')
            for n in (1,3):
                edit(f'a+{n}>=MEM_SIZE',f'a>=MEM_SIZE-{n}')
        if path.name=='cpu.c':
            # x86 permits unaligned floating point and integer loads.
            for t in ('double','float','uint64_t','int64_t'):
                if f'*({t}*)(gmem+a)' in s:
                    edit('#include "cpu.h"',f'#include "cpu.h"\ntypedef {t} unaligned_{t} __attribute__((aligned(1),may_alias));')
                    edit(f'*({t}*)(gmem+a)',f'*(unaligned_{t}*)(gmem+a)')
            edit('if(g_state_req&&g_nest==0) state_service();','')
            edit('if(g_cheat_flag&&g_nest==0) cheat_service();','')
            edit('void cpu_run(uint32_t stop_eip){','''#ifdef RBO_NATIVE
#include "../dispatch.h"
#ifdef __vita__
#include <psp2/kernel/processmgr.h>
extern int g_frames;
unsigned rbo_cpu_us;
#endif
#endif
void cpu_run(uint32_t stop_eip){''')
            edit('if(lim>prof_next) lim=prof_next;', '''#ifndef RBO_NATIVE
            if(lim>prof_next) lim=prof_next;
#endif''')
            edit('const uint32_t span=g_code_hi-g_code_lo;', '''const uint32_t span=g_code_hi-g_code_lo;
#if defined(__vita__) && defined(RBO_NATIVE)
            int sample_frame=(g_frames&15)==3;
            unsigned before=sample_frame?(unsigned)sceKernelGetProcessTimeWide():0;
#endif''')
            edit('if(cpu.icount>=prof_next){', '''#if defined(__vita__) && defined(RBO_NATIVE)
            if(sample_frame)rbo_cpu_us+=(unsigned)sceKernelGetProcessTimeWide()-before;
#endif
            if(cpu.icount>=prof_next){''')
            start=s.index('                { fastfn f=fast_tab')
            end=s.index('            } while(!cpu.halted',start)
            s=s[:start]+'''#ifdef RBO_NATIVE
                execute_guest(lim,stop_eip);
#else
'''+s[start:end]+'''#endif
'''+s[end:]
        if path.name=='hooks_vx.h':
            edit('    for(int32_t i=0;i<n;i++,d+=0x20,s+=0x20){','''    /* Disjoint sprite quads never read back their own writes. Keep the
       intermediate float rounding but project from registers. */
#ifdef CHECK_AFFINE
    uint8_t check[4][12];uint16_t check_cc=0;
#endif
    if(n==4 && !vx_hits(D,D+span,S,(uint32_t)span)){
        const double tx=((m30-I1)/m3w)*K+I1,ty=((m31-I1)/m3w)*K+I1;
        /* Typical EX3 sprite. A nonzero, constant depth makes the
           per-vertex comparison and the perspective divisor identical.
           Check the original input bits before omitting zero products. */
        if(I1==0 && I2==0 && K==500 && m3w>=1 && m3w<=65536 && m3w!=c0 && c0==c0 &&
           m02==0 && m12==0 && m22>=-1e20 && m22<=1e20 &&
           !(rd32(S+8)|rd32(S+40)|rd32(S+72)|rd32(S+104)) &&
           finite32(rd32(S)) && finite32(rd32(S+4)) &&
           finite32(rd32(S+32)) && finite32(rd32(S+36)) &&
           finite32(rd32(S+64)) && finite32(rd32(S+68)) &&
           finite32(rd32(S+96)) && finite32(rd32(S+100))){
            cc=vx_cc(m3w,c0);
            double scale=500.0/m3w;
            double zx=m20*0.0,zy=m21*0.0;
            for(int i=0;i<4;i++,d+=32,s+=32){
                const double x=LDF(s),y=LDF(s+4);
                float px=(float)((m10*y+zx)+x*m00);
                float py=(float)((m11*y+m01*x)+zy);
                float rx=sprite_coord(px,scale,m3w),ry=sprite_coord(py,scale,m3w);
                STF(d,tx+(double)rx);STF(d+4,ty+(double)ry);STF(d+8,m3w);
            }
#ifdef CHECK_AFFINE
            static unsigned flat;
            if((++flat%100000)==1)fprintf(stderr,"flat quad %u\\n",flat);
#endif
        }else for(int i=0;i<4;i++,d+=32,s+=32){
            const double x=LDF(s),y=LDF(s+4),z=LDF(s+8);
            const float px=(float)((m10*y+m20*z)+x*m00);
            const float py=(float)((m11*y+m01*x)+m21*z);
            const double depth=((m12*y+m02*x)+m22*z)+m3w;
            cc=vx_cc(depth,c0);
            const double w=(cc&(1<<14))?c1:(double)(float)depth;
            const float rx=(float)((((double)px-I1)/w)*K+I1);
            const float ry=(float)((((double)py-I2)/w)*K+I2);
            STF(d,tx+(double)rx);STF(d+4,ty+(double)ry);STF(d+8,depth);
        }
#ifdef CHECK_AFFINE
        for(int i=0;i<4;i++)memcpy(check[i],gmem+D+i*32,12);
        check_cc=cc;
        d=D;s=S;
#else
        goto projected;
#endif
    }
    for(int32_t i=0;i<n;i++,d+=0x20,s+=0x20){''')
            edit('    cpu.fsw_cc=cc; cpu.r[EAX]=M;',r'''#ifdef CHECK_AFFINE
    if(n==4 && !vx_hits(D,D+span,S,(uint32_t)span)){
        if(check_cc!=cc)abort();
        for(int i=0;i<4;i++)if(memcmp(check[i],gmem+D+i*32,12))abort();
        static unsigned checked;
        if((++checked%100000)==1)fprintf(stderr,"quad check %u\n",checked);
    }
#else
projected:
#endif
    cpu.fsw_cc=cc; cpu.r[EAX]=M;''')
        if path.name=='hooks_ex.h':
            edit('static int sort_native(uint32_t sp){','#include "../crowd_sort.h"\nstatic int sort_native(uint32_t sp){')
            edit('    wr32(pspc,0); wr32(pcnt,0);','    if((pcnt-pspc+3u)>=7u){\n        order_parts(sp,a1,out,pcnt,pspc);\n        return 1;\n    }\n    wr32(pspc,0); wr32(pcnt,0);')
        if path.name=='hooks_vx.h':
            edit('static int vx_native(int32_t n,uint32_t D,uint32_t S){','#include "../crowd_project.h"\nstatic int vx_native(int32_t n,uint32_t D,uint32_t S){')
            edit('            double scale=500.0/m3w;','            if(m3w==780.0 && finite32(rd32(M+32)) && finite32(rd32(M+36)) &&\n               finite32(rd32(M)) && finite32(rd32(M+4)) && finite32(rd32(M+16)) && finite32(rd32(M+20)) &&\n               rd32(S)==rd32(S+64) && rd32(S+32)==rd32(S+96) &&\n               rd32(S+4)==rd32(S+36) && rd32(S+68)==rd32(S+100)){\n                project_rectangle(D,S,tx,ty,m00,m01,m10,m11);\n                d+=128;s+=128;\n            }else{\n            double scale=500.0/m3w;')
            edit('#ifdef CHECK_AFFINE\n            static unsigned flat;','            }\n#ifdef CHECK_AFFINE\n            static unsigned flat;')
        if path.name=='hooks.c':
            edit('#include "hooks_mm.h"', '#include "hooks_mm.h"\n#include "../affine.h"')
            edit('if(which==3) mm4_native(A,B,D); else mm3_native(A,B,D);',
                 'if(which==3){ if(!diagonal_affine(A,B,D))mm4_native(A,B,D); } else mm3_native(A,B,D);')

            # Direct jump entries for verified nonblocking numeric hooks.
            s+='''
#ifdef RBO_NATIVE
#include "../blocks.h"
#define NUMERIC_HOOK(name,expr) static unsigned name(CPU *unused){expr;return 1;}
NUMERIC_HOOK(fast_mm4,mm_common(3))
NUMERIC_HOOK(fast_mm3,mm_common(4))
NUMERIC_HOOK(fast_vertex,hook_vx_plain())
NUMERIC_HOOK(fast_rotate,rotm_plain())
NUMERIC_HOOK(fast_mm3b,mm3b_plain())
NUMERIC_HOOK(fast_scan,hook_scan())
NUMERIC_HOOK(fast_sort,sort_plain())
void init_numeric_blocks(void){
#ifndef CHECK_BLOCKS
    if(g_check)return;
    const block_fn numeric[NH]={NULL,NULL,fast_scan,fast_mm4,fast_mm3,fast_vertex,NULL,fast_mm3b,fast_sort,fast_rotate};
    for(int i=0;i<NH;i++)if(g_installed[i] && numeric[i])
        rbo_blocks[sigs[i].addr-0x401000u]=numeric[i];
#endif
}
#endif
'''
        if path.name=='hle.c':
            edit('int fd=open(host,flags,0644);','''int fd=open(host,flags,0644);
#ifdef __vita__
    if(fd>=0) vita_log_asset(p);
#endif''')
            edit('HEAP_START 0x04000000u','HEAP_START 0x02600000u')
            edit('HEAP_END   0x1EF00000u','HEAP_END   (MEM_SIZE-0x200000u)')
            edit('if(a+rs>=HEAP_END)', 'if(size>=HEAP_END || rs>=HEAP_END-a)')
            edit('if(buf+n>=MEM_SIZE)','if(buf>=MEM_SIZE || n>MEM_SIZE-buf)')
            edit('char key[1024];','if(strstr(gpath,"..")){out[0]=0;return 0;}\n    char key[1024];')
            # Profiling every API call costs more than some of the hooks.
            s=s[:s.index('    uint64_t pt0=')]+'    e->fn();\n'+s[s.index('    if(cpu.halted||'):]
            edit('static void h_CreateFileA(void){','#include "../archive_cache.h"\nstatic void h_CreateFileA(void){')
            edit('ssize_t r=read(fd,gmem+buf,n);','ssize_t r=resource_read((A(0)-0x1000)/4,gmem+buf,n);')
            edit('last_error=0; { uint32_t hh=newhandle(fd);','if(flags!=O_RDONLY && pac_archive(host))pac.length=0;\n    last_error=0; { uint32_t hh=newhandle(fd);')
            edit('ssize_t r=write(fd,gmem+buf,n);','if(pac.length && pac_archive(hs[(A(0)-0x1000)/4].host))pac.length=0;\n    ssize_t r=write(fd,gmem+buf,n);')
            edit('static void h_DeleteFileA(void){ char host[1200];','static void h_DeleteFileA(void){ pac.length=0; char host[1200];')
            edit('    /* open files: path + mode','    if(io->load)pac.length=0;\n    /* open files: path + mode')
            edit('static uint32_t heap_top=HEAP_START;','#include "../load_buffer.h"\nstatic uint32_t heap_top=HEAP_BASE;')
            edit('RET(ga_alloc(A(1),(A(0)&0x40)!=0));','RET(file_global_alloc(A(1),(A(0)&0x40)!=0));')
            edit('RET(ga_alloc(A(2),(A(1)&8)!=0));','RET(file_heap_alloc(A(2),(A(1)&8)!=0));')
            edit('    if(rd32(p-12)!=0xA110CA7E)','    if(p==LOAD_ADDR){wr32(HEAP_START+4,0);return;}\n    if(rd32(p-12)!=0xA110CA7E)')
            edit('uint32_t rs=rd32(p-16); unsigned b=','uint32_t rs=rd32(p-16);\n    /* Let the last free block grow into all remaining address space. */\n    if(p+rs==heap_top){heap_top=p-16;return;}\n    unsigned b=')
            edit('    return a; /* fresh memory is zero */','    if(zero)memset(gmem+a,0,rs); /* may be reusing the trimmed tail */\n    return a;')
            edit('if(size>=HEAP_END || rs>=HEAP_END-a)','if(size>=HEAP_END || a>=HEAP_END || rs>=HEAP_END-a)')
            edit('uint32_t ga_alloc(uint32_t size,int zero){\n    uint32_t rs=round_size(size);','uint32_t ga_alloc(uint32_t size,int zero){\n    if(size>=HEAP_END){fprintf(stderr,"[OOM] invalid size %u\\n",size);RBO_FAIL();}\n    uint32_t rs=round_size(size);')
        if path.name=='pe.c':
            edit('base+size>=MEM_SIZE/4','base+size>=0x02600000u')
            edit('fread(b,1,n,f);','if(!b || fread(b,1,n,f)!=(size_t)n) abort();')
        if path.name=='dx.c':
            # In compact mode the rasterizer samples odd rows and columns.
            edit('for(int x=0;x<w;x++) o[x]=hp_lut16[row[x]];', '''extern int compact;
            if(compact && w==640 && h==480){
                if(y&1)for(int x=1;x<w;x+=2)o[x]=hp_lut16[row[x]];
            }else for(int x=0;x<w;x++)o[x]=hp_lut16[row[x]];''')
            # Keep the 640x480 internal image instead of scaling to the PC window.
            edit('w=1920; h=1200;', 'w=640; h=480;')
            edit('if(sw>0&&sh>0&&((dr.r-dr.l)>sw||(dr.b-dr.t)>sh)){ dr.r=dr.l+sw; dr.b=dr.t+sh; }',
                 'if(sw==640 && sh==480) dr=(Rc){0,0,640,480};')
            edit('int id=-1; for(int i=0;i<MAXS;i++) if(!S[i].used){id=i;break;}',
                 'int id=reclaim_zombie(w,h,bpp); if(id<0) for(int i=0;i<MAXS;i++) if(!S[i].used){id=i;break;}')
            edit('static Surf S[MAXS];','''static Surf S[MAXS];
static unsigned age[MAXS],stamp;
void cache_touch(Surf *t){ age[t->id]=++stamp; }
void cache_room(Surf *t,int pixels){
    for(;;){
        int used=pixels; Surf *old=NULL;
        for(int i=0;i<MAXS;i++) if(S+i!=t && S[i].cache_cap){
            used+=S[i].cache_cap;
            if(!old || age[i]<age[old->id])old=S+i;
        }
        if(used<=8*1024*1024 || !old)break;
        free(old->cache);free(old->keymask);old->cache=NULL;old->keymask=NULL;
        old->cache_cap=old->cache_ok=0;
    }
}''')
            edit('    if(g_host_present && !dshow_movie_active()', '    extern int skip_video; if(skip_video && (g_frames&1))return;\n    if(g_host_present && !dshow_movie_active()')
        if path.name=='d3d.c':
            # Reuse a conversion table for common packed 16-bit texture formats.
            edit('    const Fmt *f=fmt_of(t);\n    for(int y=0;y<t->h;y++)', '''    const Fmt *f=fmt_of(t);
    static Fmt cached; static uint32_t lookup[65536];static int valid;
    if(t->bpp==16 && (!valid || memcmp(&cached,f,sizeof cached))){
        cached=*f;valid=1;
        for(unsigned i=0;i<65536;i++)lookup[i]=to_argb_f(f,i);
    }
    for(int y=0;y<t->h;y++)''')
            edit('t->cache[i]=to_argb(t,raw);','t->cache[i]=t->bpp==16?lookup[raw]:to_argb_f(f,raw);')
            edit('static RC rc;','''static RC rc;
extern int compact,skip_video;
void cache_touch(Surf*);
void cache_room(Surf*,int);''')
            edit('if(t->cache_cap<(int)n){','if(t->cache_cap<(int)n){ cache_room(t,n);')
            edit('t->cache_cap=(int)n;', 'if(!t->cache || !t->keymask)abort(); t->cache_cap=(int)n;')
            edit('if(!t->cache_ok) tex_cache_build(t);','cache_touch(t); if(!t->cache_ok) tex_cache_build(t);')
            edit('int stride=fvf_stride(fvf); D.draws++;','if(skip_video && !(g_frames&1) && rt->w==640 && rt->h==480)return; int stride=fvf_stride(fvf); D.draws++;')
            edit('    for(int y=y0;y<y1;y++){\n        float py=y+0.5f, px0=t->x0+0.5f;', '''    int step=(compact && rt->w==640 && rt->h==480)?2:1;
    for(int y=y0|(step-1);y<y1;y+=step){
        float py=y+0.5f, px0=t->x0+0.5f;''')
            edit('if(xs>t->x0){','xs|=(step-1); if(xs>t->x0){')
            edit('x++,w0+=dw0,w1+=dw1,w2+=dw2','x+=step,w0+=dw0*step,w1+=dw1*step,w2+=dw2*step')
            edit('dg_note(t->bpp','if(compact)rc.linear=rc.minlin=0; dg_note(t->bpp')
            edit('defined(__APPLE__) || defined(RBO_TEST_BANDS)','defined(__APPLE__) || defined(RBO_TEST_BANDS) || defined(__vita__)')
            edit('#define RBO_PAR_MIN_PIXELS 6000','#define RBO_PAR_MIN_PIXELS 42000')
            edit('#define RBO_BANDS 8','#define RBO_BANDS 3')
            edit('        dispatch_apply_f(','''#ifdef __vita__
        extern void vita_bands(void (*)(void*,size_t));
        vita_bands(band_work);
#else
        dispatch_apply_f(''')
            edit('NULL,band_work);','NULL,band_work);\n#endif')
        if path.suffix=='.c' and path.name!='plm_impl.c':
            # Keep the existing descriptive error and record a final snapshot before stopping.
            s=s.replace('abort();','RBO_FAIL();').replace('exit(1);','RBO_FAIL();')
            s='''#ifdef __vita__
void vita_log_asset(const char *);
_Noreturn void vita_fail(const char *,const char *,int);
#define RBO_FAIL() vita_fail(__FILE__,__func__,__LINE__)
#else
#define RBO_FAIL() abort()
#endif
'''+s
        if path.name=='d3d.c':
            s=s.replace('static void rc_setup(Surf *rt){','''static int use_gxm(Surf *rt){
#ifdef __vita__
    extern int gpu_ready;
    return gpu_ready && rt->id==1 && rt->w==640 && rt->h==480;
#else
    return 0;
#endif
}
static void rc_setup(Surf *rt){
    /* GPU batches use only blend, texture, alpha and colour-key state.
       Do not build software pixel conversion or sampling state. */
    if(use_gxm(rt)){
        rc.blend=D.rs[27];rc.sf=D.rs[19];rc.df=D.rs[20];rc.aop=D.tss[0][4];
        rc.tex_on=D.tex[0] && D.tss[0][1]!=1;
        if(rc.tex_on){
            Surf *t=surf_of(D.tex[0]);
            rc.tw=t->w;rc.th=t->h;rc.use_key=D.rs[41] && t->ck_valid;
        }
        return;
    }
''')
            edit('    float minx=fminf(a.x,fminf(b.x,c.x)),','''    /* After winding and face culling, retain just the fields GXM
       consumes. A nondegenerate triangle intersects the integer viewport
       bounds iff its max is strictly above the lower edge and its min is
       strictly below the upper edge on each axis. */
    if(use_gxm(rt)){
        int l=D.vpx,top=D.vpy,r=l+D.vpw,bottom=top+D.vph;
        if(l<0)l=0;if(top<0)top=0;
        if(r>rt->w)r=rt->w;if(bottom>rt->h)bottom=rt->h;
        if(l>=r || top>=bottom || !(area>0) ||
           (a.x<=l && b.x<=l && c.x<=l) || (a.x>=r && b.x>=r && c.x>=r) ||
           (a.y<=top && b.y<=top && c.y<=top) || (a.y>=bottom && b.y>=bottom && c.y>=bottom))return 0;
        if(ntris>=tris_cap){tris_cap=tris_cap?tris_cap*2:1024;tris=realloc(tris,tris_cap*sizeof(TriSetup));}
        TriSetup *t=&tris[ntris++];t->a=a;t->b=b;t->c=c;
        t->flat=(a.col==b.col&&b.col==c.col);
        return 1;
    }
    float minx=fminf(a.x,fminf(b.x,c.x)),''')
            s=s.replace('cache_touch(t); if(!t->cache_ok) tex_cache_build(t);','if(!use_gxm(rt)){cache_touch(t); if(!t->cache_ok) tex_cache_build(t);}')
            edit('    uint32_t n = idxp?ni:nv;','#ifdef __vita__\n    if(type==5 && fvf==0x1c4 && nv==4 && ni==4 && use_gxm(rt) && draw_strip(vp,idxp))return;\n#endif\n    uint32_t n = idxp?ni:nv;')
            s=s.replace('static Vtx *vbuf=NULL;', '''#ifdef __vita__
#include "../gxm_draw.h"
#endif
static Vtx *vbuf=NULL;''')
            s=s.replace('    raster_flush(rt);','''#ifdef __vita__
    if(use_gxm(rt)){rbo_draw_batch();ntris=0;return;}
#endif
    raster_flush(rt);''')
            s=s.replace('if(d) d->cache_ok=0;', 'if(d) d->ggen=d->cache_ok=0;')
        if path.name=='dx.c':
            for obj in ('d','s'):
                s=s.replace(' '+obj+'->cache_ok=0;',' '+obj+'->ggen=0;'+obj+'->cache_ok=0;')
            s=s.replace('    extern int skip_video; if(skip_video','''#ifdef __vita__
    extern int rbo_gpu_present(void);
    if(rbo_gpu_present())return;
#endif
    extern int skip_video; if(skip_video''')
            s=s.replace('        do_blt(d,dr,s,sr,(flags&0x8000)!=0);','''#ifdef __vita__
        extern int gpu_ready;
        if(!(gpu_ready && d->is_primary && s->id==1 && s->w==640 && s->h==480))
#endif
        do_blt(d,dr,s,sr,(flags&0x8000)!=0);''')
        (out/path.name).write_text(s,encoding='utf-8')

mobile=repo/'Android/vulkan'
for name in ('native/movie_audio.c','native/movie_audio.h','vendor/minimp3/minimp3.h'):
    path=mobile/name
    s=path.read_text(encoding='utf-8').replace('../vendor/minimp3/minimp3.h','minimp3.h')
    (out/path.name).write_text(s,encoding='utf-8')

from signatures import replace_signatures
replace_signatures(out)

from prepare_movie import patch_movie
patch_movie(out)
