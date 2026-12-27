/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     hmbild.c  -  das Brett und was darauf steht
 *
 *  Je Bild werden zuerst alle geaenderten Rechtecke gesammelt (Dirty);
 *  sich ueberschneidende werden dabei zusammengefasst. Danach wird jedes
 *  einmal im Speicher zusammengesetzt (Compose, hmmal.c) und gezeigt:
 *  Tisch, Rahmen, Holz, Felder, Spur und Ringe, Schatten, Figuren,
 *  Konfetti.
 *
 *  Seitentafel und Tafel zeichnet GEOS direkt (hmtafel.c), vor allem
 *  wegen der Schrift.
 *
 ***********************************************************************/

/***********************************************************************
 *              Das leere Brett
 ***********************************************************************/

static sword   bdL, bdT, bdR, bdB;      /* Spielflaeche ohne Rahmen */
static sword   rimW;                    /* Breite des Rahmens */
static sword   nodeCX[MAX_NODES], nodeCY[MAX_NODES];    /* Mitte, 1/16 Punkt */

/* Stelle auf dem Sternbrett: h in 1/100 halben Feldern, v in 1/100 Reihen */
static sword
StarX(sword h)
{
    return sOrgX + (sword) ((sdword) h * sU * 16 / 200);
}
static sword
StarY(sword v)
{
    return sOrgY + (sword) ((sdword) v * sRow / 100);
}

/* Sechszackiger Stern, m = wie weit er ueber die aeusseren Felder ragt
 * (1/100 Reihe); houses = Spitzen in den Farben der Haeuser */
/* Stern aus acht Trapezen: sechs Spitzen in Hausfarben
 * und das Sechseck in der Mitte. Mit groesserem m und
 * Randfarbe entsteht derselbe Stern als Rahmen darunter. */
static void
AddStar(sword m, Boolean houses)
{
    static const byte rim[7] = { WD_RIM, WD_RIM, WD_RIM, WD_RIM, WD_RIM, WD_RIM, WD_RIM };
    static const byte col[7] = { WD_HOUSE, WD_HOUSE + 1, WD_HOUSE + 2, WD_HOUSE + 3,
                                 WD_HOUSE + 4, WD_HOUSE + 5, WD_LIGHT };
    const byte *c = houses ? col : rim;
    sword a = 2 * m;            /* waagerecht, halbe Felder */
    sword t = 400 - m, b = 1200 + m;

    /* oben und unten: Spitze 3 und 0 */
    AddTrap(StarY(-a), StarX(1200), StarX(1200),
            StarY(t), StarX(1200 - t - a), StarX(1200 + t + a), c[3]);
    AddTrap(StarY(b), StarX(1200 - (1600 - b) - a), StarX(1200 + (1600 - b) + a),
            StarY(1600 + a), StarX(1200), StarX(1200), c[0]);
    /* linke und rechte Spitzen, obere Haelfte: 2 und 4 */
    AddTrap(StarY(t), StarX(1200 - (1600 - t) - a), StarX(1200 - t - a),
            StarY(800), StarX(400 - a), StarX(400 - a), c[2]);
    AddTrap(StarY(t), StarX(1200 + t + a), StarX(1200 + (1600 - t) + a),
            StarY(800), StarX(2000 + a), StarX(2000 + a), c[4]);
    /* untere Haelfte: 1 und 5 */
    AddTrap(StarY(800), StarX(400 - a), StarX(400 - a),
            StarY(b), StarX(1200 - b - a), StarX(1200 - (1600 - b) - a), c[1]);
    AddTrap(StarY(800), StarX(2000 + a), StarX(2000 + a),
            StarY(b), StarX(1200 + (1600 - b) + a), StarX(1200 + b + a), c[5]);
    /* die Mitte */
    AddTrap(StarY(t), StarX(1200 - t - a), StarX(1200 + t + a),
            StarY(800), StarX(400 - a), StarX(2000 + a), c[6]);
    AddTrap(StarY(800), StarX(400 - a), StarX(2000 + a),
            StarY(b), StarX(1200 - (1600 - b) - a), StarX(1200 + (1600 - b) + a), c[6]);
}

/* Raute als Einlage, Mitte x, y, halbe Breite w und Hoehe h in 1/16 Punkt */
static void
AddRhomb(sword x, sword y, sword w, sword h, byte kind)
{
    AddTrap(y - h, x, x, y, x - w, x + w, kind);
    AddTrap(y, x - w, x + w, y + h, x, x, kind);
}

