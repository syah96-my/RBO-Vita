/* Memoize the 156-instruction transform path for this executable. Only the
   rotation and scale are reused. Position and perspective are evaluated on
   every call. No lookup is keyed on an object address alone. */
#if defined(CHECK_BLOCKS)
#define pose_cached t441cf3
#else
#ifdef CHECK_POSES
#include <stdio.h>
#include <stdlib.h>
#endif
typedef struct {
    uint32_t param[18], identity[16], table[14], fixed[15], angle_unit, stack;
    uint32_t scratch[46], poses[80], rotations[12], temp[9];
    double fp[3];
} Pose;
static Pose poses[128];
#ifdef CHECK_POSES
static unsigned probes,hits,turns,moved;
#endif
static const unsigned rot_slot[12]={
    0x80502c,0x805040,0x805030,0x80503c,0x805070,0x805078,
    0x805098,0x805090,0x8050b0,0x8050c4,0x8050b4,0x8050c0
};
static const unsigned rot_fixed[15]={
    0x805018,0x80501c,0x805020,0x805028,0x805038,
    0x805074,0x805080,0x805084,0x805088,0x805094,
    0x8050b8,0x8050c8,0x8050d0,0x8050d4,0x8050d8
};
/* Fixed sizes and unaligned guest addresses. Use integer vectors so all
   bits (including signed zeros) take part in each cache comparison. */
typedef uint32_t PoseVec __attribute__((vector_size(16)));
static inline __attribute__((always_inline)) int pose_equal(const void *a,const void *b,unsigned len){
    const unsigned char *x=a,*y=b;
    PoseVec mask={0};
    unsigned i=0;
    #pragma GCC unroll 4
    for(;i+16<=len;i+=16){
        PoseVec u,v;memcpy(&u,x+i,16);memcpy(&v,y+i,16);mask|=u^v;
    }
    uint32_t bits=mask[0]|mask[1]|mask[2]|mask[3];
    for(;i<len;i+=4){
        uint32_t u,v;memcpy(&u,x+i,4);memcpy(&v,y+i,4);bits|=u^v;
    }
    return !bits;
}
static inline __attribute__((always_inline)) void pose_restore(void *dest,const void *src,unsigned len){
    unsigned char *x=dest;
    const unsigned char *y=src;
    unsigned i=0;
    #pragma GCC unroll 5
    for(;i+64<=len;i+=64){
        PoseVec block[4];memcpy(block,y+i,64);memcpy(x+i,block,64);
    }
    if(i<len)memcpy(x+i,y+i,len-i);
}
static inline void get_tables(uint32_t *out,const uint32_t *v){
    /* The middle rotation always uses zero angles. */
    out[12]=rd32(0xa385e0);out[13]=rd32(0xa37730);
    #pragma GCC unroll 6
    for(int i=0;i<6;i++){
        int angle=(int32_t)v[i<3?6+i:9+i];
        if((unsigned)angle>=360){angle%=360;if(angle<0)angle+=360;}
        out[2*i]=rd32(0xa385e0+4*angle);
        out[2*i+1]=rd32(0xa37730+4*angle);
    }
}
/* In the planar case the two side rotations are identities. Preserve
   the x87 double sine until after the float outputs have been rounded.
   Normalize the zero terms of the two dot products, including -sin(0). */
