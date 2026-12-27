/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     hmmal.c  -  Bilder im Speicher zusammensetzen
 *
 *  Ein Stueck Brett entsteht in einem eigenen Speicherblock, ein Byte je
 *  Punkt, und kommt dann mit einem einzigen GrDrawBitmap auf den
 *  Bildschirm. So flackert nichts.
 *
 *  Ablauf (siehe Compose in hmbild.c):
 *      CanvasOpen(l, t, r, b)      Stueck festlegen
 *      WoodBox, DrawShape ...      hineinmalen, Koordinaten des Fensters
 *      CanvasShow()                auf den Bildschirm
 *
 *  Gemalt wird immer in der eigenen Palette aus daten.inc (C_...). Erst
 *  CanvasShow rechnet sie um:
 *      sTrue       Treiber mit 64K und mehr Farben: als 24-Bit-Bild
 *      sonst       auf die 16 Farben von GEOS, gerastert
 *
 *  Formen (Figur, Loch, Schatten, Ring) werden fuer die jetzige Groesse
 *  des Brettes berechnet, siehe BuildShapes. Darum passt jede Fenster-
 *  groesse, ohne dass es Bilder in vielen Groessen braucht.
 *
 ***********************************************************************/

/* Speicherbloecke, siehe MemInit. Sie bleiben, solange das Programm laeuft. */
#define CANVAS_MAX  24000U      /* groesstes Stueck in Punkten: eine Figur samt
                                 * Schatten passt in jeder Groesse hinein */
#define OUT_MAX     12000U      /* so viele Punkte gehen auf einmal als 24-Bit-
                                 * Bild hinaus; auch das reicht fuer eine Figur */
#define BM_HEAD     6           /* Bitmap-Kopf: Breite, Hoehe, Art */

/* ---------- Holz, Tischtuch und Tabellen in einem Block ---------- */

#define ART_WOOD    0           /* 256 x 64 Punkte Maserung, 0 .. 11 */
#define ART_FELT    16384       /* 256 x 16 Punkte Tuch, 0 .. 7 */
#define ART_SHADE   20480       /* 8 x 256: dunkler, heller */
#define ART_MIX     22528       /* 16 x 256: Raster fuer die 16 Farben */
#define ART_SIZE    26624
static byte __far *artP;
static word     cvSeg, outSeg;          /* Leinwand; Zeilen fuer 24 Bit */
static byte __far *shapeP;              /* Formen, siehe unten */

/* Abdunkeln und Aufhellen: Stufen fuer ShadeBox und die Formen */
#define SHADE(g)    (artP + ART_SHADE + (word) (g) * 256)
#define DIM1        0
#define DIM2        1
#define DIM3        2
#define DIM4        3
#define DIM5        4
#define LIT1        5
#define LIT2        6
#define LIT3        7

/* Holzarten, je 12 Farben ab C_WOOD */
#define WD_RIM      0           /* Rahmen und Einlagen: Nussbaum */
#define WD_LIGHT    1           /* Ahorn */
#define WD_DARK     2
#define WD_HOUSE    3           /* ... die sechs Farben der Haeuser */

/* Punkt i aus 4-Bit-Daten */
#define NIB(p, i)   (((i) & 1) ? (p)[(i) >> 1] & 15 : (p)[(i) >> 1] >> 4)

/* Den Block artP fuellen: Holz und Tabellen aus daten.inc auspacken, das
 * Tischtuch als Zufallsmuster */
