/* Included in the generated translation units. All offsets are guest addresses. */
static inline void small_copy(CPU *s){
    uint32_t len=s->r[ECX]*4,d=s->r[EDI],a=s->r[ESI];
    if(len && !s->DF && d<=MEM_SIZE-len && a<=MEM_SIZE-len &&
       (d<=a || d>=a+len)){
#ifdef CHECK_BLOCKS
        for(unsigned j=0;j<len;j+=4)audit_store(d+j,4);
#endif
        if(len==64)memmove(gmem+d,gmem+a,64);
        else memmove(gmem+d,gmem+a,len);
        s->r[ESI]=a+len;s->r[EDI]=d+len;s->r[ECX]=0;
    }else{
        int step=s->DF?-4:4;
        while(s->r[ECX]){
            wr32(s->r[EDI],rd32(s->r[ESI]));
            s->r[ESI]+=step;s->r[EDI]+=step;s->r[ECX]--;
        }
    }
}
static inline void signed_divide(CPU *s,int32_t den,uint32_t pc){
    int32_t low=s->r[EAX];
    if(!den)gfault("idiv by zero",pc);
    if(s->r[EDX]==(low<0?UINT32_MAX:0) && low!=INT32_MIN){
        s->r[EAX]=low/den;
        s->r[EDX]=low%den;
    }else{
        int64_t v=(int64_t)(((uint64_t)s->r[EDX]<<32)|s->r[EAX]);
        if(v==INT64_MIN && den==-1){s->r[EAX]=s->r[EDX]=0;return;}
        s->r[EAX]=(uint32_t)(v/den);s->r[EDX]=(uint32_t)(v%den);
    }
}
/* These accesses are in a window checked once at path entry. */
static inline uint32_t stack_read(uint8_t *ram,uint32_t a){
    uint32_t v;memcpy(&v,ram+a,4);return v;
}
static inline void stack_write(uint8_t *ram,uint32_t a,uint32_t v){
#ifdef CHECK_BLOCKS
    audit_store(a,4);
#endif
    memcpy(ram+a,&v,4);
}
static inline void stack_push(uint8_t *ram,CPU *s,uint32_t v){
    s->r[ESP]-=4;stack_write(ram,s->r[ESP],v);
}
static inline uint32_t stack_pop(uint8_t *ram,CPU *s){
    uint32_t v=stack_read(ram,s->r[ESP]);s->r[ESP]+=4;return v;
}
/* Fused cdecl call and installed _ftol hook. Preserve all scratch stack
 * bytes, including the return address. Common coordinates fit in int32. */
static inline __attribute__((always_inline)) void convert_coord(uint8_t *ram,CPU *s,uint32_t next){
    uint32_t sp=s->r[ESP]-4;
    if(sp<16 || sp>MEM_SIZE-4)gfault("coordinate stack",sp);
    double v=s->st[s->top];
    s->top=(s->top+1)&7;
    uint32_t lo,hi;
    /* An exponent below 31 guarantees that truncation fits int32. */
    uint64_t repr;memcpy(&repr,&v,8);
    if(((uint32_t)(repr>>32)&0x7fffffff)<0x41e00000){
        int32_t val=(int32_t)v;
        lo=(uint32_t)val;hi=val<0?UINT32_MAX:0;
    }else{
        int64_t q=(v>=-0x1p63 && v<0x1p63)?(int64_t)v:INT64_MIN;
        lo=(uint32_t)q;hi=(uint64_t)q>>32;
    }
    uint32_t cw=s->fcw;
    stack_write(ram,sp,next);stack_write(ram,sp-4,s->r[EBP]);
    stack_write(ram,sp-8,(cw<<16)|cw|0xc00u);
    stack_write(ram,sp-16,lo);stack_write(ram,sp-12,hi);
    s->r[EAX]=lo;s->r[EDX]=hi;
    s->CF=s->OF=s->ZF=s->AF=0;s->SF=cw>>15;
    s->PF=parity8((cw>>8)|12);
}
static inline double read_i64(uint32_t a){
    if(a>MEM_SIZE-8)gfault("int64 read",a);
    int64_t x;memcpy(&x,gmem+a,8);
    if((int32_t)x==x)return (double)(int32_t)x;
    return (double)x;
}
static inline void unsigned_divide(CPU *s,uint32_t den,uint32_t pc){
    if(!den)gfault("div by zero",pc);
    uint32_t low=s->r[EAX],hi=s->r[EDX];
    if(!hi){s->r[EAX]=low/den;s->r[EDX]=low%den;}
    else{
        uint64_t v=((uint64_t)hi<<32)|low;
        s->r[EAX]=v/den;s->r[EDX]=v%den;
    }
}
