"""Laesst Halma in einem 8086-Emulator (unicorn) laufen und zeichnet
die GEOS-Aufrufe nach. Aus Wuerfelglueck 1.1."""
import re, struct
from unicorn import *
from unicorn.x86_const import *
from PIL import Image, ImageDraw, ImageFont
CS, DS, SS, HEAP = 0x1000, 0x3000, 0x2000, 0x5000
PAL = [(0,0,0),(0,0,170),(0,170,0),(0,170,170),(170,0,0),(170,0,170),(170,85,0),(170,170,170),
       (85,85,85),(85,85,255),(85,255,85),(85,255,255),(255,85,85),(255,85,255),(255,255,85),(255,255,255)]
R = {n: globals()['UC_X86_REG_'+n.upper()] for n in ('ax','bx','cx','dx','si','di','bp','sp','ds','es','cs','ss','eflags')}
VARS = 'mode phase panel game setup edit rec stone stones opts true W H bW sU sz pnl pnt pnb btnT nodeCX nodeCY numNodes who house at numPl numSt seatOf goalOf sel tgt numTgt hint cursor histN noteT full seed shapeEnd focus'.split()
s16 = lambda v: v-65536 if v > 32767 else v
class Emu:
    def __init__(self, com, mapf, vw=630, vh=440, watch=True, true=False):
        self.vw, self.vh = vw, vh; txt = open(mapf).read()
        self.sym = {m[2]: int(m[1],16) for m in re.finditer(r'^0000:([0-9a-f]{4})[*+ ]\s+(\S+)', txt, re.M)}
        size = int(re.search(r'Memory size:\s+([0-9a-f]+)', txt)[1], 16); code = open(com,'rb').read(); self.size = size
        def words(mark, n):
            p = code.index(mark)+len(mark); k = struct.unpack_from('<H', code, p)[0]; return struct.unpack_from('<%dH'%(k*n), code, p+2)
        t = words(b'GEOMETHO', 2); self.proc = dict(zip(t[::2], t[1::2]))
        t = words(b'G1VISCLS', 2); self.vis = dict(zip(t[:len(t)//2], t[len(t)//2:]))
        self.var = dict(zip(VARS, struct.unpack_from('<%dH'%len(VARS), code, self.sym['_testTab'])))
        mu = self.mu = Uc(UC_ARCH_X86, UC_MODE_16); mu.mem_map(0, 0x80000); mu.mem_write(0, b'\xcb'*0x240); mu.mem_write(CS*16, code)
        self.ini = b'[ui]\r\nx = 64K\r\n;[screen 0]\r\n[screen 0]\r\n;device = 64K\r\ndevice = '+(b'Basebox: 72 DPI 64K-color' if true else b'VGA: 640x480')+b'\r\n[mouse]\r\ndevice = 64K\r\n'; self.files = {}; self.heap = HEAP; self.nomem = False; self.blocks = []; self.wild = []; self.msgs = []; self.fonts = {}; self.area = self.text = (0,0,0); self.font = None
        self.posted = self.slept = self.ndraw = 0; self.fh = None; self.low = 0xFF00; self.port = 1; self.calls = 0
        self.newimg()
        mu.hook_add(UC_HOOK_INSN, lambda uc,p,s,v,u: None, None, 1, 0, UC_X86_INS_OUT)
        def inp(uc,p,s,u): self.port = self.port*1103515245+12345 & 0x7fffffff; return self.port>>16 & 255
        mu.hook_add(UC_HOOK_INSN, inp, None, 1, 0, UC_X86_INS_IN)
        mu.hook_add(UC_HOOK_CODE, self.kernel, begin=0, end=0x23f)
        lo = CS*16+self.sym['_KAreaColor']; dat = CS*16+int(re.search(r'^CONST2\s.*?([0-9a-f]{4}):([0-9a-f]{4})', txt, re.M)[1],16)*16
        def wr(uc, acc, a, n, val, u):
            if SS*16 <= a < SS*16+0x10000: self.low = min(self.low, a-SS*16); ok = a >= SS*16+0xF000
            else: ok = DS*16+0xAE <= a < DS*16+0xD0 or dat <= a < CS*16+size or any(p <= a and a+n <= q for p,q in self.blocks)
            if not ok: self.wild.append((hex(uc.reg_read(UC_X86_REG_IP)), hex(a)))
        self.watch = mu.hook_add(UC_HOOK_MEM_WRITE, wr) if watch else None
    def unwatch(self): self.mu.hook_del(self.watch); self.watch = None     # schneller
    def newimg(self): self.img = Image.new('RGB',(self.vw,self.vh),'white'); self.d = ImageDraw.Draw(self.img)
    def g(self, r): return self.mu.reg_read(R[r])
    def s(self, r, v): self.mu.reg_write(R[r], v)
    def cf(self, v): self.s('eflags', self.g('eflags') & ~1 | v)
    def rd(self, n, k, o=0): return bytes(self.mu.mem_read(CS*16+self.var[n]+o, k))
    def b(self, n, o=0): return self.rd(n,1,o)[0]
    def w(self, n, o=0): return s16(int.from_bytes(self.rd(n,2,o),'little'))
    def wb(self, n, v, o=0): self.mu.mem_write(CS*16+self.var[n]+o, bytes([v]))
    def zstr(self, seg, off): return bytes(self.mu.mem_read(seg*16+off,40)).split(b'\0')[0].decode()
    def kernel(self, uc, n, size, ud):
        g = self.g; self.calls += 1
        if n == 0:
            if self.nomem: self.cf(1); return
            k = g('ax'); self.blocks.append((self.heap*16, self.heap*16+k)); self.s('ax',self.heap); self.s('bx',0x77); self.cf(0); self.heap += (k+31)//16; assert self.heap <= 0x8000
        elif n == 150: self.s('bx',0x100+g('bx'))
        elif n == 169:
            if g('ax') == 0x2063: self.s('bp',0x55)
            elif g('ax') == 0x0c30: self.posted += 1
            else: self.msgs.append((g('ax'),g('si')))
        elif n == 184:
            assert 1 <= g('ax') <= 3; self.slept += g('ax'); uc.mem_write(0x46c,(int(self.slept*18.2/60)&0xffff).to_bytes(2,'little'))
        elif n == 440: self.s('ax',0); self.s('bx',0); self.s('cx',self.vw-1); self.s('dx',self.vh-1)
        elif n in (355,359):
            if g('ax')>>8 == 0x80: col = (g('ax')&255, g('bx')&255, g('bx')>>8)
            else: assert g('ax') < 16; col = PAL[g('ax')]
            if n == 355: self.area = col
            else: self.text = col
        elif n == 366: self.font = g('dx'); assert self.font in (10,12,14,18)
        elif n == 336:
            assert g('di') == 0x55; x0,y0,x1,y1 = map(s16,(g('ax'),g('bx'),g('cx'),g('dx'))); assert x1 >= x0 and y1 >= y0
            self.d.rectangle([x0,y0,x1,y1], fill=self.area)
        elif n == 330:
            assert g('di') == 0x55; raw = bytes(uc.mem_read(g('ds')*16+g('si'),g('cx'))); assert min(raw) >= 32
            x = s16(g('ax')); f = self.fonts.setdefault(self.font, ImageFont.truetype('DejaVuSans.ttf', round(self.font*.85)))
            for ch,c in zip(raw.decode('mac_roman'),raw):
                self.d.text((x,s16(g('bx'))),ch,fill=self.text,font=f); x += self.mu.mem_read(CS*16+self.sym['_bw%d'%self.font]+c-32,1)[0]
        elif n == 326:
            assert g('di') == 0x55; self.ndraw += 1; p = g('ds')*16+g('si'); w,h = struct.unpack('<HH',uc.mem_read(p,4))
            typ = bytes(uc.mem_read(p+4,2)); assert typ in (b'\0\1', b'\0\3') and w%8 == 0 and w and h, (w,h,typ)
            if typ == b'\0\3': assert w*h <= 12000; im = Image.frombytes('RGB',(w,h),bytes(uc.mem_read(p+6,w*h*3)))
            else:
                assert w*h <= 24000; px = bytes(uc.mem_read(p+6,w//2*h)); q = bytearray(w*h); q[::2] = bytes(v>>4 for v in px); q[1::2] = bytes(v&15 for v in px)
                im = Image.frombytes('P',(w,h),bytes(q)); im.putpalette(sum(PAL,())); im = im.convert('RGB')
            self.img.paste(im,(s16(g('ax')),s16(g('bx'))))
        elif n in (52,53):
            self.fh = self.zstr(g('ds'),g('dx'))
            if self.fh == 'GEOS.INI': assert n == 52; self.s('ax',6); self.cf(0); return
            if n == 53: self.files[self.fh] = b''
            self.cf(0 if self.fh in self.files else 1); self.s('ax',5)
        elif n == 58: d = (self.ini if self.fh == 'GEOS.INI' else self.files[self.fh]); short = len(d) < g('cx'); d = d[:g('cx')]; uc.mem_write(g('ds')*16+g('dx'),d); self.s('cx',len(d)); self.cf(short)
        elif n == 59: self.files[self.fh] = bytes(uc.mem_read(g('ds')*16+g('dx'),g('cx'))); self.cf(0)
        elif n == 223: raise AssertionError(n)
        # wie der echte Kernel: was nicht versprochen ist, geht verloren
        if n in (355,359,366,362,336,330,326):
            for r in ('ax','bx','cx','dx','si','es'): self.s(r,0xdead)
    def run(self, off, far, **regs):
        mu = self.mu; sp = 0xFF00
        for r,v in (('cs',CS),('ss',SS),('ds',DS),('es',DS),('sp',sp)): self.s(r,v)
        mu.mem_write(SS*16+sp, (0xFFF8).to_bytes(2,'little')+CS.to_bytes(2,'little'))
        for r,v in regs.items(): self.s(r,v)
        mu.emu_start(CS*16+off, CS*16+0xFFF8)
        assert self.g('sp') == sp+(4 if far else 2), hex(off)
        assert not self.wild, self.wild[:5]
    def fn(self, name, *args):
        """C-Funktion (__cdecl) direkt aufrufen"""
        a = b''.join((v&0xffff).to_bytes(2,'little') for v in args); self.mu.mem_write(SS*16+0xFF02, a); mu = self.mu
        for r,v in (('cs',CS),('ss',SS),('ds',CS),('es',CS),('sp',0xFF00)): self.s(r,v)
        mu.mem_write(SS*16+0xFF00,(0xFFF8).to_bytes(2,'little')); mu.emu_start(CS*16+self.sym['_'+name],CS*16+0xFFF8)
        assert not self.wild, self.wild[:5]; return self.g('ax')
    def draw(self): self.run(self.vis[0x2071],True,bp=0x55)
    def tick(self, n=1):
        for _ in range(n): self.run(self.proc[0x0c30],True)
    def key(self, k, up=False, first=True, alt=False):
        c = ord(k) if isinstance(k,str) else k
        self.run(self.vis[0x7b],True,cx=c,dx=(1 if up else 4 if first else 2)|(0x8000 if alt else 0)); return self.g('ax')
    def type(self, s):
        for c in s.encode('mac_roman'): self.key(c)
    def click(self, x, y): self.run(self.vis[0xc3],True,cx=x&0xffff,dx=y&0xffff); self.run(self.vis[0xc4],True,cx=x&0xffff,dx=y&0xffff)
    def mouse(self, x, y, bp=0): self.run(self.vis[0x7a],True,cx=x&0xffff,dx=y&0xffff,bp=bp)
    def menu(self, msg): self.run(self.vis[msg],True)
    def detach(self): self.run(self.proc[5],True)
