import struct, os, glob
def vlq(d,i):
    v=0
    while True:
        b=d[i];i+=1;v=(v<<7)|(b&127)
        if b<128: return v,i
def read(p):
    d=open(p,'rb').read()
    fmt,nt,div=struct.unpack('>HHH',d[8:14]); i=14; notes=[]; end=0; ts=None
    for t in range(nt):
        L=struct.unpack('>I',d[i+4:i+8])[0]; tr=d[i+8:i+8+L]; i+=8+L
        j=0;tick=0;run=0;on={}
        while j<len(tr):
            dt,j=vlq(tr,j);tick+=dt;s=tr[j]
            if s==0xFF:
                ty=tr[j+1];ln,k=vlq(tr,j+2);data=tr[k:k+ln];j=k+ln
                if ty==0x2F: end=max(end,tick)
                if ty==0x58: ts=tuple(data[:2])
                continue
            if s in (0xF0,0xF7):
                ln,k=vlq(tr,j+1); j=k+ln; continue
            if s>=0x80: run=s;j+=1
            st=run&0xF0
            if st in(0x80,0x90,0xA0,0xB0,0xE0): a,b=tr[j],tr[j+1];j+=2
            else: a=tr[j];b=0;j+=1
            if st==0x90 and b>0: on.setdefault(a,[]).append((tick,b))
            elif st in(0x80,0x90) and on.get(a):
                t0,v=on[a].pop(0);notes.append((t0/div,a,(tick-t0)/div,v))
        end=max(end,tick)
    notes.sort()
    return notes, end/div, ts
