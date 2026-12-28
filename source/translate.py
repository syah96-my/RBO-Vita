"""Translate profiled basic blocks of the supplied English EX3 build into C.
Run after prepare.py with the path to the user's copy of RBO_Ex3.exe.
Only addresses are shipped with the source. Unknown paths stay interpreted.
"""
import re, sys, zlib
from pathlib import Path
import capstone
from capstone.x86 import X86_OP_IMM, X86_OP_MEM, X86_OP_REG

game=Path(sys.argv[1]).read_bytes()
if len(game)!=671948 or zlib.crc32(game)!=0x3dbfcc81:
    sys.exit("Requires the same English EX3 executable as runner.c")
out=Path("native")
out.mkdir(exist_ok=True)
core=Path("core/cpu.c").read_text()
hooks=Path("core/hooks.c").read_text()
# The installed native hooks replace the first five bytes of these functions.
patches={int(x,16)+n for x in re.findall(r'#define F_\w+\s+(0x\w+?)u\b',hooks) for n in range(5)}
decoder=capstone.Cs(capstone.CS_ARCH_X86,capstone.CS_MODE_32)
decoder.detail=True

# Reuse exactly the register, x87 and flag rules in the reference engine.
ops='#include "blocks.h"\n#include <math.h>\n#include <string.h>\n'
ops+=core[core.index("typedef int64_t unaligned"):core.index('#include "state.h"')]
ops+=core[core.index("/* ---------- register access"):core.index("/* ---------- decode state")]
ops+=core[core.index("/* ---------- x87"):core.index("static void fst80")]
ops=ops.replace("static uint32_t alu(","static inline __attribute__((always_inline)) uint32_t alu(")
ops=ops.replace("static int cond(","static inline __attribute__((always_inline)) int cond(")
# Give the optimiser an explicit non-aliasing CPU pointer. Guest memory
# and the interpreter's register file are separate allocations.
stateful="getreg setreg push32 pop32 push16 pop16 setszp alu alu32 incdec cond get_eflags set_eflags shiftop fpush fpop fcmp_set fcomi_set fround get_fsw".split()
for helper in stateful:
    prefix=r'\b'+helper+r'\('
    ops=re.sub(prefix,helper+'(p_state,',ops)
    ops=ops.replace(helper+'(p_state,void)',helper+'(CPU *p_state)')
    ops=ops.replace(helper+'(p_state,)',helper+'(p_state)')
    ops=re.sub(r'^(static [^\n{]*?\b'+helper+r'\()p_state,',r'\1CPU *p_state,',ops,flags=re.M)
ops='#include "blocks.h"\n#define cpu (*p_state)\n'+ops+'\n#include "fast_ops.h"\n'
for helper in stateful:
    ops+=f'#define {helper}(...) {helper}(p_state, ##__VA_ARGS__)\n'
