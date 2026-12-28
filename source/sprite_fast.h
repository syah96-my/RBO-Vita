#pragma once
/* English v9 sprite traces only. Preserve guest instruction counts, stack
   scratch, flags and popped x87 values. A guard miss runs the original
   generated trace, before any state or guest memory has been changed. */
static inline int sprite_separate(uint32_t a,unsigned n,uint32_t b,unsigned m){
    return a<=MEM_SIZE-n && (a+n<=b || a>=b+m);
}
static inline int sprite_int(double v){
    return v>=-0x1p31 && v<0x1p31;
}
#ifdef CHECK_SPRITES
extern unsigned sprite_hits[3];
#define SPRITE_HIT(i) (++sprite_hits[i])
#else
#define SPRITE_HIT(i) ((void)0)
#endif

/* 44de60 through the return to 44f9ad. Interpolate diffuse and
   specular channels from the same pair of keyframes. Seven _ftol
   calls overwrite each other's scratch. Only the last one survives. */
static int sprite_colors(CPU *restrict p_state){
    uint8_t *const ram=gmem;
    uint32_t sp=cpu.r[ESP];
    if(sp<0x2600000 || sp>MEM_SIZE-288 || gmem[0x47c4ec]!=0xe9 ||
       stack_read(sp)!=0x44f987 || stack_read(sp+4)!=sp+56 ||
       stack_read(sp+8)!=sp+48 || stack_read(sp+12)!=sp+260 ||
       stack_read(sp+16)!=sp+236)return 0;
    uint32_t a=stack_read(sp+56)+32,b=stack_read(sp+48)+32;
    if(!sprite_separate(a,7,sp-48,336) || !sprite_separate(b,7,sp-48,336))return 0;
    double t=read_f32(sp+248),cap=read_f32(0x4862ec);
    uint32_t diffuse=0,spec=0;
    int delta[7];
    double v[3];
    #pragma GCC unroll 7
    for(int i=0;i<7;i++)delta[i]=(int)gmem[b+i]-gmem[a+i];
    #pragma GCC unroll 4
    for(int i=0;i<4;i++){
        double c=(delta[i]*t+gmem[a+i])*read_f32(sp+260+((i+3)%4)*4);
        if(!sprite_int(c))return 0;
        diffuse=(diffuse<<8)|(uint32_t)(int32_t)c;
    }
    #pragma GCC unroll 3
    for(int i=0;i<3;i++){
        v[i]=(delta[i+4]*t+gmem[a+i+4])+(int32_t)stack_read(sp+276+i*4);
        if(!(v[i]<=cap) || !sprite_int(v[i]))return 0;
        spec=(spec<<8)|(uint32_t)(int32_t)v[i];
    }
    SPRITE_HIT(0);
    stack_write(sp+176,diffuse);
    stack_write(sp+4,delta[3]);stack_write(sp+8,gmem[a+3]);stack_write(sp+16,delta[2]);
    stack_write(sp,sp+236);stack_write(sp-4,sp+260);
    stack_write(sp-8,gmem[a+6]);stack_write(sp-12,delta[6]);
    stack_write(sp-16,0x44f9ad);stack_write(sp-20,gmem[a+4]);
    stack_write(sp-24,cpu.r[ESI]);stack_write(sp-28,cpu.r[EDI]);
    fcmp_set(cap,v[2]);
    ST(4)=cap;ST(5)=v[0];ST(6)=v[1];
    cpu.r[ESP]=sp-28;
    fpush(v[2]);convert_coord(p_state,0x44e023);
    cpu.r[EAX]=ALU(1,spec,0,4);
    cpu.r[ECX]=gmem[a+4];cpu.r[ESP]=sp-12;cpu.eip=0x44f9ad;
    return 1;
}

/* 44dc70 -> 44dd9a. Keep the original signed differences, truncation
   before scaling, and two independent offsets for each rectangle. */
