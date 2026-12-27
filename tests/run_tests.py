"""python3 tests/run_tests.py halma.com halma.map ausgabeordner [Spiele]
Spiele: von-bis, z. B. 4-7 (sonst alle); die dauern am laengsten. 21-20: nur der Rekord.
Prueft Halma in einem 8086-Emulator:
 * erreichbare Felder in zufaelligen Stellungen gegen eine zweite Rechnung
 * ganze Partien der Computer auf beiden Brettern, mit allen Spielerzahlen und
   Staerken, in vielen Fenstergroessen, mit 16 Farben und mit 64K; dabei ist das
   schrittweise gezeichnete Bild immer gleich dem ganz neu gezeichneten
 * Maus, Tasten, Tipp, Zurueck, Tafel "Neues Spiel", Menues, Spielstand
Nebenbei: kein Schreiben an falsche Stellen, Tiefe des Stapels."""
import os, random, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from emu import *
from PIL import ImageChops
C, M, O = sys.argv[1:4]; os.makedirs(O, exist_ok=True)
IDLE, DEAL, MOVE, PARTY = range(4); GAME, OVER = 1, 2; NONE, PT, POV, PREC, PSET = range(5)
UP, DOWN, RIGHT, LEFT, ENTER, ESC, BACK, TAB = 0xff90, 0xff91, 0xff92, 0xff93, 0xff0d, 0xff1b, 0xff08, 0xff09
low = 0
def new(vw=630, vh=440, files=None, watch=False, seed=1, true=False):
    e = Emu(C, M, vw, vh, watch, true); e.files = files if files is not None else {}; e.slept = seed; e.port = seed*7919+1; e.draw(); assert e.posted == 1 and e.b('true') == true; return e
def same(e, what):
    a = e.img.copy(); e.newimg(); e.draw(); d = ImageChops.difference(a, e.img)
    if e.b('phase') == MOVE: d = d.crop((0, 0, e.w('bW'), d.height))     # der Fortschritt zaehlt erst nach der Landung
    d = d.getbbox()
    if d: a.save(O+'/teil.png'); e.img.save(O+'/voll.png'); raise AssertionError((what, d))
def turn(e): return e.w('game', 8)
def cur(e): return e.b('game', 4)
def kind(e, p): return e.b('game', 10+p)
def place(e): return list(e.rd('game', e.w('numPl'), 16))
def name(e, p): return e.rd('game', 13, 22+13*p).split(b'\0')[0].decode('mac_roman')
def who(e): return list(e.rd('who', e.w('numNodes')))
def at(e, p): return list(e.rd('at', e.w('numSt'), 19*p))
def rest(e, n=900):
    """bis ein Mensch dran ist oder das Spiel aus"""
    while not (e.b('mode') == OVER or e.b('phase') == IDLE and kind(e, cur(e)) == 1): e.tick(); n -= 1; assert n
    e.tick(3)
def xy(e, n): return e.w('nodeCX', 2*n)>>4, e.w('nodeCY', 2*n)>>4
def check(e):
    w = who(e); np, ns = e.w('numPl'), e.w('numSt'); assert sum(v != 255 for v in w) == np*ns
    for p in range(np): assert all(w[n] == p for n in at(e, p))
def setup(e, board, num, level, kinds):
    e.key('n'); assert e.b('panel') == PSET
    e.wb('edit', board); e.wb('edit', num, 1); e.wb('edit', level, 2)
    for i, k in enumerate(kinds): e.wb('edit', k, 3+i)
    e.key(ENTER); assert e.b('mode') == GAME and e.b('panel') == NONE and e.w('numPl') == num
# ---- zweite Rechnung der Zuege: Felder als Koordinaten
def nodes(board):
    if board: return [(x, y) for y in range(16) for x in range(16)], [(a, b) for a in (-1,0,1) for b in (-1,0,1) if a or b]
    rows = (1,2,3,4,13,12,11,10,9,10,11,12,13,4,3,2,1); return [(13-k+2*i, y) for y, k in enumerate(rows) for i in range(k)], [(2,0),(-2,0),(1,1),(1,-1),(-1,1),(-1,-1)]
def reach(board, w, hs, s, goal):
    P, D = nodes(board); idx = {p: i for i, p in enumerate(P)}; occ = {P[i] for i, v in enumerate(w) if v != 255 and i != s}; x, y = P[s]
    out = {(x+a, y+b) for a, b in D if (x+a, y+b) in idx and (x+a, y+b) not in occ}; todo = [(x, y)]; seen = {(x, y)}
    while todo:
        u, v = todo.pop()
        for a, b in D:
            m, t = (u+a, v+b), (u+2*a, v+2*b)
            if m in occ and t in idx and t not in occ and t not in seen: seen.add(t); todo.append(t); out.add(t)
    r = {idx[p] for p in out if p != (x, y)}
    return {n for n in r if hs[n] == goal} if hs[s] == goal else r