# ALU expands after the helper macros have been defined.
ops=re.sub(r'^#define ALU\(.*$', '#define ALU(op,a,b,sz) ((sz)==4?alu32((op),(a),(b)):alu((op),(a),(b),(sz)))',ops,flags=re.M)
ops+='#include "native_memory.h"\n'
(out/"ops.h").write_text(ops)
regs={s:i for group in ("eax ecx edx ebx esp ebp esi edi","ax cx dx bx sp bp si di","al cl dl bl ah ch dh bh") for i,s in enumerate(group.split())}
arith="add or adc sbb and sub xor cmp".split()
def u(x):return hex(x & 0xffffffff)+'u'
def emit(ins):
    m,op,raw=ins.mnemonic,ins.operands,ins.bytes
    pc=ins.address
    nxt=pc+ins.size
    def reg(n):return regs[ins.reg_name(n)]
    def ea(o):
        a=o.mem
        if a.segment:raise ValueError()
        parts=[u(a.disp)]
        if a.base:parts.append('cpu.r[%d]'%reg(a.base))
        if a.index:parts.append('cpu.r[%d]*%du'%(reg(a.index),a.scale))
        return '('+'+'.join(parts)+')'
    def read(o):
        if o.type==X86_OP_IMM:return u(o.imm)
        if o.type==X86_OP_REG:return f'getreg({o.size},{reg(o.reg)})'
        if o.type==X86_OP_MEM:return f'rdm({o.size},{ea(o)})'
        raise ValueError()
    def write(o,v):
        if o.type==X86_OP_REG:return f'setreg({o.size},{reg(o.reg)},{v});'
        if o.type==X86_OP_MEM:return f'wrm({o.size},{ea(o)},{v});'
        raise ValueError()
    if raw==b'\xf3\xa5':return 'small_copy(p_state);'
    if ins.addr_size!=4 or any(x in ins.prefix for x in (0xf0,0xf2,0xf3,0x64,0x65)):return
    if 0xd8<=raw[0]<=0xdf:
        code,b=raw[:2]
        r,i=(b>>3)&7,b&7
        if b<192:
            a=ea(op[0])
            if code in (0xd8,0xdc,0xda,0xde):
                v={0xd8:'read_f32',0xdc:'read_f64',0xda:'(double)(int32_t)rd32',0xde:'(double)(int16_t)rd16'}[code]+'('+a+')'
                if r in (2,3):return 'fcmp_set(ST(0),'+v+');'+('fpop();' if r==3 else '')
                return f'ST(0)=farith({r},ST(0),{v});'
            if code in (0xd9,0xdd):
                size=32 if code==0xd9 else 64
                if r==0:return f'fpush(read_f{size}({a}));'
                if r in (2,3):return f'write_f{size}({a},ST(0));'+('fpop();' if r==3 else '')
                if code==0xd9 and r==5:return f'cpu.fcw=rd16({a});'
                if code==0xd9 and r==7:return f'wr16({a},cpu.fcw);'
            if code==0xdf and r==5:return f'fpush(read_i64({a}));'
            if code in (0xdb,0xdf) and r==0:
                sz=32 if code==0xdb else 16
                return f'fpush((int{sz}_t)rd{sz}({a}));'
            return
        if code==0xde and b==0xd9:return 'fcmp_set(ST(0),ST(1));fpop();fpop();'
        if code==0xd8:
            if r in (2,3):return f'fcmp_set(ST(0),ST({i}));'+('fpop();' if r==3 else '')
            return f'ST(0)=farith({r},ST(0),ST({i}));'
        if code in (0xdc,0xde) and r not in (2,3):
            rr=r^1 if r>=4 else r
            return f'ST({i})=farith({rr},ST({i}),ST(0));'+('fpop();' if code==0xde else '')
        if code==0xdd and r in (2,3):return f'ST({i})=ST(0);'+('fpop();' if r==3 else '')
        if code==0xdf and b==0xe0:return 'setreg(2,EAX,get_fsw());'
        if code==0xd9:
            if r==0:return f'fpush(ST({i}));'
            if r==1:return f'{{double t=ST(0); ST(0)=ST({i}); ST({i})=t;}}'
            return {0xe0:'ST(0)=-ST(0);',0xe1:'ST(0)=fabs(ST(0));',0xee:'fpush(0);',
                    0xe8:'fpush(1);',0xfe:'ST(0)=sin(ST(0));',0xff:'ST(0)=cos(ST(0));',
                    0xe4:'fcmp_set(ST(0),0.0);',0xfa:'ST(0)=sqrt(ST(0));'}.get(b)
        return
    if any(o.size not in (1,2,4) for o in op):return
    if m in ('mov','movzx','movsx','lea'):
        v=ea(op[1]) if m=='lea' else read(op[1])
        if m=='movsx':v=f'(uint32_t)(int32_t)(int{8*op[1].size}_t)'+v
        return write(op[0],v)
    if m=='push' and op[0].size==4:return 'push32('+read(op[0])+');'
    if m=='pop' and op[0].size==4 and op[0].type==X86_OP_REG:return write(op[0],'pop32()')
    if m=='leave' and raw[0]==0xc9:return 'cpu.r[ESP]=cpu.r[EBP];cpu.r[EBP]=pop32();'
    if m in arith or m=='test':
        k=4 if m=='test' else arith.index(m)
        v=f'ALU({k},{read(op[0])},{read(op[1])},{op[0].size})'
        return v+';' if m in ('cmp','test') else write(op[0],v)
    if m in ('inc','dec'):return write(op[0],f'incdec({int(m=="dec")},{read(op[0])},{op[0].size})')
    if m in ('shl','shr','sar'):
        k={'shl':4,'shr':5,'sar':7}[m]
        return write(op[0],f'shiftop({k},{read(op[0])},{read(op[1])},{op[0].size})')
    if m=='neg':return write(op[0],f'ALU(5,0,{read(op[0])},{op[0].size})')
    if m=='not':return write(op[0],'~'+read(op[0]))
    if m=='imul' and len(op)>=2 and op[0].size==4:
        return '{int64_t p=(int64_t)(int32_t)'+read(op[-2])+'*(int32_t)'+read(op[-1])+';cpu.CF=cpu.OF=(int32_t)p!=p;'+write(op[0],'(uint32_t)p')+'}'
    if m=='xchg' and all(o.type==X86_OP_REG for o in op):
        return '{uint32_t v='+read(op[0])+';'+write(op[0],read(op[1]))+write(op[1],'v')+'}'
    if m in ('mul','imul') and len(op)==1 and op[0].size==4:
        val=read(op[0])
        prod=('(int64_t)(int32_t)cpu.r[EAX]*(int32_t)'+val if m=='imul' else '(uint64_t)cpu.r[EAX]*'+val)
        test='(int64_t)(int32_t)p!=(int64_t)p' if m=='imul' else '(p>>32)!=0'
        return '{uint64_t p='+prod+';cpu.r[EAX]=p;cpu.r[EDX]=p>>32;cpu.CF=cpu.OF='+test+';}'
    if m=='div' and op[0].size==4:return f'unsigned_divide(p_state,{read(op[0])},{u(pc)});'
    if m=='cdq':return 'cpu.r[EDX]=-(cpu.r[EAX]>>31);'
    if m=='idiv' and op[0].size==4:return f'signed_divide(p_state,(int32_t){read(op[0])},{u(pc)});'
    if raw[0]==15 and 0x90<=raw[1]<=0x9f:return write(op[0],f'cond({raw[1]&15})')
    if m=='nop':return '(void)0;'
    if 0x66 in ins.prefix:return
    if m=='call':return '{uint32_t dst='+read(op[0])+';push32('+u(nxt)+');cpu.eip=dst;}'
    if m=='ret':return 'cpu.eip=pop32();'+('cpu.r[ESP]+='+read(op[0])+';' if op else '')
    if m=='jmp':return 'cpu.eip='+read(op[0])+';'
    if 0x70<=raw[0]<=0x7f or (raw[0]==15 and 0x80<=raw[1]<=0x8f):
        cc=raw[raw[0]==15]&15
        return f'cpu.eip=cond({cc})?{read(op[0])}:{u(nxt)};'

