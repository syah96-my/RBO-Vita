/* Reserve one contiguous workspace in the guest's existing 256 MiB.
   Loading a large PAC entry may read it twice with smaller, longer-lived
   surface allocations between reads. General heap splitting used to
   strand the free space needed for the second read. Only the verified
   English v9 loader call sites can borrow the workspace. Its size and
   busy flag live in the guest header, just like the regular allocations. */
#pragma once
#define LOAD_CAP ((18914440u+4095u)&~4095u)
#define LOAD_ADDR (HEAP_START+16u)
#define HEAP_BASE (LOAD_ADDR+LOAD_CAP)
_Static_assert(HEAP_BASE<HEAP_END,"Guest budget too small");
unsigned load_reuses,load_busy;
static uint32_t load_alloc(uint32_t size,int zero){
    if(size<=LOAD_CAP && !rd32(HEAP_START+4)){
        uint32_t rounded=(size+4095u)&~4095u;
        wr32(HEAP_START,rounded);
        wr32(HEAP_START+4,0xA110CA7E);
        if(zero)memset(gmem+LOAD_ADDR,0,rounded);
        ++load_reuses;
        return LOAD_ADDR;
    }
    ++load_busy;
    return ga_alloc(size,zero);
}
static uint32_t file_global_alloc(uint32_t size,int zero){
    if(g_cur_ra==0x42704a && size>=(4u<<20) && size<=LOAD_CAP)
        return load_alloc(size,zero);
    return ga_alloc(size,zero);
}
static uint32_t file_heap_alloc(uint32_t size,int zero){
    /* Only borrow for image payloads via the EX3 archive reader's
       malloc call. The CRT entry alone also handles persistent data. */
    if(size>=(1u<<20) && size<=LOAD_CAP && g_cur_ra==0x47c2ae){
        uint32_t sp=cpu.r[ESP];
        if(sp<=MEM_SIZE-44 && rd32(sp+20)==0x47c25e &&
           rd32(sp+28)==0x47c24b && rd32(sp+40)==0x4271e7)
            return load_alloc(size,zero);
    }
    return ga_alloc(size,zero);
}