static void
ArtInit(void)
{
    static const byte bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    word i, k, x, y, a, b;

    /* Holz: gespeichert ist jeder zweite Punkt; die anderen sind das Mittel
     * ihrer Nachbarn. Am Zeilenende geht es vorn weiter. */
    for (y = 0; y < 64; y++) {
        for (x = 0; x < 128; x++) {
            a = NIB(artWood, y * 128 + x);
            b = NIB(artWood, y * 128 + ((x + 1) & 127));
            artP[ART_WOOD + y * 256 + x * 2] = (byte) a;
            artP[ART_WOOD + y * 256 + x * 2 + 1] = (byte) ((a + b + (y & 1)) / 2);
        }
    }
    /* Abdunkeln: in artShade steht nur die Stelle in der Farbreihe */
    for (i = 0; i < PAL_NUM; i++) {
        a = (i < C_FELT) ? i / 12 * 12 : (i < C_PAWN) ? C_FELT
                                       : C_PAWN + ((i - C_PAWN) & 0xf0);
        for (k = 0; k < 8; k++) {
            SHADE(k)[i] = (byte) (a + NIB(artShade, k * PAL_NUM + i));
        }
        /* Raster: k von 16 Punkten bekommen die zweite Farbe */
        a = artMix[i * 2];
        b = artMix[i * 2 + 1];
        for (k = 0; k < 16; k++) {
            artP[ART_MIX + k * 256 + i] = (byte) (bayer[k] < b ? a >> 4 : a & 15);
        }
    }
    /* Tuch: feines Korn, mit 16 Farben glatt */
    for (i = 0; i < 4096; i++) artP[ART_FELT + i] = (byte) (sTrue ? 3 + Rnd(3) : 4);
}

/* ---------- Das Stueck, in das gerade gemalt wird ---------- */

static byte __far *cvP;                 /* erster Punkt */
static sword     cvL, cvT, cvR, cvB;    /* Rechteck, r/b ausschliesslich */
static word      cvW;                   /* Bytes je Zeile */

/* Rechteck auf das Stueck begrenzen; FALSE = liegt ausserhalb */
#define CLIP(l, t, r, b) \
    if (l < cvL) l = cvL; \
    if (t < cvT) t = cvT; \
    if (r > cvR) r = cvR; \
    if (b > cvB) b = cvB; \
    if (l >= r || t >= b) return
#define AT(x, y)    (cvP + (word) ((y) - cvT) * cvW + (word) ((x) - cvL))

static void
FillBox(sword l, sword t, sword r, sword b, byte col)
{
    byte __far *d;

    CLIP(l, t, r, b);
    for (d = AT(l, t); t < b; t++, d += cvW) FillPair(d, col * 0x101, r - l);
}

/* Dunkler oder heller machen, Stufe DIM.. / LIT.. */
static void
ShadeBox(sword l, sword t, sword r, sword b, word grade)
{
    byte __far *d;

    CLIP(l, t, r, b);
    for (d = AT(l, t); t < b; t++, d += cvW) MapRun(d, SHADE(grade), r - l);
}

/* Eine Zeile Holz, schon begrenzt. Alle 64 Zeilen beginnt ein neues,
 * versetztes Brettchen: So wiederholt sich die Maserung nicht sichtbar. */
static void
WoodSpan(sword y, sword l, sword r, word kind)
{
    WoodRun(AT(l, y), artP + ART_WOOD + (word) (y & 63) * 256,
            (byte) (l + (y >> 6) * 97), (byte) (C_WOOD + kind * 12), r - l);
}

static void
WoodBox(sword l, sword t, sword r, sword b, word kind)
{
    CLIP(l, t, r, b);
    for (; t < b; t++) WoodSpan(t, l, r, kind);
}

static void
FeltBox(sword l, sword t, sword r, sword b)
{
    CLIP(l, t, r, b);
    for (; t < b; t++) {
        WoodRun(AT(l, t), artP + ART_FELT + (word) (t & 15) * 256,
                (byte) (l + (t >> 4) * 53), C_FELT, r - l);
    }
}

/***********************************************************************
 *              Trapeze: der eingelegte Stern
 ***********************************************************************/

/* Trapez mit Festkomma-Kanten: xl/xr und ihre Schritte
 * dl/dr in 1/65536 Punkt je Zeile. So laeuft die Kante
 * ohne Gleitkomma und ohne Wurzel ueber die Zeilen. */
