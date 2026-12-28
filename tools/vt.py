"""Finds vtables: vt.py <hex function> [...] lists the vtables in the image that hold it, with the slot."""
import struct,sys,os
os.chdir(os.path.join(os.path.dirname(os.path.abspath(__file__)),'..'))
d=open('assets/default.xbe','rb').read()
base,=struct.unpack_from('<I',d,0x104);n,=struct.unpack_from('<I',d,0x11c);sh,=struct.unpack_from('<I',d,0x120)
S=[struct.unpack_from('<5I',d,sh-base+i*56) for i in range(n)]
F=set(int(l[5:],16) for l in open('analysis/asm.txt') if l.startswith('FUNC'))
for t in (int(a,16) for a in sys.argv[1:]):
    p=d.find(struct.pack('<I',t))
    while p>=0:
        for f,a,vs,r,rs in S:
            if r<=p<r+rs and not p%4:
                q=p
                while struct.unpack_from('<I',d,q-4)[0] in F: q-=4
                e=q
                while struct.unpack_from('<I',d,e)[0] in F: e+=4
                print('%X in vtable %X slot +%X:'%(t,a+q-r,p-q),*('+%X=%X'%(k-q,struct.unpack_from('<I',d,k)[0]) for k in range(q,e,4)) if e-q>4 else '')
        p=d.find(struct.pack('<I',t),p+1)
