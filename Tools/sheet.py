#!/usr/bin/env python3
# Copyright (C) 2026 jorgechavezxyz
# Contact sheet of PNG screenshots without PIL: 3x-downscaled thumbnails in a grid.
import sys, zlib, struct
def readpng(p):
    d=open(p,'rb').read(); i=8; idat=b''; w=h=0
    while i<len(d):
        n,t=struct.unpack('>I4s',d[i:i+8]); c=d[i+8:i+8+n]
        if t==b'IHDR': w,h,bd,ct=struct.unpack('>IIBB',c[:10])
        if t==b'IDAT': idat+=c
        i+=12+n
    bpp={2:3,6:4}[ct]; raw=zlib.decompress(idat); s=w*bpp; prev=bytearray(s); rows=[]; o=0
    for y in range(h):
        f=raw[o]; line=bytearray(raw[o+1:o+1+s]); o+=1+s
        for x in range(s):
            a=line[x-bpp] if x>=bpp else 0; b=prev[x]; c=prev[x-bpp] if x>=bpp else 0
            if f==1: line[x]=(line[x]+a)&255
            elif f==2: line[x]=(line[x]+b)&255
            elif f==3: line[x]=(line[x]+(a+b)//2)&255
            elif f==4:
                pp=a+b-c; pa,pb,pc=abs(pp-a),abs(pp-b),abs(pp-c)
                line[x]=(line[x]+(a if pa<=pb and pa<=pc else b if pb<=pc else c))&255
        rows.append(line); prev=line
    return w,h,bpp,rows
out,cols,files=sys.argv[1],int(sys.argv[2]),sys.argv[3:]
S=3; tw,th=160,91; n=len(files); rws=(n+cols-1)//cols
W,H=cols*tw,rws*th; img=[bytearray(W*3) for _ in range(H)]
for k,f in enumerate(files):
    w,h,bpp,rows=readpng(f); ox,oy=(k%cols)*tw,(k//cols)*th
    for y in range(min(th,h//S)):
        r=rows[y*S]
        for x in range(min(tw,w//S)):
            p=x*S*bpp; q=(ox+x)*3; img[oy+y][q:q+3]=r[p:p+3]
raw=b''.join(b'\0'+bytes(r) for r in img)
def ch(t,c): return struct.pack('>I',len(c))+t+c+struct.pack('>I',zlib.crc32(t+c))
open(out,'wb').write(b'\x89PNG\r\n\x1a\n'+ch(b'IHDR',struct.pack('>IIBBBBB',W,H,8,2,0,0,0))+ch(b'IDAT',zlib.compress(raw))+ch(b'IEND',b''))