decoded={}
rows={}
starts=set()
targets={}
for line in Path('hot.txt').read_text().splitlines():
    pc=int(line,16)
    assert 0x401000<=pc<0x486000
    off=pc-0x400000
    ins=next(decoder.disasm(game[off:off+15],pc,1),None)
    if not ins or any(pc+i in patches for i in range(ins.size)):continue
    try:s=emit(ins)
    except (KeyError,ValueError):continue
    if not s:continue
    end='cpu.eip=' in s
    if end and ins.mnemonic!='ret' and ins.operands[0].type==X86_OP_IMM:
        dest=ins.operands[0].imm
        starts.add(dest)
        targets[pc]=(ins.mnemonic,dest)
    decoded[pc]=ins
    rows[pc]=(s,pc+ins.size,end)

# A dispatch boundary is also a safe point for the guest scheduler.
starts.update(int(x,16) for x in Path('paths.txt').read_text().split())
blocks=[]
for pc in sorted(rows):
    if blocks and not blocks[-1][-1][3] and blocks[-1][-1][2]==pc and pc not in starts and len(blocks[-1])<32:
        blocks[-1].append((pc,*rows[pc]))
    else:blocks.append([(pc,*rows[pc])])
heads={int(line.split()[0],16) for line in Path("paths.txt").read_text().splitlines() if line}
names=[]
for index in range(0,len(blocks),128):
    name=f'unit{index//128:03d}'
    names.append(name)
    lines=['#include "ops.h"']
    init=[]
    # Link neighbouring jumps and short leaf calls without leaving ARM code.
    # Keep a hard instruction budget so a loop cannot starve another thread.
    for k in range(index,min(index+128,len(blocks)),16):
        group={b[0][0]:b for b in blocks[k:k+16]}
        key=next(iter(group))
        def edge(dest):
            if dest in group and dest not in heads:
                return f'goto L{dest:x};'
            return f'cpu.eip={u(dest)}; return n;'
        lines.append(f'static unsigned b{key:x}(CPU *restrict p_state){{')
        lines.append('    uint8_t *const ram=gmem;')
        lines.append('    unsigned n=0; switch(cpu.eip){')
        for pc in group:
            lines.append(f'    case {u(pc)}: goto L{pc:x};')
            init.append(f'    rbo_blocks[{u(pc-0x401000)}]=b{key:x};')
        lines.append('    default: return 0;}')
        for pc,block in group.items():
            lines.append(f'L{pc:x}:')
            addr,last,nxt,ends=block[-1]
            kind,dest=targets.get(addr,('',None))
            is_ftol=kind=='call' and dest==0x47c4ec
            cost=len(block)+int(is_ftol)
            lines.append(f'    if(n>{256-cost}){{cpu.eip={u(pc)};return n;}}')
            for j,(a,s,_,_) in enumerate(block[:-1] if ends else block):
                if s.startswith('small_copy'):
                    lines.append(f'    if(cpu.r[ECX]>32){{cpu.eip={u(a)}; return n+{j};}}')
                lines.append('    '+s)
            lines.append(f'    n+={cost};')
            if is_ftol:
                lines.append(f'    if(cpu.r[ESP]<36 || cpu.r[ESP]>MEM_SIZE || gmem[0x47c4ec]!=0xe9){{{last}return n-1;}}')
                lines.append(f'    convert_coord(p_state,{u(nxt)}); '+edge(nxt))
            elif not ends:lines.append('    '+edge(nxt))
            elif kind=='jmp':lines.append('    '+edge(dest))
            elif kind=='call':
                lines.append(f'    push32({u(nxt)}); '+edge(dest))
            elif kind:
                cond=last.split('=')[1].split('?')[0]
                lines.append('    if('+cond+'){'+edge(dest)+'} '+edge(nxt))
            else:lines.append('    '+last+'return n;')
        lines.append('}')
    lines+=['void init_'+name+'(void){']+init+['}']
    (out/(name+'.c')).write_text('\n'.join(lines)+'\n')
