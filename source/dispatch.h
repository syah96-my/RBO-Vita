/* Included at the interpreter dispatch loop after the original opcode handlers. */
#include "../blocks.h"
uint32_t rbo_slow_count;
unsigned rbo_misses[0x85000/256];
static inline void original_instruction(void){
    fastfn f=fast_tab[gmem[cpu.eip]];
    if(f){uint32_t op=gmem[cpu.eip++];f(op);}
    else step();
}
#ifdef CHECK_BLOCKS
/* Host verification only. Replay each translated block from identical state.
   Roll back even overlapping writes in reverse order before replaying. */
static struct { uint32_t addr,size; uint8_t old[8],result[8]; } log_store[8192];
static unsigned num_store;
void audit_store(uint32_t addr,unsigned size){
    if(num_store>=8192||addr>MEM_SIZE-size)abort();
    log_store[num_store].addr=addr;
    log_store[num_store].size=size;
    memcpy(log_store[num_store++].old,gmem+addr,size);
}
static unsigned check_block(block_fn f){
    CPU before=cpu;
    num_store=0;
    unsigned n=f(&cpu);
    if(n>256)abort();
    CPU result=cpu;
    for(unsigned i=0;i<num_store;i++)
        memcpy(log_store[i].result,gmem+log_store[i].addr,log_store[i].size);
    for(int i=(int)num_store-1;i>=0;i--)
        memcpy(gmem+log_store[i].addr,log_store[i].old,log_store[i].size);
    cpu=before;
    for(unsigned i=0;i<n;i++){
        uint32_t at=cpu.eip;
        original_instruction();
        if(at==0x47c4ec && cpu.eip>=HLE_BASE)hle_dispatch((cpu.eip-HLE_BASE)>>2);
    }
    int diff=memcmp(&cpu,&result,sizeof cpu);
    for(unsigned i=0;i<num_store;i++)
        diff|=memcmp(log_store[i].result,gmem+log_store[i].addr,log_store[i].size);
    if(diff){
        fprintf(stderr,"Block mismatch at %08x length=%u count=%llu, expected %08x got %08x\n",
            before.eip,n,(unsigned long long)cpu.icount,cpu.eip,result.eip);
        for(size_t j=0;j<sizeof cpu;j++)
            if(((uint8_t*)&cpu)[j]!=((uint8_t*)&result)[j])fprintf(stderr,"byte %zu: %02x != %02x\n",j,((uint8_t*)&cpu)[j],((uint8_t*)&result)[j]);
        abort();
    }
    return n;
}
#endif
static inline void execute_guest(uint64_t limit,uint32_t stop_eip){
    uint32_t offset=cpu.eip-0x401000u;
    block_fn f=offset<0x85000u?rbo_blocks[offset]:NULL;
    if(f && limit-cpu.icount>=256){
#ifdef CHECK_BLOCKS
        unsigned n=check_block(f);
        if(n){cpu.icount+=n;return;}
#else
        /* Translated blocks do not read the instruction clock. Accumulate
           locally until the next scheduler boundary, callback, interpreter
           instruction or explicit stop. Never cross a slice on a block. */
        uint64_t remaining=limit-cpu.icount;
        unsigned budget=remaining>65536u?65536u:(unsigned)remaining;
        unsigned ran=0;
        do {
            unsigned n=f(&cpu);
            if(!n)break;
            ran+=n;
            uint32_t next=cpu.eip-0x401000u;
            if(budget-ran<256 || next>=0x85000u || cpu.eip==stop_eip || cpu.halted)break;
            f=rbo_blocks[next];
        }while(f);
        if(ran){cpu.icount+=ran;return;}
#endif
    }
    {
        if((++rbo_slow_count&255u)==0 && offset<0x85000u)rbo_misses[offset>>8]++;
        original_instruction();
        cpu.icount++;
    }
}