static inline uint32_t float_bits(float v){
    uint32_t u;memcpy(&u,&v,4);return u;
}
static inline void turn_z(CPU *p_state,uint32_t sp,uint32_t theta){
    uint8_t *const ram=gmem;
    float angle;memcpy(&angle,&theta,4);
    double radians=(double)angle*read_f32(0x4862e8);
    /* The same angle often occurs on several parts of one sprite. */
    static struct { uint32_t theta, scale; double sine; uint32_t cosine; int used; } memo[128];
    uint32_t ix=(theta*0x9e3779b1u)>>25;
    uint32_t scale=rd32(0x4862e8);
    double sine;
    uint32_t c;
    if(memo[ix].used && memo[ix].theta==theta && memo[ix].scale==scale){
        sine=memo[ix].sine;c=memo[ix].cosine;
    }else{
        sine=sin(radians);c=float_bits((float)cos(radians));
        memo[ix].used=1;memo[ix].theta=theta;memo[ix].scale=scale;
        memo[ix].sine=sine;memo[ix].cosine=c;
    }
    uint32_t s=float_bits((float)sine);
    cpu.st[(cpu.top+5)&7]=sine;
    wr32(sp+4,theta);
    wr32(0x8050b0,c);wr32(0x8050c4,c);
    wr32(0x8050b4,s);wr32(0x8050c0,s^0x80000000u);
    if(!(c&0x7fffffff))c=0;
    uint32_t neg=(s&0x7fffffff)?(s^0x80000000u):0;
    if(!(s&0x7fffffff))s=0;
    wr32(0xbc9308,c);wr32(0xbc930c,s);wr32(0xbc9318,neg);wr32(0xbc931c,c);
    wr32(0x80474c,c);wr32(0x804750,s);wr32(0x80475c,neg);wr32(0x804760,c);
}
static unsigned pose_cached(CPU *p_state){
    uint32_t sp=cpu.r[ESP];
    if(sp<0xc00100 || sp>MEM_SIZE-36 || cpu.DF ||
        !rbo_blocks[0x12200] || !rbo_blocks[0x11b40] || !rbo_blocks[0x11da0])
        return t441cf3(p_state);
    uint32_t src=rd32(sp+32);
    if(src>MEM_SIZE-72 || (src<sp+20 && src+72>sp-164) ||
        (src<0xbc9448 && src+72>0xbc9308) ||
        (src<0x8050f0 && src+72>0x80474c))return t441cf3(p_state);
    uint32_t v[18],tab[14],fixed[15];
    memcpy(v,gmem+src,72);
    /* Hash a few high-variance words. The full key is checked below. */
    uint32_t h=(v[0]*0x9e3779b1u)^(v[1]*0x85ebca77u)^(v[2]*0xc2b2ae3du);
    h^=(v[6]+v[7]*11+v[8]*101)*0x27d4eb2du;
    h^=(v[3]+v[4]*7+v[5]*19+v[12]*23+v[13]*31+v[14]*43)*0x165667b1u;
    Pose *p=&poses[(h^(h>>11))>>25];
#ifdef CHECK_POSES
    ++probes;
#endif
    get_tables(tab,v);
    #pragma GCC unroll 15
    for(int i=0;i<15;i++)fixed[i]=rd32(rot_fixed[i]);
    static const uint32_t basis[15]={0x3f800000,0,0,0,0,0,0,0x3f800000,0,0,0,0,0,0,0x3f800000};
    if(p->stack && p->angle_unit==rd32(0x4862e8) &&
       pose_equal(p->param,v,36) && pose_equal(p->param+12,v+12,20) && (p->param[17]==v[17] || ((v[15]==0 && v[16]==0 && (v[17]&0x7fffffff)<0x7f800000u &&
        rd32(0x4862e8)>0 && rd32(0x4862e8)<0x7f800000u && pose_equal(fixed,basis,60)) && (p->param[17]&0x7fffffff)<0x7f800000u)) && pose_equal(p->table,tab,sizeof tab) &&
       pose_equal(p->identity,gmem+0x8058d8,64) && pose_equal(p->fixed,fixed,60)){
#ifdef CHECK_POSES
        turns+=p->param[17]!=v[17];moved+=p->stack!=sp;
        if((probes&65535)==0)fprintf(stderr,"probes %u hits %u turns %u moved %u turning %d\n",probes,hits,turns,moved,p->param[17]!=v[17]);
        if((++hits%50000)==1)fprintf(stderr,"pose check hit %d\n",hits);
        CPU before=cpu;
        unsigned actual=t441cf3(p_state);
        CPU result=cpu;
        uint8_t saved[184+320+0xc0+44];
        memcpy(saved,gmem+sp-164,184);memcpy(saved+184,gmem+0xbc9308,320);
        memcpy(saved+504,gmem+0x805018,0xc0);memcpy(saved+696,gmem+0x80474c,44);
        cpu=before;
#endif
        pose_restore(gmem+sp-164,p->scratch,184);
        wr32(sp-152,sp-128);wr32(sp-148,sp-128);
        wr32(sp-136,cpu.r[EDI]);wr32(sp-132,src);wr32(sp-28,src);
        pose_restore(gmem+0xbc9308,p->poses,320);
        /* Translation moves every frame and is copied straight through. */
        memcpy(gmem+sp-16,v+9,12);
        memcpy(gmem+0xbc9338,v+9,12);
        #pragma GCC unroll 12
        for(int i=0;i<12;i++)wr32(rot_slot[i],p->rotations[i]);
        for(int i=0;i<3;i++){
            memcpy(gmem+0x80474c+16*i,p->temp+3*i,12);
            cpu.st[(cpu.top+7-i)&7]=p->fp[i];
        }
        if(p->param[17]!=v[17])turn_z(p_state,sp,v[17]);
        cpu.r[ESI]=src;cpu.r[ESP]=sp-20;
        cpu.r[EAX]=0;cpu.r[ECX]=v[10];cpu.r[EDX]=v[11];
        cpu.CF=cpu.AF=cpu.SF=cpu.OF=0;cpu.ZF=cpu.PF=1;
        cpu.eip=0x441dc4;
#ifdef CHECK_POSES
        int diff=memcmp(&result,&cpu,sizeof cpu);
        for(int i=0;i<184;i++)if(saved[i]!=gmem[sp-164+i]){fprintf(stderr,"stack %d\n",i-164);diff=1;}
        for(int i=0;i<sizeof cpu;i++)if(((uint8_t*)&result)[i]!=((uint8_t*)&cpu)[i])fprintf(stderr,"state %d expected %d got %d\n",i,((uint8_t*)&result)[i],((uint8_t*)&cpu)[i]);
        for(unsigned i=0;i<320;i++)if(saved[i+184]!=gmem[0xbc9308+i])fprintf(stderr,"matrix offset %x: %x != %x\n",i,saved[i+184],gmem[0xbc9308+i]);
        if(actual!=POSE_COST || diff || memcmp(saved+184,gmem+0xbc9308,320) ||
           memcmp(saved+504,gmem+0x805018,0xc0)||memcmp(saved+696,gmem+0x80474c,44))abort();
#endif
        return POSE_COST;
    }
    unsigned n=t441cf3(p_state);
    if(n==POSE_COST && cpu.eip==0x441dc4){
        p->stack=sp;p->angle_unit=rd32(0x4862e8);
        memcpy(p->param,v,72);memcpy(p->table,tab,sizeof tab);memcpy(p->fixed,fixed,60);
        memcpy(p->identity,gmem+0x8058d8,64);
        memcpy(p->scratch,gmem+sp-164,184);memcpy(p->poses,gmem+0xbc9308,320);
        for(int i=0;i<12;i++)p->rotations[i]=rd32(rot_slot[i]);
        for(int i=0;i<3;i++){
            memcpy(p->temp+3*i,gmem+0x80474c+16*i,12);
            p->fp[i]=cpu.st[(cpu.top+7-i)&7];
        }
    }
    return n;
}
#endif