typedef struct {
    sword   y0, y1;             /* Zeilen y0 .. y1 - 1 */
    byte    kind;               /* Holzart */
    sdword  xl, xr, dl, dr;     /* in Zeile y0 */
} Trap;
#define MAX_TRAPS   40
static Trap    sTrap[MAX_TRAPS];
static word    sTraps;

/* Trapez anfuegen; alle Koordinaten in 1/16 Punkt */
static void
AddTrap(sword y0, sword l0, sword r0, sword y1, sword l1, sword r1, byte kind)
{
    Trap *q = &sTrap[sTraps++];
    sword h = y1 - y0;

    q->y0 = (y0 + 8) >> 4;
    q->y1 = (y1 + 8) >> 4;
    q->kind = kind;
    if (h < 1) h = 1;
    q->dl = (((sdword) (l1 - l0) << 12) / h) << 4;
    q->dr = (((sdword) (r1 - r0) << 12) / h) << 4;
    /* Zeile y0 wird in ihrer Mitte abgetastet */
    q->xl = ((sdword) l0 << 12) + ((q->dl >> 4) * (q->y0 * 16 + 8 - y0));
    q->xr = ((sdword) r0 << 12) + ((q->dr >> 4) * (q->y0 * 16 + 8 - y0));
}

static void
PaintTraps(void)
{
    const Trap *q;
    sdword xl, xr;
    sword  y, b, l, r;

    for (q = sTrap; q < sTrap + sTraps; q++) {
        y = q->y0;
        b = q->y1;
        if (b > cvB) b = cvB;
        if (y >= b) continue;
        xl = q->xl + 0x8000L;
        xr = q->xr + 0x8000L;
        if (y < cvT) {
            xl += q->dl * (cvT - y);
            xr += q->dr * (cvT - y);
            y = cvT;
        }
        for (; y < b; y++, xl += q->dl, xr += q->dr) {
            l = (sword) (xl >> 16);
            r = (sword) (xr >> 16);
            if (l < cvL) l = cvL;
            if (r > cvR) r = cvR;
            if (l < r) WoodSpan(y, l, r, q->kind);
        }
    }
}

/* Eingeritzte Linie von (x0, y0) schraeg nach unten zu (x1, y1): links
 * dunkel, rechts daneben ein heller Grat */
static void
Groove(sword x0, sword y0, sword x1, sword y1, word wide)
{
    sdword x, dx;
    sword  y, b, i;
    byte __far *d;

    if ((x0 < cvL - 3 && x1 < cvL - 3) || (x0 > cvR + 3 && x1 > cvR + 3) ||
        y1 <= cvT || y0 >= cvB) return;
    dx = ((sdword) (x1 - x0) << 16) / (y1 - y0);
    x = ((sdword) x0 << 16) + 0x8000L;
    y = y0;
    b = (y1 < cvB) ? y1 : cvB;
    if (y < cvT) {
        x += dx * (cvT - y);
        y = cvT;
    }
    for (; y < b; y++, x += dx) {
        i = (sword) (x >> 16);
        if (i < cvL || i + (sword) wide + 1 > cvR) {        /* am Rand einzeln */
            ShadeBox(i, y, i + wide, y + 1, DIM3);
            ShadeBox(i + wide, y, i + wide + 1, y + 1, LIT2);
            continue;
        }
        d = AT(i, y);
        MapRun(d, SHADE(DIM3), wide);
        MapRun(d + wide, SHADE(LIT2), 1);
    }
}

/***********************************************************************
 *              Formen
 ***********************************************************************
 *  Eine Form ist ein Rechteck aus Bytes:
 *      0           durchsichtig
 *      1 .. 15     Helligkeit; dazu kommt die Farbreihe beim Zeichnen
 *      16 .. 23    Untergrund abdunkeln oder aufhellen (DIM1 .. LIT3)
 ***********************************************************************/