/* Zierde in einer Ecke: drei Rauten ineinander */
static void
AddOrnament(sword x, sword y)
{
    sword u = sU * 16;

    AddRhomb(x, y, u, u, WD_RIM);
    AddRhomb(x, y, u * 3 / 4, u * 3 / 4, WD_DARK);
    AddRhomb(x, y, u * 2 / 5, u * 2 / 5, WD_RIM);
}

/* Feldmitten in Bildpunkten (1/16) berechnen; nur der
 * Stern braucht Trapeze, das Quadrat wird je Feld als
 * Rechteck gemalt und braucht keine Vorberechnung. */
static void
BuildBoard(void)
{
    sword i, r;

    for (i = 0; i < (sword) numNodes; i++) {
        nodeCX[i] = sOrgX + (sword) nodeX[i] * sU * 8;
        nodeCY[i] = sOrgY + (sword) nodeY[i] * sRow;
    }
    sTraps = 0;
    if (sGame.board != BOARD_STAR) return;
    r = Z(2) * 100 / (sRow / 16);               /* Rand des Sterns */
    AddStar(50 + r, FALSE);
    AddStar(50, TRUE);
    AddOrnament(StarX(150), StarY(120));
    AddOrnament(StarX(2250), StarY(120));
    AddOrnament(StarX(150), StarY(1480));
    AddOrnament(StarX(2250), StarY(1480));
}

/* Liegt ein Feld (mit etwas Umgebung) im Stueck? */
static Boolean
NodeSeen(word n)
{
    sword x = PIX(nodeCX[n]), y = PIX(nodeCY[n]);
    return x + sU >= cvL && x - sU < cvR && y + sU >= cvT && y - sU < cvB;
}

/* Felder des Sterns: eingeritzte Linien, dann die Mulden */
static void
PaintStarNodes(void)
{
    word  i, m, wide = (word) Z(1);
    sword x, y;

    for (i = 0; i < numNodes; i++) {
        if (!NodeSeen(i)) continue;
        x = PIX(nodeCX[i]);
        y = PIX(nodeCY[i]);
        if ((m = nb[i][DIR_RIGHT]) != NO_NODE) {
            ShadeBox(x, y, PIX(nodeCX[m]), y + wide, DIM3);
            ShadeBox(x, y + wide, PIX(nodeCX[m]), y + wide + 1, LIT2);
        }
        if ((m = nb[i][DIR_DL]) != NO_NODE) Groove(x, y, PIX(nodeCX[m]), PIX(nodeCY[m]), wide);
        if ((m = nb[i][DIR_DR]) != NO_NODE) Groove(x, y, PIX(nodeCX[m]), PIX(nodeCY[m]), wide);
    }
    for (i = 0; i < numNodes; i++) {
        if (!NodeSeen(i)) continue;
        DrawShape(SH_HOLE, PIX(nodeCX[i]) - shW[SH_HOLE] / 2, PIX(nodeCY[i]) - shH[SH_HOLE] / 2, 0);
    }
}

/* Felder des Quadrats: Schachbrett aus zwei Hoelzern, Haeuser farbig mit
 * einer Einlage aus dunklem Holz als Grenze */
/* Quadrat: Schachbrett aus hellem und dunklem Holz,
 * Haeuser in ihrer Farbe, Grenzen als dunkle Einlage.
 * Erst alle Felder, dann die Grenzen darueber. */
static void
PaintQuadNodes(void)
{
    word  i, k, m, h;
    sword l, t, r, b, e = Z(1);
    Boolean dark;

    for (i = 0; i < numNodes; i++) {
        l = PIX(nodeCX[i] - sU * 8);
        r = PIX(nodeCX[i] + sU * 8);
        t = PIX(nodeCY[i] - sRow / 2);
        b = PIX(nodeCY[i] + sRow / 2);
        if (l >= cvR || r <= cvL || t >= cvB || b <= cvT) continue;
        h = house[i];
        dark = ((nodeX[i] / 2 + nodeY[i]) & 1);
        k = (h == NOBODY) ? (dark ? WD_DARK : WD_LIGHT) : WD_HOUSE + quadCol[h];
        WoodBox(l, t, r, b, k);
        if (dark && h != NOBODY) ShadeBox(l, t, r, b, DIM1);
        ShadeBox(l, t, r, t + 1, LIT1);                 /* feine Fugen */
        ShadeBox(l, b - 1, r, b, DIM2);
        ShadeBox(r - 1, t, r, b, DIM2);
    }
    for (i = 0; i < numNodes; i++) {
        if (!NodeSeen(i)) continue;
        l = PIX(nodeCX[i] - sU * 8);
        r = PIX(nodeCX[i] + sU * 8);
        t = PIX(nodeCY[i] - sRow / 2);
        b = PIX(nodeCY[i] + sRow / 2);
        m = nb[i][DIR_RIGHT];
        if (m != NO_NODE && house[m] != house[i]) WoodBox(r - e, t - e, r + e, b + e, WD_RIM);
        m = nb[i][DIR_DOWN];
        if (m != NO_NODE && house[m] != house[i]) WoodBox(l - e, b - e, r + e, b + e, WD_RIM);
    }
}