static int sprite_rect(CPU *restrict p_state){
    uint8_t *const ram=gmem;
    uint32_t sp=cpu.r[ESP];
    if(sp<0x2600000 || sp>MEM_SIZE-20 || gmem[0x47c4ec]!=0xe9 ||
       stack_read(sp)!=0x44dd9a)return 0;
    uint32_t a=stack_read(sp+4),b=stack_read(sp+8),time=stack_read(sp+12),d=stack_read(sp+16);
    if(!sprite_separate(d,40,sp-36,56) || !sprite_separate(a,16,sp-36,56) ||
       !sprite_separate(b,8,sp-36,56) || !sprite_separate(time,16,sp-36,56) ||
       !sprite_separate(a,16,d+24,16))return 0;
    double t=read_f32(time+12),w[2],pos[2],pivot[2];
    uint32_t offset[2],base[2];
    #pragma GCC unroll 2
    for(int i=0;i<2;i++){
        unsigned k=i*4;
        uint32_t start=stack_read(a+k);
        double step=(int32_t)(stack_read(b+k)-start)*t;
        if(!sprite_int(step))return 0;
        offset[i]=stack_read(d+8+k);
        double scale=read_f32(d+16+k);
        base[i]=start+(uint32_t)(int32_t)step+offset[i];
        pivot[i]=(int32_t)offset[i]*scale;
        pos[i]=(int32_t)base[i]-pivot[i];
        w[i]=(int32_t)stack_read(a+8+k)*scale;
        if(!sprite_int(pos[i]) || !sprite_int(w[i]))return 0;
    }
    SPRITE_HIT(1);
    stack_write(sp-4,cpu.r[EBX]);stack_write(sp-8,cpu.r[EBP]);
    stack_write(sp-12,cpu.r[ESI]);stack_write(sp-16,cpu.r[EDI]);
    stack_write(sp+4,offset[0]);stack_write(sp+8,base[1]);stack_write(sp+12,offset[1]);
    uint32_t saved=cpu.r[EBP];cpu.r[EBP]=stack_read(a);
    cpu.r[ESP]=sp-16;cpu.r[ECX]=b;
    ST(6)=pivot[1];fpush(w[1]);convert_coord(p_state,0x44dd1f);
    stack_write(d+32,(int32_t)pos[0]);stack_write(d+36,(int32_t)pos[1]);
    stack_write(d+24,(int32_t)w[0]);stack_write(d+28,cpu.r[EAX]);
    cpu.r[ESP]=sp+4;cpu.r[EBP]=saved;cpu.eip=0x44dd9a;
    return 1;
}

/* 45046f: one unlinked object without a frame counter or children.
   Empty draw layers take the same branch every time. Collapse at most
   five consecutive misses (250 guest instructions), stopping before
   the matching layer so every visible sprite still goes through EX3. */
static unsigned sprite_layers(CPU *restrict p_state){
    uint8_t *const ram=gmem;
    uint32_t sp=cpu.r[ESP],obj=cpu.r[EDI],layer=cpu.r[ESI];
    if(sp<184 || sp>MEM_SIZE || !obj || !sprite_separate(obj,0x3fc,sp-184,184) ||
       layer+5u>10 || stack_read(obj+12) || stack_read(obj+20) || stack_read(obj+0x3f8))return 0;
    uint32_t target=stack_read(obj+0x2cc);
    unsigned n=6u-layer;
    if(n>5)n=5;
    if(target-layer<n)n=target-layer;
    if(!n)return 0;
    SPRITE_HIT(2);
    uint32_t last=layer+n-1;
    stack_write(sp-4,0);stack_write(sp-8,0);stack_write(sp-12,last);
    stack_write(sp-16,obj);stack_write(sp-20,0x45047a);
    stack_write(sp-160,cpu.r[EBX]);stack_write(sp-164,last);
    stack_write(sp-168,cpu.r[EBP]);stack_write(sp-172,obj);
    stack_write(sp-176,obj+0x3f4);stack_write(sp-180,0x44fd0c);stack_write(sp-184,obj);
    cpu.r[EAX]=1;cpu.r[ECX]=obj+0x3f4;cpu.r[EDX]=last;
    cpu.r[ESI]=last+1;ALU(7,cpu.r[ESI],5,4);
    cpu.eip=last==5?0x450483:0x45046f;
    return 50*n;
}