# Hot paths come from recorded execution. An unexpected jump, call, or
# return always leaves the path via the actual guest address. No speculative
# reads or writes take place on an untaken branch.
by_pc={b[0][0]:b for b in blocks}
paths=[]
for route in Path('paths.txt').read_text().splitlines():
    path=[int(x,16) for x in route.split()]
    if path:
        if path[-1] in by_pc and targets.get(by_pc[path[-1]][-1][0])==('call',0x47c4ec):
            path.append(0x47c4ec)
        paths.append(path)
numeric={0x412b40,0x412f00,0x4121c0,0x413200,0x412da0}
# The compiler knows the maximum ESP displacement on a straight path.
# If the path assigns an arbitrary value to ESP, retain per-access checks.
def stack_window(path):
    delta=0
    for pc in path:
        if pc==0x47c4ec:delta+=4;continue
        if pc in numeric:
            # Direct cdecl hooks that reach their predicted return pop 4.
            delta+=4
            continue
        for a,body,nxt,end in by_pc[pc]:
            ins=decoded[a]
            m=ins.mnemonic
            if m in ('push','call'):delta+=4
            elif m=='ret':delta+=4+(abs(ins.operands[0].imm) if ins.operands else 0)
            elif m=='pop':
                if ins.reg_name(ins.operands[0].reg)=='esp':return 0
                delta+=4
            elif any(ins.reg_name(r) in ('sp','esp') for r in ins.regs_access()[1]):
                if m not in ('add','sub') or ins.operands[1].type!=X86_OP_IMM:return 0
                delta+=abs(ins.operands[1].imm)
    return delta+544 if delta<2048 else 0