/* Tisch, Rahmen und Brett im Stueck */
static void
PaintBoard(void)
{
    sword e = Z(1), l = bdL - rimW, t = bdT - rimW, r = bdR + rimW, b = bdB + rimW;

    if (cvL < l || cvT < t || cvR > r || cvB > b) {
        FeltBox(cvL, cvT, cvR, cvB);
        /* Schatten des Bretts auf dem Tuch: Licht von links oben */
        ShadeBox(l + Z(5), t + Z(5), r + Z(6), b + Z(6), DIM2);
        ShadeBox(l + Z(5), t + Z(5), r + Z(3), b + Z(3), DIM3);
    }
    if (cvL < bdL || cvT < bdT || cvR > bdR || cvB > bdB) {
        WoodBox(l, t, r, b, WD_RIM);
        ShadeBox(l, t, r, t + e, LIT3);                 /* aussen hell */
        ShadeBox(l, t, l + e, b, LIT3);
        ShadeBox(l, b - e, r, b, DIM4);
        ShadeBox(r - e, t, r, b, DIM4);
        ShadeBox(bdL - Z(2), bdT - Z(2), bdR + Z(2), bdB + Z(2), DIM4);     /* Nut */
        ShadeBox(bdL, bdB + e, bdR + Z(2), bdB + Z(2), LIT3);
        ShadeBox(bdR + e, bdT, bdR + Z(2), bdB + Z(2), LIT3);
    }
    WoodBox(bdL, bdT, bdR, bdB, WD_LIGHT);
    if (sGame.board == BOARD_STAR) {
        PaintTraps();
        PaintStarNodes();
    } else PaintQuadNodes();
    ShadeBox(bdL, bdT, bdR, bdT + Z(3), DIM2);          /* Rahmen wirft Schatten */
    ShadeBox(bdL, bdT + Z(3), bdL + Z(3), bdB, DIM2);
}

/***********************************************************************
 *              Rechtecke der beweglichen Dinge
 ***********************************************************************/

/* Lage des Schattens: Er rueckt nach rechts unten, wenn die Figur steigt */
#define SHADOW_X(s) (PIX((s)->cx) + sU / 8 + PIX((s)->high) / 3)
#define SHADOW_Y(s) (PIX((s)->cy) + sU / 24 + PIX((s)->high) / 8)

/* Unterkante der Figur, etwas unter der Mitte ihres Feldes */
#define FOOT(s)     (PIX((s)->cy) - PIX((s)->high) + sU / 7)

/* Rechteck, das Figur und Schatten hoechstens bedecken */
static void
StoneRect(const Stone *s, Box *b)
{
    sword x = PIX(s->cx), w = shW[SH_PAWN + POSE_DUCK] / 2 + 1;

    b->l = x - w;
    b->t = FOOT(s) - shH[SH_PAWN + POSE_TALL] - 1;
    b->r = SHADOW_X(s) + shW[SH_SHADOW] / 2 + 1;
    b->b = SHADOW_Y(s) + shH[SH_SHADOW] / 2 + 1;
    if (b->r < x + w) b->r = x + w;
}

/* Rechteck um ein Feld: Ring, Zeiger, Spur */
static void
NodeRect(word n, Box *b)
{
    sword w = shW[SH_CURSOR] / 2 + 1, h = shH[SH_CURSOR] / 2 + 1;

    b->l = PIX(nodeCX[n]) - w;
    b->t = PIX(nodeCY[n]) - h;
    b->r = PIX(nodeCX[n]) + w;
    b->b = PIX(nodeCY[n]) + h;
}

static void
BitRect(const Bit *c, Box *b)
{
    b->l = PIX(c->x);
    b->t = PIX(c->y);
    b->r = b->l + Z(6);
    b->b = b->t + Z(6);
}