r = random.Random(7)
for board, num in ((0,2),(0,3),(0,6),(1,2),(1,4)):
    e = new(); setup(e, board, num, 0, [2]*6); hs = list(e.rd('house', e.w('numNodes'))); goal = list(e.rd('goalOf', num)); n = e.w('numNodes'); assert n == (256 if board else 121) and all(hs.count(g) == e.w('numSt') for g in goal)
    for _ in range(25):
        w = [r.choice(range(num)) if r.random() < .3 else 255 for _ in range(n)]; e.mu.mem_write(CS*16+e.var['who'], bytes(w))
        for s in r.sample([i for i in range(n) if w[i] != 255], 8):
            k = e.fn('TestReach', s); t = e.fn('TestReachTab'); got = list(e.mu.mem_read(CS*16+t, k)); assert len(set(got)) == k and set(got) == reach(board, w, hs, s, goal[w[s]]), (board, s)
print('Zuege ok')
# ---- Bedienung, alles ueberwacht (langsam): Schreibzugriffe und Stapel
for true in (False, True):
    e = new(630, 330, watch=True, true=true); assert e.b('panel') == PT; e.tick(3); same(e, 'Titel'); assert e.msgs == [(0x41c2, 0x24)]
    e.wb('opts', 6); e.click(200, 200); assert e.b('panel') == NONE; rest(e); same(e, 'dran'); e.key(TAB); assert e.w('sel') >= 0 and e.w('numTgt'); e.tick(4); same(e, 'gewaehlt'); e.key(ESC); assert e.w('sel') == -1
    e.key('h'); e.tick(3); same(e, 'Tipp'); h = e.w('hint'); e.key(ENTER); assert e.b('phase') == MOVE and who(e)[h] == 0; e.tick(3); rest(e); check(e); e.key('n'); e.tick(2); same(e, 'Tafel'); e.key(ESC); e.detach(); low = max(low, 0xFF00-e.low)
