"""Run with python checks/check-sort.py cc from source/. GCC or Clang."""
from pathlib import Path
import subprocess, tempfile, sys
root = Path(__file__).resolve().parents[1]
s = (root / 'core/hooks_ex.h').read_text()
s = s[s.index('static void flags_cmp'):s.index('/* ---- 0x413200')]
legacy = s[s.index('static int sort_native'):].replace('sort_native', 'reference')
legacy = legacy[:legacy.index('    if((pcnt-pspc')] + legacy[legacy.index('    wr32(pspc,0);'):]
test = r'''
#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
enum {EAX,ECX,EDX,EBX,ESP,EBP,ESI,EDI};
typedef struct {uint32_t r[8],CF,ZF,SF,OF,PF,AF;} State;
static State cpu;
static uint8_t gmem[0x24b41c8+12];
static int range_ok(uint32_t a,uint64_t n){return a+n<=sizeof(gmem);}
static void wr32(uint32_t a,uint32_t v){memcpy(gmem+a,&v,4);}
static uint32_t rd32(uint32_t a){uint32_t v;memcpy(&v,gmem+a,4);return v;}
static unsigned seed=11999;
static unsigned rnd(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
''' + s + legacy + r'''
int main(void){
    enum {SP=128, TABLE=1024, OUT=5120, SCRATCH=0x24b41c8, LEN=6144};
    uint8_t start[LEN],ref[LEN],tmp[12],rtmp[12];
    for(unsigned trial=0;trial<10000;trial++){
        for(unsigned j=0;j<LEN;j+=4)wr32(j,rnd());
        for(unsigned j=0;j<12;j+=4)wr32(SCRATCH+j,rnd());
        for(unsigned j=0;j<8;j++)cpu.r[j]=rnd();
        wr32(SP+4,TABLE);wr32(SP+8,OUT);
        wr32(SP+12,trial%2?400:404);wr32(SP+16,trial%2?404:400);
        for(unsigned i=0;i<40;i++){
            unsigned a=TABLE+92*i;
            wr32(a+52,trial%2?i<trial%41:rnd()%5);
            wr32(a+56,trial%2?1:rnd()%8);
            wr32(a+40,trial%2 || rnd()%11 ? 0:65535);
            gmem[a+60]=trial%7==0 ? 40-i:trial%7==1 ? 0:rnd();
        }
        State initial=cpu;
        memcpy(start,gmem,LEN);memcpy(tmp,gmem+SCRATCH,12);
        assert(reference(SP));
        State expected=cpu;
        memcpy(ref,gmem,LEN);memcpy(rtmp,gmem+SCRATCH,12);
        memcpy(gmem,start,LEN);memcpy(gmem+SCRATCH,tmp,12);
        cpu=initial;
        assert(sort_native(SP));
        assert(!memcmp(&cpu,&expected,sizeof(cpu)));
        assert(!memcmp(ref,gmem,LEN) && !memcmp(rtmp,gmem+SCRATCH,12));
    }
    puts("PASS - 10000 layer lists, registers, flags, stack, output and scratch");
}
'''
with tempfile.TemporaryDirectory(dir='.') as tmp:
    src = Path(tmp).resolve() / 'test.c'
    src.write_text(test)
    exe = src.with_suffix('.exe')
    subprocess.run((sys.argv[1:] or ['cc']) + ['-O2', '-I', str(root / 'core'), str(src), '-o', str(exe)],check=True)
    subprocess.run([str(exe)],check=True)