static Boolean
InCanvas(const Box *b)
{
    return OVERLAP(b->l, b->t, b->r, b->b, cvL, cvT, cvR, cvB);
}

/***********************************************************************
 *              PaintFace
 ***********************************************************************
 * ZWECK:       Die Figur bekommt ein Gesicht: zwei Augen, die umherschauen
 *              und blinzeln, und ab einer gewissen Groesse einen Mund.
 * PARAMETER:   x       Mitte der Figur
 *              t, w, h Oberkante, Breite und Hoehe der gezeichneten Form
 ***********************************************************************/
/* Gesicht auf die Figur malen: Augenlage und -groesse
 * als Anteile der Figurform, Pupillen nach lx/ly.
 * Die Anteile sind Gestaltungswerte ohne Herleitung. */
static void
PaintFace(const Stone *s, sword x, sword t, sword w, sword h)
{
    sword ew = (w * 6 + 32) / 64, eh = (h * 8 + 45) / 90;   /* Auge */
    sword gap = (w * 3 + 32) / 64;      /* halber Abstand der Augen */
    sword y = t + h * 11 / 90, pw, i, l;
    byte  ink = (byte) (s->col == 2 ? C_PAWN + 32 + 1 : C_INK);

    if (ew < 2) ew = 2;
    if (eh < 2) eh = 2;
    if (gap < 1) gap = 1;
    pw = (ew >= 4) ? ew / 2 : (ew == 3) ? 2 : 1;
    for (i = 0; i < 2; i++) {
        l = i ? x + gap : x - gap - ew + 1;
        if (s->blink) {                 /* Lid zu: ein Strich */
            FillBox(l, y + eh / 2, l + ew, y + eh / 2 + 1, s->col == 2 ? C_GREY : C_INK);
            continue;
        }
        if (ew >= 4) {                  /* Ecken abrunden */
            FillBox(l + 1, y, l + ew - 1, y + eh, C_SNOW);
            FillBox(l, y + 1, l + ew, y + eh - 1, C_SNOW);
        } else FillBox(l, y, l + ew, y + eh, C_SNOW);
        /* Pupille: lx, ly = -1, 0, 1 */
        l += (ew - pw) * (s->lx + 1) / 2;
        FillBox(l, y + (eh - pw) * (s->ly + 1) / 2, l + pw,
                y + (eh - pw) * (s->ly + 1) / 2 + pw, ink);
    }
    if (w < 24) return;
    y = t + h * 25 / 90;                /* Mund */
    i = w * 5 / 64;
    ink = (byte) (s->col == 2 ? C_GREY : C_INK);
    if (s->happy) {
        FillBox(x - i, y - 1, x + i + 1, y, ink);
        FillBox(x - i + 1, y, x + i, y + i / 2 + 1, C_PAWN + 2);
    } else {
        FillBox(x - i, y - 1, x - i + 1, y, ink);
        FillBox(x + i, y - 1, x + i + 1, y, ink);
        FillBox(x - i + 1, y, x + i, y + 1, ink);
    }
}

static void
PaintStone(const Stone *s)
{
    word  nr = SH_PAWN + s->pose;
    sword w = shW[nr], h = shH[nr], x = PIX(s->cx) + s->shake, t = FOOT(s) - h;

    DrawShape(nr, x - w / 2, t, (byte) (C_PAWN + 16 * s->col));
    if (sOpts & OPT_FACES) PaintFace(s, x, t, w, h);
}

static void
PaintShadow(const Stone *s)
{
    word nr = SH_SHADOW + (s->high > sU * 24 ? 2 : s->high > sU * 5 ? 1 : 0);

    if (s->high > sU * 64) return;      /* zu hoch in der Luft */
    DrawShape(nr, SHADOW_X(s) - shW[nr] / 2, SHADOW_Y(s) - shH[nr] / 2, 0);
}

static void
CenterShape(word nr, word n, byte ramp)
{
    DrawShape(nr, PIX(nodeCX[n]) - shW[nr] / 2, PIX(nodeCY[n]) - shH[nr] / 2, ramp);
}

/***********************************************************************
 *              Alles, was sich bewegt, in das Stueck malen
 ***********************************************************************/
/* Bewegliches in Malreihenfolge: Spur und Ringe unten,
 * Schatten vor allen Figuren, Figuren von hinten nach
 * vorn, Konfetti zuletzt obenauf. */
