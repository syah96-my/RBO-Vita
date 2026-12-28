#pragma once
/* EX3's guest allocation is fixed for the life of the game. Keep a
   block-local copy of its base. Otherwise -fno-strict-aliasing makes
   GCC reload the global pointer after nearly every guest store. */
static inline uint32_t guest_load(const uint8_t *ram,unsigned size,uint32_t a){
    if(a>MEM_SIZE-size)gfault("guest read",a);
    if(size==4){uint32_t v;memcpy(&v,ram+a,4);return v;}
    if(size==2){uint16_t v;memcpy(&v,ram+a,2);return v;}
    return ram[a];
}
static inline void guest_store(uint8_t *ram,unsigned size,uint32_t a,uint32_t v){
    if(a>MEM_SIZE-size)gfault("guest write",a);
#ifdef CHECK_BLOCKS
    audit_store(a,size);
#endif
    if(size==4)memcpy(ram+a,&v,4);
    else if(size==2){uint16_t w=v;memcpy(ram+a,&w,2);}
    else ram[a]=(uint8_t)v;
}
static inline double guest_float(const uint8_t *ram,uint32_t a){
    uint32_t bits=guest_load(ram,4,a);float v;memcpy(&v,&bits,4);return v;
}
static inline void guest_put_float(uint8_t *ram,uint32_t a,double v){
    float f=(float)v;uint32_t bits;memcpy(&bits,&f,4);guest_store(ram,4,a,bits);
}
static inline void guest_push(uint8_t *ram,CPU *s,uint32_t v){
    s->r[ESP]-=4;guest_store(ram,4,s->r[ESP],v);
}
static inline uint32_t guest_pop(uint8_t *ram,CPU *s){
    uint32_t v=guest_load(ram,4,s->r[ESP]);s->r[ESP]+=4;return v;
}
#undef push32
#undef pop32
#define push32(v) guest_push(ram,p_state,(v))
#define pop32() guest_pop(ram,p_state)
#define rdm(sz,a) guest_load(ram,(sz),(a))
#define wrm(sz,a,v) guest_store(ram,(sz),(a),(v))
#define read_f32(a) guest_float(ram,(a))
#define write_f32(a,v) guest_put_float(ram,(a),(v))
#define stack_read(a) stack_read(ram,(a))
#define stack_write(a,v) stack_write(ram,(a),(v))
#define stack_push(s,v) stack_push(ram,(s),(v))
#define stack_pop(s) stack_pop(ram,(s))
#define convert_coord(s,n) convert_coord(ram,(s),(n))
