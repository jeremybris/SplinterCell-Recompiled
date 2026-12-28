"""Prints functions of analysis/asm.txt (the recompiler's x86 comments) with the text they name.
usage: asm.py <hex function> [...], or asm.py callers <hex function> [...]"""
import re,struct,sys,os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
d=open('assets/default.xbe','rb').read()
base,=struct.unpack_from('<I',d,0x104);n,=struct.unpack_from('<I',d,0x11c);sh,=struct.unpack_from('<I',d,0x120)
S=[struct.unpack_from('<5I',d,sh-base+i*56) for i in range(n)]
def text(v):
    for f,a,vs,r,rs in S:
        if a<=v<a+rs:
            b=d[r+v-a:r+v-a+120]; t=b.decode('utf-16le','replace').split('\0')[0]
            if len(t)>1 and t.isascii() and t.isprintable(): return ' ;"%s"'%t
            if len(b)>=4:
                x,=struct.unpack_from('<f',b); return ' ;=%g'%x if 1e-3<abs(x)<1e6 else ''
    return ''
F={};cur=None
for l in open('analysis/asm.txt'):
    if l.startswith('FUNC'): cur=l[5:].strip(); F[cur]=[]
    else: F[cur].append(l.rstrip())
if sys.argv[1]=='callers':
    for a in sys.argv[2:]: print(a,[(f,l[:8]) for f,L in F.items() for l in L if re.search(r'call 0x0*%s$'%a.lstrip('0'),l,re.I)])
else:
    for a in sys.argv[1:]:
        a=a.upper().zfill(8); print('=====',a)
        for l in F[a]:
            print(l+''.join(text(int(x,16)) for x in re.findall(r'0x([0-9A-F]{6,8})',l) if 'call' not in l and 0x258000<=int(x,16)<0x2D3000))