static void
PaintThings(void)
{
    static const Stone *order[MAX_ALL];
    const Stone *s;
    const Bit   *c;
    static Box   b;
    word         i, k, n = 0;
    sword        h;

    for (i = 0; i < sTraceN; i++) CenterShape(SH_DOT, sTrace[i], 0);
    for (i = 0; i < numTgt; i++) {
        CenterShape(SH_RING + (tgt[i] == sHint ? 2 : sPulse), tgt[i],
                    (byte) (tgt[i] == sHint ? C_PAWN + 64 : C_GOLD));
    }
    if (sCursor != NO_NODE) CenterShape(SH_CURSOR, sCursor, C_GOLD);

        /* Einsortieren nach cy: Hintere zuerst malen.
         * Huepfende Figuren zaehlen als ganz vorn, damit
         * sie nie hinter einer stehenden verschwinden. */
    for (s = stone; s < stone + sStones; s++) {
        if (s->hidden) continue;
        StoneRect(s, &b);
        if (!InCanvas(&b)) continue;
        PaintShadow(s);
        /* hintere zuerst; was springt, liegt ueber allen anderen */
        h = (s->high > sU * 5) ? 30000 : s->cy;
        for (k = n++; k; k--) {
            const Stone *o = order[k - 1];
            if ((o->high > sU * 5 ? 30000 : o->cy) <= h) break;
            order[k] = o;
        }
        order[k] = s;
    }
    for (i = 0; i < n; i++) PaintStone(order[i]);

    for (c = bits; c < bits + NUM_BITS; c++) {
        if (!c->on) continue;
        BitRect(c, &b);
        if (!InCanvas(&b)) continue;
        h = Z(1) + Wave(c->turn, Z(4));                 /* dreht sich */
        if (h < 1) h = 1;
        FillBox(b.l, b.t + (Z(6) - h) / 2, b.l + Z(5), b.t + (Z(6) + h) / 2,
                (byte) (C_PAWN + 16 * c->col + 9));
    }
}

/***********************************************************************
 *              Rechtecke zusammensetzen und zeigen
 ***********************************************************************/

/* Teil des Bretts neu zeichnen, in Stuecken von hoechstens CANVAS_MAX
 * Punkten */
static void
Compose(sword l, sword t, sword r, sword b)
{
    sword y;
    word  h;                    /* so viele Zeilen passen in den Block */

    l &= ~7;                    /* wegen MixRun und 4-Bit-Bitmaps */
    r = (r + 7) & ~7;
    if (l < 0) l = 0;
    if (t < 0) t = 0;
    if (r > bW) r = bW;         /* bW ist durch 8 teilbar */
    if (b > H) b = H;
    if (l >= r || t >= b ) return;
    h = CANVAS_MAX / (word) (r - l);
    for (; t < b; t = y) {
        y = ((word) (b - t) > h) ? t + (sword) h : b;
        CanvasOpen(l, t, r, y);
        PaintBoard();
        PaintThings();
        CanvasShow();
    }
}

/* Wie Compose, aber die Tafel in der Mitte aussparen:
 * Das Rechteck wird um sie herum in bis zu vier
 * Teilrechtecke geschnitten, statt sie zu uebermalen. */
static void
ComposeAround(sword l, sword t, sword r, sword b)
{
    if (!sPanel || !OVERLAP(l, t, r, b, pnl, pnt, pnr, pnb)) {
        Compose(l, t, r, b);
        return;
    }
    if (t < pnt) {
        Compose(l, t, r, pnt);
        t = pnt;
    }
    if (b > pnb) {
        Compose(l, pnb, r, b);
        b = pnb;
    }
    if (l < pnl) Compose(l, t, pnl, b);
    if (r > pnr) Compose(pnr, t, r, b);
}

/* Kleine Figur auf dem Grau der Seitentafel, u = Hoehe, um die sie huepft;
 * -1 = huepft nie, darueber bleibt alles stehen; back = C_GREY oder C_PAPER */
static void
DrawMini(word col, sword x, sword y, sword up, byte back)
{
    sword l = x & ~7, r = (x + shW[SH_MINI] + 7) & ~7;

    CanvasOpen(l, up < 0 ? y : y - Z(4), r, y + shH[SH_MINI]);
    if (up < 0) up = 0;
    FillBox(cvL, cvT, cvR, cvB, back);
    DrawShape(SH_MINI, x, y - up, (byte) (C_PAWN + 16 * col));
    CanvasShow();
}

/* ---------- die geaenderten Rechtecke dieses Bildes ---------- */