#define SH_PAWN     0           /* 4 Haltungen, siehe POSE_... */
#define SH_SHADOW   4           /* am Boden, etwas hoeher, hoch oben */
#define SH_HOLE     7
#define SH_RING     8           /* 3 Groessen, zum Pulsieren */
#define SH_DOT      11          /* Spur des letzten Zuges */
#define SH_CURSOR   12          /* Tastatur */
#define SH_MINI     13          /* Figur fuer die Seitentafel */
#define NUM_SHAPES  14

#define POSE_STAND  0
#define POSE_SQUASH 1           /* gestaucht: gelandet */
#define POSE_DUCK   2           /* stark gestaucht: holt Schwung */
#define POSE_TALL   3           /* gestreckt: springt ab */

/* Platz fuer alle Formen beim groessten Feldabstand, etwas aufgerundet */
#define SHAPES_MAX  ((word) MAX_U * MAX_U * 6 + 2000)
static sword     shW[NUM_SHAPES], shH[NUM_SHAPES];
static word      shOff[NUM_SHAPES];
static word      sShapeEnd;             /* so viel ist schon belegt */

/* Platz fuer eine Form im Formenblock. Reicht er nicht,
 * wird die Form 1x1 statt abzustuerzen; sie ist dann
 * praktisch unsichtbar, das Spiel laeuft weiter. */
static byte __far *
NewShape(word nr, sword w, sword h)
{
    if (w < 2) w = 2;
    if (h < 2) h = 2;
    if ((dword) sShapeEnd + (dword) w * h > SHAPES_MAX) w = h = 1;
    shW[nr] = w;
    shH[nr] = h;
    shOff[nr] = sShapeEnd;
    sShapeEnd += (word) w * (word) h;
    return shapeP + shOff[nr];
}

/***********************************************************************
 *              ScalePawn
 ***********************************************************************
 * ZWECK:       Die Figur auf w x h Punkte verkleinern. Jeder Punkt ist
 *              das Mittel aller Punkte der Vorlage, die er bedeckt. Am
 *              Umriss entscheidet, wie viel davon zur Figur gehoert: halb
 *              bedeckte Punkte werden zum dunklen Saum, der die Figur
 *              weich vom Holz abhebt.
 ***********************************************************************/
static void
ScalePawn(word nr, sword w, sword h)
{
    byte __far *d = NewShape(nr, w, h);
    word  x, y, x0, x1, y0, y1, i, k, sum, cnt, all, v, c;

    w = shW[nr];
    h = shH[nr];
    for (y = 0; y < (word) h; y++) {
        y0 = y * MASTER_H / h;
        y1 = (y + 1) * MASTER_H / h;
        if (y1 <= y0) y1 = y0 + 1;
        for (x = 0; x < (word) w; x++) {
            x0 = x * MASTER_W / w;
            x1 = (x + 1) * MASTER_W / w;
            if (x1 <= x0) x1 = x0 + 1;
            sum = cnt = 0;
            for (i = y0; i < y1; i++) {
                for (k = x0; k < x1; k++) {
                    c = NIB(artPawn, i * MASTER_W + k);
                    if (c) {
                        sum += c;
                        cnt++;
                    }
                }
            }
            all = (x1 - x0) * (y1 - y0);
            v = 0;
            if (cnt * 2 >= all) {
                v = (sum + cnt / 2) / cnt;
                if (cnt * 8 < all * 7) v = v * 3 / 5;
                if (!v) v = 1;
            } else if (cnt * 5 >= all) v = 16 + DIM3;
            *d++ = (byte) v;
        }
    }
}

/* Runde Formen aus dem Abstand zur Mitte: q ist das
 * Abstandsquadrat in Normierung 128 = Rand. Stufen
 * darin geben Schatten, Mulde, Ring und Zeiger; die
 * Grenzwerte sind Gestaltungswerte ohne Herleitung. */
