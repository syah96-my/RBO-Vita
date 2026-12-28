#pragma once
#include <stdint.h>
#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

/* The opening is a 640x480 MPEG-1 4:2:0 stream. Keep a compact, private
   copy of each decoded picture so the decoder can reuse its own planes. */
typedef struct {
    unsigned index;
    uint8_t y[480][640], cb[240][320], cr[240][320];
} MoviePicture;

#ifdef __ARM_NEON
static inline int16x8_t movie_center(uint8x8_t bytes,int bias){
    return vsubq_s16(vreinterpretq_s16_u16(vmovl_u8(bytes)),vdupq_n_s16(bias));
}
static inline int16x8_t movie_high(int16x8_t a,int16_t k){
    return vcombine_s16(vshrn_n_s32(vmull_n_s16(vget_low_s16(a),k),16),
                        vshrn_n_s32(vmull_n_s16(vget_high_s16(a),k),16));
}
static inline int16x4_t movie_green(int16x4_t u,int16x4_t v){
    return vshrn_n_s32(vmlal_n_s16(vmull_n_s16(u,25674),v,-12258),16);
}
static inline void movie_eight(uint32_t *dst,const uint8_t *src,
                               int16x8_t r,int16x8_t g,int16x8_t b){
    int16x8_t l=movie_center(vld1_u8(src),16);
    int16x8_t y=vaddq_s16(l,movie_high(l,10773));
    uint8x8x4_t out;
    out.val[0]=vqmovun_s16(vaddq_s16(y,r));
    out.val[1]=vqmovun_s16(vsubq_s16(y,g));
    out.val[2]=vqmovun_s16(vaddq_s16(y,b));
    out.val[3]=vdup_n_u8(255);
    vst4_u8((uint8_t*)dst,out);
}
#else
static inline unsigned movie_byte(int x){return x<0?0:x>255?255:(unsigned)x;}
#endif
/* Match PL_MPEG's integer coefficients and rounding. Split the large
   multipliers into an integer term and a signed 16-bit remainder. */
static inline void movie_pair(const MoviePicture *p,int y,uint32_t rows[2][640]){
#ifdef __ARM_NEON
    for(int x=0;x<640;x+=16){
        int16x8_t u=movie_center(vld1_u8(p->cb[y/2]+x/2),128);
        int16x8_t v=movie_center(vld1_u8(p->cr[y/2]+x/2),128);
        int16x8_t r=vaddq_s16(vaddq_s16(v,v),movie_high(v,-26475));
        int16x8_t g=vaddq_s16(v,vcombine_s16(movie_green(vget_low_s16(u),vget_low_s16(v)),
                                              movie_green(vget_high_s16(u),vget_high_s16(v))));
        int16x8_t b=vaddq_s16(vaddq_s16(u,u),movie_high(u,1129));
        int16x8x2_t rr=vzipq_s16(r,r),gg=vzipq_s16(g,g),bb=vzipq_s16(b,b);
        for(int j=0;j<2;j++){
            movie_eight(rows[j]+x,p->y[y+j]+x,rr.val[0],gg.val[0],bb.val[0]);
            movie_eight(rows[j]+x+8,p->y[y+j]+x+8,rr.val[1],gg.val[1],bb.val[1]);
        }
    }
#else
    for(int x=0;x<640;x++){
        int u=p->cb[y/2][x/2]-128,v=p->cr[y/2][x/2]-128;
        for(int j=0;j<2;j++){
            int l=((p->y[y+j][x]-16)*76309)>>16;
            rows[j][x]=movie_byte(l+((v*104597)>>16)) |
                (movie_byte(l-((u*25674+v*53278)>>16))<<8) |
                (movie_byte(l+((u*132201)>>16))<<16) | 0xff000000u;
        }
    }
#endif
}
/* Write disjoint rows in the same 726x544 viewport as the software
   renderer. Only two rows per worker go through cached scratch memory. */
static void movie_band(const MoviePicture *p,uint32_t *screen,int band){
    uint32_t rows[2][640];
    int start=160*band,end=start+160;
    int j=(start*544+479)/480;
    for(int y=start;y<end;y+=2){
        movie_pair(p,y,rows);
        for(int k=0;k<2;k++){
            int limit=((y+k+1)*544+479)/480;
            for(;j<limit;j++){
                uint32_t *line=screen+960*j+117;
                /* x*640/726 = x*320/363. Repeat each source at the
                   same output columns as the general nearest scaler. */
                for(int x=0;x<726;x++)line[x]=rows[k][x*320/363];
            }
        }
    }
}
