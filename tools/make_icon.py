#!/usr/bin/env python3
"""Programmsymbol von Halma: drei Figuren (rot, gelb, blau) auf Holz.

Zeichnet icon/icon_halma.pcx (64 x 40) und icon/icon_halma48.pcx (48 x 30) als
8-Bit-PCX; Index 0 = durchsichtig, 1 .. 16 = GEOS-Farbe + 1. Nach dem Skript von
Halma fuer FreeGEOS.
Aufruf: python3 tools/make_icon.py
Copyright 2026 Johannes Moeller, Syhra - Apache License 2.0"""
from pathlib import Path
from PIL import Image, ImageDraw
import numpy as np
import struct

EGA = [(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),
       (85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
S = 8                                           # Ueberabtastung

def pawn(p, x, base, h, col):
    """Figur: x = Mitte, base = Fuss, h = Hoehe; col = Farbe, Schatten, Licht"""
    w = h*.62; d = ImageDraw.Draw(p); s = S; o = max(.9, h/34)
    def shape(g, c):
        d.ellipse([(x-w/2-g)*s,(base-h*.20-g)*s,(x+w/2+g)*s,(base+g)*s], fill=c)
        d.polygon([((x-w*.46-g)*s,(base-h*.12)*s),((x-w*.13-g)*s,(base-h*.66)*s),
                   ((x+w*.13+g)*s,(base-h*.66)*s),((x+w*.46+g)*s,(base-h*.12)*s)], fill=c)
        r = h*.18; cy = base-h+r
        d.ellipse([(x-r-g)*s,(cy-r-g)*s,(x+r+g)*s,(cy+r+g)*s], fill=c)
    shape(o, 0); shape(0, col[0])
    d.polygon([((x+w*.10)*s,(base-h*.10)*s),((x+w*.05)*s,(base-h*.62)*s),((x+w*.13)*s,(base-h*.62)*s),((x+w*.46)*s,(base-h*.12)*s)], fill=col[1])
    d.polygon([((x-w*.30)*s,(base-h*.12)*s),((x-w*.09)*s,(base-h*.60)*s),((x-w*.02)*s,(base-h*.60)*s),((x-w*.12)*s,(base-h*.12)*s)], fill=col[2])
    r = h*.055; d.ellipse([(x-h*.08-r)*s,(base-h*.88-r)*s,(x-h*.08+r)*s,(base-h*.88+r)*s], fill=15)
    e = h*.034                                  # Augen
    if h > 17:
        for k in (-1,1): d.ellipse([(x+k*h*.065-e)*s,(base-h*.80-e)*s,(x+k*h*.065+e)*s,(base-h*.80+e*1.6)*s], fill=0)

def small(p, w, h):
    """auf Zielgroesse: haeufigste Farbe je Punkt, 255 = durchsichtig"""
    a = np.array(p).reshape(h,S,w,S).transpose(0,2,1,3).reshape(h,w,S*S); out = np.zeros((h,w),int)
    for y in range(h):
        for x in range(w):
            v,c = np.unique(a[y,x],return_counts=True); out[y,x] = v[np.argmax(c)]
    return np.where(out == 255, -1, out)

RED,YEL,BLU = (12,4,15),(14,6,15),(9,1,11)
def icon(w, h):
    p = Image.new('L', (w*S,h*S), 255)
    f = h/40; d = ImageDraw.Draw(p)
    board = [(8,39),(16,25),(49,25),(57,39)]    # ein Stueck Brett
    d.polygon([(x*f*S,y*f*S) for x,y in board], fill=0)
    d.polygon([(x*f*S,y*f*S) for x,y in [(10,38),(17.2,26),(47.8,26),(55,38)]], fill=6)
    for x,y in ((21,29),(32.5,29),(44,29)): d.ellipse([(x-2.4)*f*S,(y-1.3)*f*S,(x+2.4)*f*S,(y+1.3)*f*S], fill=0)
    pawn(p, 21*f, 32*f, 27*f, YEL); pawn(p, 44*f, 32*f, 27*f, BLU); pawn(p, 32.5*f, 38*f, 35*f, RED)
    return small(p, w, h)

def rle(row):
    out, i = bytearray(), 0
    while i < len(row):
        n = 1
        while i+n < len(row) and row[i+n] == row[i] and n < 63: n += 1
        out += bytes((0xC0|n, row[i])) if n > 1 or row[i] >= 0xC0 else bytes((row[i],)); i += n
    return out

root = Path(__file__).resolve().parent.parent; pal = bytearray(768)
for i, rgb in enumerate(EGA): pal[3*i+3:3*i+6] = bytes(rgb)
for w, h, name in ((64,40,'icon_halma'),(48,30,'icon_halma48')):
    img = (icon(w, h)+1).tolist()
    hdr = struct.pack('<BBBBHHHHHH',10,5,1,8,0,0,w-1,h-1,72,72)+b'\0'*48+bytes((0,1))+struct.pack('<HH',w,1)+b'\0'*58
    (root/('icon/%s.pcx'%name)).write_bytes(hdr+b''.join(rle(r) for r in img)+b'\x0c'+bytes(pal))
