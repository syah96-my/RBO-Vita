"""Compile the actual allocator with a simulated 256 MiB guest.
Run from source with python checks/check-load.py cc. Pass a native compiler."""
from pathlib import Path
import os,sys,tempfile,subprocess
source=Path("core/hle.c").read_text()
body=source[source.index("#define HEAP_START"):source.index("static uint32_t scratch=")]
body=body.replace('../load_buffer.h','load_buffer.h')
test=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <setjmp.h>
#define MEM_SIZE (256u<<20)
static uint8_t *gmem;
static uint32_t g_cur_ra;
static struct { uint32_t r[8]; } cpu;
enum { ESP=4 };
static jmp_buf exhausted;
#define RBO_FAIL() longjmp(exhausted,1)
static uint32_t rd32(uint32_t p){
    uint32_t v;assert(p<=MEM_SIZE-4);memcpy(&v,gmem+p,4);return v;
}
static void wr32(uint32_t p,uint32_t v){
    assert(p<=MEM_SIZE-4);memcpy(gmem+p,&v,4);
}
uint32_t ga_alloc(uint32_t,int);
''' + body + r'''
int main(void){
    gmem=calloc(1,MEM_SIZE);assert(gmem);
    const uint32_t request=18914440;
    /* The heap marker is rounded down to KiB in 0.22. Recreate the
       reported high-water mark with no spare block large enough. */
    const uint32_t target=250307u*1024;
    uint32_t pad=target-heap_top-16;
    unsigned m=ga_alloc(pad&~4095u,0);
    if(heap_top+16<target)ga_alloc(target-heap_top-16,0);
    assert(heap_top/1024==250307);
    memset(gmem+m,0x5a,4096);
    if(!setjmp(exhausted)){
        (void)ga_alloc(request,0);
        assert(!"ordinary heap should not fit this request");
    }
    puts("Ordinary allocation reproduced exhaustion at 250307 KiB.");
#ifdef LOAD_CAP
    uint32_t top=heap_top;
    g_cur_ra=0x42704a;
    for(unsigned i=0;i<1000;i++){
        uint32_t asset=file_global_alloc(request,0);
        assert(asset==LOAD_ADDR && ga_size(asset)>=request);
        wr32(asset,123);wr32(asset+request-4,456);
        uint32_t nested=file_global_alloc(2048,1);
        assert(nested>=HEAP_BASE+16 && rd32(nested)==0);
        wr32(nested,90);ga_free(nested);
        assert(rd32(asset)==123 && rd32(asset+request-4)==456);
        ga_free(asset);
        assert(heap_top==top && rd32(m)==0x5a5a5a5a);
    }
    g_cur_ra=0x47c2ae;
    cpu.r[ESP]=MEM_SIZE-1024;
    wr32(cpu.r[ESP]+20,0x47c25e);wr32(cpu.r[ESP]+28,0x47c24b);
    wr32(cpu.r[ESP]+40,0x4271e7);
    uint32_t a=file_heap_alloc(8<<20,1);
    assert(a==LOAD_ADDR && ga_size(a)==(8<<20) && rd32(a)==0);
    uint32_t b=file_heap_alloc(1<<20,0);
    assert(b!=a && load_busy==1);ga_free(b);ga_free(a);
    wr32(cpu.r[ESP]+40,0x43a567);
    b=file_heap_alloc(1<<20,0);assert(b!=a);ga_free(b);
    assert(heap_top==top);
    printf("Passed 1000 repeated full loads, overlap, zeroing and caller checks. Uses=%u\n",load_reuses);
#endif
    free(gmem);
}
'''
with tempfile.TemporaryDirectory() as temp:
    path=Path(temp)/'load.c'
    path.write_text(test)
    exe=path.with_suffix('.exe' if os.name=='nt' else '.out')
    subprocess.run([*(sys.argv[1:] or ['cc']),'-O2','-I.',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