static byte
RoundValue(word nr, word q, sword dx, sword dy)
{
    sword s;

    switch (nr) {
    case SH_SHADOW:
        return (q < 6000) ? 16 + DIM3 : (q < 11000) ? 16 + DIM2 : (q < 16384) ? 16 + DIM1 : 0;
    case SH_SHADOW + 1:
        return (q < 9000) ? 16 + DIM2 : (q < 16384) ? 16 + DIM1 : 0;
    case SH_SHADOW + 2:
        return (q < 16384) ? 16 + DIM1 : 0;
    case SH_HOLE:
        /* Mulde: oben links im Schatten, unten rechts faengt sie Licht,
         * dazu ein heller Grat am unteren Rand */
        if (q < 10600) {
            s = dx + dy;
            return (s < -36) ? 16 + DIM5 : (s < 20) ? 16 + DIM4 : (s < 70) ? 16 + DIM3 : 16 + DIM2;
        }
        return (q < 16384 && dx + dy > 24) ? 16 + LIT2 : 0;
    case SH_RING:
    case SH_RING + 1:
    case SH_RING + 2:
        if (q >= 16384 || q < 5200) return (q < 900) ? 14 : 0;
        s = (q < 7000) ? 6 : (q < 12600) ? 13 : 8;
        return (byte) (s + ((dx + dy < 0) ? 2 : 0));
    case SH_CURSOR:
        return (q < 16384 && q >= 9000) ? 15 : 0;
    }
    return (q < 16384) ? 16 + LIT3 : 0;         /* SH_DOT */
}

static void
MakeRound(word nr, sword w, sword h)
{
    byte __far *d = NewShape(nr, w, h);
    sword x, y, dx, dy;
    dword q;

    w = shW[nr];
    h = shH[nr];
    for (y = 0; y < h; y++) {
        dy = (sword) ((sdword) (2 * y + 1 - h) * 128 / h);
        for (x = 0; x < w; x++) {
            dx = (sword) ((sdword) (2 * x + 1 - w) * 128 / w);
            q = (dword) ((sdword) dx * dx + (sdword) dy * dy);
            *d++ = RoundValue(nr, (word) q, dx, dy);
        }
    }
}

/***********************************************************************
 *              BuildShapes
 ***********************************************************************
 * ZWECK:       Alle Formen fuer die jetzige Feldgroesse berechnen.
 * PARAMETER:   u   Abstand zweier Felder in Punkten
 ***********************************************************************/
static void
BuildShapes(sword u)
{
    sword w = u * 5 / 8, h;

    sShapeEnd = 0;
    w |= 1;                                     /* ungerade: hat eine Mitte */
    h = w * MASTER_H / MASTER_W;
    ScalePawn(SH_PAWN + POSE_STAND, w, h);
    ScalePawn(SH_PAWN + POSE_SQUASH, w + (w / 14) * 2, h * 9 / 10);
    ScalePawn(SH_PAWN + POSE_DUCK, w + (w / 9) * 2, h * 8 / 10);
    ScalePawn(SH_PAWN + POSE_TALL, w - (w / 14) * 2, h * 11 / 10);
    ScalePawn(SH_MINI, Z(13), Z(13) * MASTER_H / MASTER_W);
    MakeRound(SH_SHADOW, u * 3 / 4, u * 2 / 5);
    MakeRound(SH_SHADOW + 1, u * 5 / 8, u / 3);
    MakeRound(SH_SHADOW + 2, u / 2, u / 4);
    MakeRound(SH_HOLE, u * 9 / 20, u * 2 / 5);
    MakeRound(SH_RING, u * 5 / 10, u * 9 / 20);
    MakeRound(SH_RING + 1, u * 6 / 10, u * 11 / 20);
    MakeRound(SH_RING + 2, u * 7 / 10, u * 13 / 20);
    MakeRound(SH_DOT, u / 5 + 1, u / 6 + 1);
    MakeRound(SH_CURSOR, u * 7 / 8, u * 3 / 4);
}

/***********************************************************************
 *              DrawShape
 ***********************************************************************
 * ZWECK:       Eine Form in das Stueck malen, linke obere Ecke bei x, y.
 * PARAMETER:   ramp    Farbreihe: C_PAWN + 16 * Farbe oder C_GOLD
 ***********************************************************************/
