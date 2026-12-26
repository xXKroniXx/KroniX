#!/usr/bin/env python3
"""Kontrola klipów: zakresy stawów (kostka, nadgarstek, szyja, kręgosłup) i kolana albo łokcie zgięte w złą stronę. Użycie: python3 sprawdz.py [ile wierszy]"""
import os
import sys,struct,zlib,numpy as np
d=open(os.path.join(os.path.dirname(os.path.abspath(__file__)), '../../assets/people/ruch.bin'), 'rb').read(); r=zlib.decompress(d[4:])
n,nb,ref=struct.unpack('<IIf',r[4:16]); bones=list(r[16:16+nb]); p=16+2*nb; H=[]
for i in range(n):
    nm,f,fps,fl,st=struct.unpack('<24sIfIf',r[p:p+40]); H.append((nm.split(b'\0')[0].decode(),f,fps,fl,st)); p+=40
col=nb*3+3; LIM={18:('stopa L',62),19:('stopa P',62),16:('dłoń L',80),17:('dłoń P',80),3:('głowa',60),23:('szyja',50),2:('kręgosłup',45),22:('klatka',45),9:('kolano L',150),11:('kolano P',150),5:('łokieć L',155),7:('łokieć P',155),8:('udo L',130),10:('udo P',130)}
out=[]
for nm,f,fps,fl,st in H:
    k=f*col; a=np.frombuffer(r[p:p+k],np.uint8).astype(np.uint16)|np.frombuffer(r[p+k:p+2*k],np.uint8).astype(np.uint16)<<8; p+=2*k
    a=np.cumsum(a.astype(np.int16).reshape(col,f).T.astype(np.int32),0).astype(np.int16)/32000
    for b,(bn,lim) in LIM.items():
        q=a[:,bones.index(b)*3:bones.index(b)*3+3]; s=np.linalg.norm(q,axis=1).clip(0,1); ang=np.degrees(2*np.arcsin(s))
        if ang.max()>lim: out.append((ang.max()-lim,f'{nm:14s} {bn:10s} {ang.max():4.0f}° ({(ang>lim).sum()} z {f} klatek)'))
        if b in (9,11) and q[:,0].min()<-0.09: out.append((99,f'{nm:14s} {bn} do przodu {2*np.degrees(np.arcsin(q[:,0].min())):.0f}°'))
        if b in (5,7) and q[:,0].max()>0.13: out.append((98,f'{nm:14s} {bn} w tył {2*np.degrees(np.arcsin(q[:,0].max())):.0f}°'))
out.sort(key=lambda x:-x[0]); print(len(out)); print('\n'.join(o[1] for o in out[:int(sys.argv[1]) if len(sys.argv)>1 else 60]))
