"""Keep the port's compatibility checks without bundling x86 code samples."""
import re
import zlib

def replace_signatures(core):
    signatures = {}
    def record(match):
        name, length, body = match.groups()
        raw = bytes(int(b.strip(), 0) for b in body.split(',') if b.strip())
        assert len(raw) == int(length)
        signatures[name] = raw
        return ''
    for f in core.glob('hooks_*.h'):
        data = f.read_text(encoding='utf-8')
        data = re.sub(r'static const uint8_t (\w+)_body\[(\d+)\]=\{([^}]+)\};',record,data)
        f.write_text(data,encoding='utf-8')
    p = core/'hooks.c'
    s = p.read_text(encoding='utf-8')
    start = s.index('typedef struct { uint32_t addr; uint8_t sig[8];')
    end = s.index('static uint8_t saved[NH]', start)
    names = ['conv','rect','scan','mm4','mm3','vx','ftol','mm3b','srt','rotm']
    rows = re.findall(r'\{\s*(F_\w+),\s*\{([^}]+)\},\s*(\d+)\s*\}',s[start:end])
    assert len(rows)==len(names)
    table = []
    for key,(func,body,n) in zip(names,rows):
        assert func=='F_'+('SORT' if key=='srt' else key.upper())
        raw = bytes(int(b,0) for b in body.split(',')) if int(n) else signatures[key]
        table.append('    {%s, 0x%08xu, %d},'%(func,zlib.crc32(raw),len(raw)))
    s = s[:start]+'''typedef struct { uint32_t addr, crc, len; } Sig;
static const Sig sigs[] = {
'''+ '\n'.join(table)+'''
};
static int original_code(int i){
    const Sig *s=&sigs[i];
    uint32_t crc=~0u;
    for(uint32_t j=0;j<s->len;j++){
        crc^=gmem[s->addr+j];
        for(int k=0;k<8;k++)crc=(crc>>1)^((0u-(crc&1u))&0xedb88320u);
    }
    return ~crc==s->crc;
}
''' + s[end:]
    s=s[:s.index('static const uint8_t *const bodies[NH]')]+s[s.index('static int mm_range_ok'):]
    s=s.replace('bodies[i] ? memcmp(gmem+sigs[i].addr,bodies[i],blen[i]) : memcmp(gmem+sigs[i].addr,sigs[i].sig,sigs[i].len)','!original_code(i)')
    s=s.replace('bodies[i] ? !memcmp(gmem+at,bodies[i],blen[i]) : !memcmp(gmem+at,sigs[i].sig,sigs[i].len)','original_code(i)')
    assert 'bodies[' not in s and s.count('original_code(i)')==2
    p.write_text(s,encoding='utf-8')