static void
DrawShape(word nr, sword x, sword y, byte ramp)
{
    sword l = x, t = y, r = x + shW[nr], b = y + shH[nr];
    const byte __far *s;
    byte __far *d;
    byte  v;
    word  n;

    CLIP(l, t, r, b);
    s = shapeP + shOff[nr] + (word) (t - y) * (word) shW[nr] + (word) (l - x);
    d = AT(l, t);
    for (; t < b; t++) {
        for (n = r - l; n; n--, d++) {
            v = *s++;
            if (!v) continue;
            if (v < 16) *d = ramp + v;
            else *d = artP[ART_SHADE - 4096 + ((word) v << 8) + *d];
        }
        d += cvW - (r - l);
        s += (word) (shW[nr] - (r - l));
    }
}

/***********************************************************************
 *              Stueck beginnen und zeigen
 ***********************************************************************/

/* Stueck beginnen */
static void
CanvasOpen(sword l, sword t, sword r, sword b)
{
    cvP = MK_FP(cvSeg, BM_HEAD);
    cvL = l;
    cvT = t;
    cvR = r;
    cvB = b;
    cvW = r - l;
}

/***********************************************************************
 *              CanvasShow
 ***********************************************************************
 * ZWECK:       Das fertige Stueck auf den Bildschirm bringen.
 * VORGEHEN:    64K Farben: Zeile fuer Zeile in Rot, Gruen, Blau umrechnen
 *              (ToRGB) und als 24-Bit-Bild zeigen, hoechstens OUT_MAX
 *              Punkte auf einmal. 16 Farben: rastern und zwei Punkte in
 *              ein Byte packen; dafuer muss die Breite durch 4 teilbar sein.
 ***********************************************************************/
static void
CanvasShow(void)
{
    word __far *head;
    byte __far *d;
    sword y, n;

    if (sTrue) {
        head = MK_FP(outSeg, 0);
        for (y = cvT; y < cvB; y += n) {
            n = OUT_MAX / cvW;
            if (n > cvB - y) n = cvB - y;
            ToRGB(AT(cvL, y), MK_FP(outSeg, BM_HEAD), cvW * (word) n);
            head[0] = cvW;
            head[1] = n;
            head[2] = 0x0300;                   /* ungepackt, BMF_24BIT */
            KDrawBitmap(cvL, y, outSeg);
        }
        return;
    }
    head = MK_FP(cvSeg, 0);
    for (y = cvT, d = cvP; y < cvB; y++, d += cvW) {
        MixRun(d, artP + ART_MIX + (word) (y & 3) * 1024, cvW / 4);
    }
    PackNibbles(cvP, cvW / 2 * (word) (cvB - cvT));
    head[0] = cvW;
    head[1] = cvB - cvT;
    head[2] = 0x0100;                           /* ungepackt, BMF_4BIT */
    KDrawBitmap(cvL, cvT, cvSeg);
}

/***********************************************************************
 *              MemInit
 ***********************************************************************
 * ZWECK:       Speicher fuer Leinwand, Holz und Formen holen.
 * RUECKGABE:   FALSE = es reicht nicht. Was es schon gab, bleibt fuer den
 *              naechsten Versuch.
 ***********************************************************************/
static Boolean
MemInit(void)
{
    static word artSeg, shapeSeg;

    if (!cvSeg && (cvSeg = KAlloc(CANVAS_MAX + BM_HEAD)) == 0) return FALSE;
    sTrue = HasTrueColor();
    if (sTrue && !outSeg) {
        outSeg = KAlloc(OUT_MAX * 3 + BM_HEAD);
        if (!outSeg) sTrue = FALSE;             /* dann eben 16 Farben */
    }
    if (!artSeg && (artSeg = KAlloc(ART_SIZE)) == 0) return FALSE;
    if (!shapeSeg && (shapeSeg = KAlloc(SHAPES_MAX)) == 0) return FALSE;
    artP = MK_FP(artSeg, 0);
    shapeP = MK_FP(shapeSeg, 0);
    return TRUE;
}