# Only literal [esp+disp] accesses within the proven window. Indexed,
# segmented and dynamically computed addresses keep their original checks.
def fold_stack(lines,path):
    if len(lines)<10:return lines
    bound=stack_window(path)
    if not bound:return lines
    s='\n'.join(lines)
    expr=r'(\(0x[0-9a-f]+u\+cpu\.r\[4\]\))'
    def direct(m):
        adr=m[2]
        if int(adr.split('u')[0][1:],16)>508:return m[0]
        return ('stack_read(' if m[1]=='rdm' else 'stack_write(')+adr
    s=re.sub(r'(rdm|wrm)\(4,'+expr,direct,s)
    s=s.replace('push32(','stack_push(p_state,').replace('pop32()','stack_pop(p_state)')
    n=s.count('stack_')
    if n<3:return lines
    check=f'    if(__builtin_expect(cpu.r[ESP]-{bound}u>MEM_SIZE-{2*bound}u,0))return 0;'
    return [check]+s.splitlines()

for index in range(0,len(paths),16):
    name=f'trace{index//16:03d}'
    names.append(name)
    lines=['#include "ops.h"']
    init=[]
    if any(set(route)&{0x44de60,0x44dc70,0x45046f} for route in paths[index:index+16]):
        lines.append('#include "sprite_fast.h"')
    for path in paths[index:index+16]:
        key=path[0]
        assert key in by_pc
        init.append(f'    rbo_blocks[{u(key-0x401000)}]=t{key:x};')
        # A numeric hook can access global CPU state so do not use restrict
        # when a path contains one of these calls.
        qual='' if numeric.intersection(path) else 'restrict '
        lines.append(f'static unsigned t{key:x}(CPU *{qual}p_state){{')
        lines.append('    uint8_t *const ram=gmem;')
        start_line=len(lines)
        cost=0
        for idx,pc in enumerate(path):
            # Both projection traces enter the fixed four-vertex loop
            # immediately after mov eax,edi / mov ecx,4. No intermediate
            # flags survive. Preserve the last popped x87 value as well.
            if pc==0x44e77b:
                if path[idx-1]!=pc:
                    assert path[idx-1:idx+5]==[0x44e771]+[pc]*4+[0x44e798]
                    assert len(by_pc[pc])==9 and len(by_pc[0x44e771])==3
                    lines+=['    {uint32_t base=cpu.r[EAX]; double last_y=0;',
                            '     #pragma GCC unroll 4',
                            '     for(unsigned j=0;j<4;j++){',
                            '        uint32_t v=base+j*32u;',
                            '        write_f32(v,read_f32(v)+read_f32(0x4862c0u));',
                            '        last_y=read_f32(v+4)+read_f32(0x4862bcu);',
                            '        write_f32(v+4,last_y);',
                            '     }',
                            '     ST(7)=last_y;',
                            '     cpu.r[EAX]=ALU(0,base+96u,32u,4);',
                            '     cpu.r[ECX]=incdec(1,1u,4);',
                            '    }']
                cost+=9
                continue
            # Same exit and instruction charge as the generated path.
            # Keep the ordinary trace in place for unusual inputs.
            if pc==0x44de60 and idx==0:
                assert path[1:17]==[int(x,16) for x in
                    '44deba 47c4ec 44debf 47c4ec 44dee3 47c4ec 44df08 47c4ec 44df2f 44f987 44df40 44df92 44dfcf 44e008 47c4ec 44e00f'.split()]
                lines.append('    if(sprite_colors(p_state))goto colors_done;')
            if pc==0x44f9ad and key==0x44de60:
                assert cost==166
                lines.append('colors_done:;')
            if pc==0x44dc70:
                assert path[idx+13]==0x44dd9a
                rect_start=cost
                lines.append('    if(sprite_rect(p_state))goto rect_done;')
            if pc==0x44dd9a and 0x44dc70 in path[:idx]:
                assert cost-rect_start==66, cost-rect_start
                lines.append('rect_done:;')
            if pc==0x45046f and idx==0:
                lines.append('    {unsigned n=sprite_layers(p_state);if(n)return n;}')
            follow=path[idx+1] if idx+1<len(path) else None
            if pc in numeric:
                lines+=['#ifdef CHECK_BLOCKS',f'    cpu.eip={u(pc)};return {cost};','#else',
                    f'    if(!rbo_blocks[{u(pc-0x401000)}]){{cpu.eip={u(pc)};return {cost};}}',
                    f'    cpu.eip={u(pc)}; rbo_blocks[{u(pc-0x401000)}](p_state);','#endif']
                cost+=1
            elif pc==0x47c4ec:
                assert idx and targets[by_pc[path[idx-1]][-1][0]]==('call',pc)
                cost+=1
                continue
            else:
                b=by_pc[pc]
                addr,last,nxt,ends=b[-1]
                kind,dest=targets.get(addr,('',None))
                for a,s,_,_ in b[:-1] if ends else b:
                    if s.startswith('small_copy'):
                        lines.append(f'    if(cpu.r[ECX]>32){{cpu.eip={u(a)};return {cost};}}')
                    lines.append('    '+s)
                    cost+=1
                if ends:
                    cost+=1
                    if kind=='call' and dest==follow==0x47c4ec:
                        lines.append(f'    if(cpu.r[ESP]<36 || cpu.r[ESP]>MEM_SIZE || gmem[0x47c4ec]!=0xe9){{{last}return {cost};}}')
                        lines.append(f'    convert_coord(p_state,{u(nxt)});')
                        if idx+2<len(path):assert path[idx+2]==nxt
                        else:lines.append(f'    cpu.eip={u(nxt)};')
                        continue
                    if kind=='call' and dest==follow:
                        lines.append(f'    push32({u(nxt)});')
                        continue
                    if kind=='jmp' and dest==follow:continue
                    if kind and kind not in ('call','jmp') and follow in (dest,nxt):
                        cond=last.split('=')[1].split('?')[0]
                        if follow==dest:cond='!'+cond
                        lines.append(f'    if(__builtin_expect({cond},0)){{cpu.eip={u(nxt if follow==dest else dest)};return {cost};}}')
                        continue
                    lines.append('    '+last)
                elif follow==nxt:continue
                else:lines.append(f'    cpu.eip={u(nxt)};')
            if follow:
                lines.append(f'    if(__builtin_expect(cpu.eip!={u(follow)},0))return {cost};')
        lines[start_line:]=fold_stack(lines[start_line:],path)
        assert 0<cost<=256
        lines.append(f'    return {cost};\n}}')
        if key==0x441cf3:
            assert path[-1]==0x41340b
            lines+=['#define POSE_COST '+str(cost),'#include "pose.h"']
            init.append('    rbo_blocks[0x40cf3]=pose_cached;')
    lines+=['void init_'+name+'(void){']+init+['}']
    (out/(name+'.c')).write_text('\n'.join(lines)+'\n')
print('Linked',len(paths),'profiled paths')

(out/'table.c').write_text('#include "blocks.h"\nblock_fn rbo_blocks[0x85000];\nvoid init_blocks(void){\n'+''.join('    extern void init_'+n+'(void);init_'+n+'();\n' for n in names)+'}\n')
(out/'units.mk').write_text('UNITS='+' '.join('native/'+n+'.o' for n in names+['table'])+'\n')
print('Compiled',len(rows),'instructions in',len(blocks),'blocks')