#define MAX_DIRTY   60
static Box  dirty[MAX_DIRTY];
static word sDirtyN;

#define AREA(l, t, r, b)    ((dword) (word) ((r) - (l)) * (word) ((b) - (t)))

/***********************************************************************
 *              Dirty
 ***********************************************************************
 * ZWECK:       Ein Rechteck zum Neuzeichnen vormerken. Es wird mit einem
 *              schon vorgemerkten vereinigt, wenn beide zusammen kaum mehr
 *              Punkte haben als einzeln und noch in ein Stueck passen. So
 *              erscheint eine Figur immer auf einmal und nicht in Teilen.
 ***********************************************************************/
static void
Dirty(const Box *n)
{
    static Box a, u;
    Box  *d;
    word  i;
    dword size;

    a = *n;
    if (a.l < 0) a.l = 0;
    if (a.t < 0) a.t = 0;
    if (a.r > bW) a.r = bW;
    if (a.b > H) a.b = H;
    if (a.l >= a.r || a.t >= a.b) return;
    for (i = 0; i < sDirtyN; ) {
        d = &dirty[i];
        u.l = (a.l < d->l) ? a.l : d->l;
        u.t = (a.t < d->t) ? a.t : d->t;
        u.r = (a.r > d->r) ? a.r : d->r;
        u.b = (a.b > d->b) ? a.b : d->b;
        size = AREA(u.l, u.t, u.r, u.b);
        if (sDirtyN < MAX_DIRTY && (size > CANVAS_MAX || size >
            AREA(a.l, a.t, a.r, a.b) + AREA(d->l, d->t, d->r, d->b) + 600)) {
            i++;
            continue;
        }
        a = u;
        *d = dirty[--sDirtyN];          /* herausnehmen und von vorn */
        i = 0;                          /* mit dem groesseren suchen */
    }
    dirty[sDirtyN++] = a;
}

static void
DirtyNode(word n)
{
    static Box b;

    if (n == NO_NODE) return;
    NodeRect(n, &b);
    Dirty(&b);
}

/* Bewegte Figuren und Konfetti: alte und neue Stelle melden.
 * report = FALSE: nur merken, wo jetzt alles steht (alles wird neu) */
static void
CheckThings(Boolean report)
{
    Stone *s;
    Bit   *c;
    static Box b;

    for (s = stone; s < stone + sStones; s++) {
        if (!s->moved && report) continue;
        s->moved = FALSE;
        if (s->shown && report) Dirty(&s->old);
        s->shown = !s->hidden;
        if (s->hidden) continue;
        StoneRect(s, &s->old);
        s->old.l -= Z(3);                       /* Platz zum Wackeln */
        s->old.r += Z(3);
        if (report) Dirty(&s->old);
    }
    for (c = bits; c < bits + NUM_BITS; c++) {
        if (!report) continue;
        if (c->shown) {
            b.l = c->ox;
            b.t = c->oy;
            b.r = b.l + Z(6);
            b.b = b.t + Z(6);
            Dirty(&b);
        }
        c->shown = c->on;
        if (!c->on) continue;
        BitRect(c, &b);
        Dirty(&b);
        c->ox = b.l;
        c->oy = b.t;
    }
}

/***********************************************************************
 *              DrawChanges
 ***********************************************************************
 * ZWECK:       Alles, was sich seit dem letzten Aufruf geaendert hat, auf
 *              den Bildschirm bringen.
 * AUFGERUFEN:  GamePaint und GameDraw, wenn das Fenster bereit ist
 * VERAENDERT:  sFull, sPanelNew, sSide (danach 0)
 ***********************************************************************/
static void
DrawChanges(void)
{
    word i;
    static Box b;

    if (sFull) {
        CheckThings(FALSE);
        sSide = SIDE_ALL;
        if (sPanel) PaintPanel();
        ComposeAround(0, 0, bW, H);
    } else {
        if (sPanelNew) {
            if (sPanel) PaintPanel();
            else {
                b.l = pnl;
                b.t = pnt;
                b.r = pnr;
                b.b = pnb;
                Dirty(&b);
            }
        }
        CheckThings(TRUE);
        for (i = 0; i < sDirtyN; i++) {
            ComposeAround(dirty[i].l, dirty[i].t, dirty[i].r, dirty[i].b);
        }
    }
    sDirtyN = 0;
    if (sSide) PaintSide(sSide);
    sFull = FALSE;
    sSide = 0;
    sPanelNew = FALSE;
}