# ---- Maus: Figur anklicken, Ring anklicken; Knoepfe
for size, true in (((630,440),False),((1070,545),True)):
    e = new(*size, true=true); e.key(' '); rest(e); st = who(e); z = e.w('sz'); assert turn(e) == 1
    for n in at(e, 0):
        e.click(*xy(e, n)); e.tick()
        if e.w('numTgt'): break
        e.tick(15)
    x, y = xy(e, n); e.mouse(x, y); e.tick(2); same(e, 'Maus'); t = e.b('tgt'); x, y = xy(e, t); e.click(x, y); assert who(e)[t] == 0 and who(e)[n] == 255
    while e.b('phase') == MOVE: e.tick(); same(e, 'huepft')
    rest(e); assert turn(e) == 2; check(e); same(e, 'fertig')
    bx, by = e.w('bW')+30*z//2, e.w('btnT')+10*z//2; e.click(bx, by+24*z//2); assert who(e) == st, 'Zurueck'; e.tick(4); same(e, 'gleitet'); rest(e); same(e, 'zurueck'); assert turn(e) == 1
    e.run(e.vis[0xc3], True, cx=bx, dx=by); e.tick(); same(e, 'Knopf unten'); e.mouse(5, 5, 0); e.tick(); assert e.w('hint') == -1; e.click(bx, by); assert e.w('hint') >= 0; e.click(bx, by+48*z//2); assert e.b('panel') == PSET; e.key(ESC)
    for k in (LEFT, UP, UP, RIGHT, DOWN): e.key(k, first=False); e.tick(); same(e, 'Zeiger')
print('Maus, Tipp, Zurueck ok')
# ---- Tafel Neues Spiel
for size in ((630,290),(630,440),(1070,545),(1430,745)):
    e = new(*size); e.key(' '); e.key('n'); e.tick(2); e.img.save(O+'/neu%d.png' % size[1]); same(e, 'Tafel'); assert e.key('s', alt=True) != 0x8000
    e.type('Jörg'); e.key(TAB); e.key(LEFT); e.tick(); same(e, 'getippt'); assert e.rd('edit', 5, 9) == 'Jörg\0'.encode('mac_roman') and e.b('edit', 4) == 1; e.type('Superlangername'); e.tick(); same(e, 'lang')
    for _ in range(4): e.key(UP); e.tick()
    assert e.w('focus') == 0, e.w('focus')
    e.key(DOWN); e.key(LEFT); e.tick(); assert e.b('edit', 1) == 6; same(e, 'sechs'); e.key(UP); e.key(RIGHT); e.tick(); assert e.b('edit') == 1 and e.b('edit', 1) == 4; same(e, 'Quadrat'); e.key(DOWN); e.key(RIGHT); assert e.b('edit', 1) == 2; e.key(LEFT); assert e.b('edit', 1) == 4; e.key(DOWN); e.key(RIGHT); assert e.b('edit', 2) == 1
    z = e.w('sz'); P = lambda x, y: e.click(e.w('pnl')+x*z//2, e.w('pnt')+y*z//2); P(100, 40); assert e.b('edit') == 0; P(240, 60); assert e.b('edit', 1) == 6; P(200, 190); assert e.b('edit', 3+4) == 1 and e.w('focus') == 7; e.key(BACK); e.tick(); same(e, 'Paul'); P(40, 235); assert e.b('mode') == GAME and e.w('numPl') == 6 and name(e, 4) == 'Pau' and name(e, 0) == 'Jörg' and kind(e, 4) == 1; e.tick(5); same(e, 'neu')
    e.key('n'); P(200, 235); assert e.b('panel') == NONE; e.tick(2); same(e, 'Abbrechen')
print('Neues Spiel ok')
# ---- Menues, Rekorde, Fenster zu und auf, Speicher fehlt
e = new(); e.key(' '); rest(e); e.menu(0xc24); e.tick(2); assert e.b('panel') == PREC; same(e, 'Rekorde'); e.key('r'); assert e.b('panel') == NONE; e.tick(2)
for m, bit in ((0xc10,1),(0xc11,2),(0xc12,4)): o = e.b('opts'); e.menu(m); assert e.b('opts') == o^bit; e.tick(4); same(e, 'Hinweis'); e.menu(m); e.tick(70); same(e, 'Hinweis weg')
e.wb('rec', 9, 14); e.menu(0xc13); e.tick(2); assert e.w('rec', 14) == 9; e.menu(0xc13); e.tick(2); assert e.w('rec', 14) == 0; e.menu(0xc23); k = len(e.msgs); e.tick(2); assert len(e.msgs) == k+1
e.mu.mem_write(DS*16+0xAE, b'\0\0'); p = e.posted; e.tick(); assert e.posted == p; e.newimg(); e.draw(); assert e.posted == p+1; e.tick(2); same(e, 'wieder da')
e = Emu(C, M, 630, 440, False); e.nomem = True; e.draw(); assert e.posted == 0; e.key('n'); e.menu(0xc20); e.nomem = False; e.draw(); e.tick(3); same(e, 'Speicher'); assert e.b('panel') == PT; print('Menues ok')
# ---- beenden und fortsetzen: am Zug, mitten im Sprung, beim Aufstellen
for ticks in (0, 8, 25, 60):
    e = new(); setup(e, 0, 3, 1, [1,2,2,2,2,2]); 
    if ticks: rest(e); e.key('h'); e.key(ENTER); e.tick(ticks)
    st = who(e); c = cur(e); e.detach(); f = new(1016, 700, e.files, true=True); assert who(f) == st and f.w('numPl') == 3 and f.b('mode') == GAME and f.b('panel') == NONE; rest(f); same(f, 'fortgesetzt'); check(f)
e.files['HALMA.SAV'] = b'x'*300; f = new(files=e.files); assert f.b('panel') == PT; print('Fortsetzen ok')
# ---- ganze Partien
sizes = [(630,440),(1070,545),(1430,745),(630,290),(1016,700),(400,300),(1911,1010),(901,600)]
plan = [(b, n, lv) for lv in range(3) for b, n in ((0,2),(0,6),(1,2),(0,3),(1,4),(0,4),(1,3))]
a = (sys.argv[4] if len(sys.argv) > 4 else '0-%d' % (len(plan)-1)).split('-'); rnd = random.Random(5)
for g in range(int(a[0]), int(a[-1])+1):
    board, num, lv = plan[g]; e = new(*sizes[g%len(sizes)], seed=g*31+3, true=g%3 != 1); setup(e, board, num, lv, [2]*6); e.wb('opts', 7 if g&1 else 3); n = 0
    while e.b('mode') == GAME:
        e.tick(); n += 1; assert n < 90000
        if n%307 == 0 or n < 120 and n%17 == 0: same(e, (g, n)); check(e)
        if n in (500, 900): e.vw, e.vh = sizes[rnd.randrange(len(sizes))]; e.newimg(); e.draw(); e.tick(2); same(e, 'Groesse')
    e.tick(4); same(e, 'Ende'); assert e.b('panel') == POV and sorted(place(e)) == list(range(1, num+1)); e.img.save(O+'/ende%d.png' % g)
    print('Partie %2d: %s, %d Spieler, Staerke %d: %3d Zuege, %4d Sprungbilder, Plaetze %s' % (g, ('Stern','Quadrat')[board], num, lv, turn(e), n, place(e)), flush=True)
    e.key(' '); assert e.b('mode') == GAME and e.b('phase') == DEAL
# ---- ein Mensch gewinnt: Rekord
if len(sys.argv) < 5 or a[0] == '21':
    e = new(); setup(e, 0, 2, 0, [1]+[2]*5); n = 0
    while not place(e)[0] and e.b('mode') == GAME:
        rest(e, 3000)
        if e.b('mode') == GAME and not place(e)[0]: e.key('h'); e.key(ENTER); n += 1; assert n < 200
        e.wb('game', 0, 6)                          # Tipps nicht anrechnen
        while e.b('phase') == MOVE: e.tick()
    e.tick(30); same(e, 'Freude'); e.img.save(O+'/freude.png'); assert place(e)[0] != 1 or e.w('rec', 14) == n, (place(e), n, e.w('rec', 14)); print('Rekord: Platz %d nach %d Zuegen' % (place(e)[0], n))
print('Stapel: hoechstens %d Bytes' % low); print('alles ok')
