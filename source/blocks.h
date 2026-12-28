#pragma once
#include "cpu.h"
#include <string.h>
typedef unsigned (*block_fn)(CPU *state);
extern block_fn rbo_blocks[0x85000];
void init_blocks(void);
extern uint32_t rbo_slow_count;

#ifdef CHECK_BLOCKS
void audit_store(uint32_t addr,unsigned size);
static inline void log8(uint32_t a,uint8_t v){audit_store(a,1);wr8(a,v);}
static inline void log16(uint32_t a,uint16_t v){audit_store(a,2);wr16(a,v);}
static inline void log32(uint32_t a,uint32_t v){audit_store(a,4);wr32(a,v);}
#define wr8 log8
#define wr16 log16
#define wr32 log32
#endif
static inline double read_f32(uint32_t a){
    uint32_t bits=rd32(a);float v;
    memcpy(&v,&bits,4);return v;
}
static inline double read_f64(uint32_t a){
    if(a>MEM_SIZE-8)gfault("double read",a);
    double v;memcpy(&v,gmem+a,8);return v;
}
static inline void write_f32(uint32_t a,double v){
    float val=v;uint32_t bits;
    memcpy(&bits,&val,4);wr32(a,bits);
}
static inline void write_f64(uint32_t a,double v){
    if(a>MEM_SIZE-8)gfault("double write",a);
#ifdef CHECK_BLOCKS
    audit_store(a,8);
#endif
    memcpy(gmem+a,&v,8);
}
