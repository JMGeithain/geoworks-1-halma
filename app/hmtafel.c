/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     hmtafel.c  -  Seitentafel rechts und Tafel auf dem Brett
 *
 *  Alles mit Schrift zeichnet GEOS direkt, in Berkeley. Rechts
 *  stehen die Mitspieler mit ihrem Fortschritt, darunter eine Mitteilung
 *  und drei Knoepfe. Die Tafel liegt ueber dem Brett: Begruessung,
 *  Spielende, Rekorde.
 *
 ***********************************************************************/

/***********************************************************************
 *              Farben
 ***********************************************************************/

/* Farbnamen: Index in colTab; ab CL_SEAT die Farben der Spieler */
#define CL_BLACK    0
#define CL_WHITE    1
#define CL_BAR      2           /* GEOS-Grau */
#define CL_BARD     3           /* Schattenkante */
#define CL_TITLE    4           /* Ueberschriften */
#define CL_ACCENT   5           /* hervorgehobener Text */
#define CL_ACTIVE   6           /* wer dran ist */
#define CL_SEAT     7
#define CL_EDIT     13          /* Zeile, in der getippt wird */
#define NUM_CL      14

/* [0]: Nummer der GEOS-Farbe, wenn es nur 16 gibt; sonst Rot, Gruen, Blau.
 * CL_BAR und CL_ACTIVE entsprechen C_GREY und C_PAPER der eigenen Palette,
 * siehe DrawMini. */
static const byte colTab[NUM_CL][4] = {
    { C_BLACK,          0,   0,   0 }, { C_WHITE,        255, 255, 255 },
    { C_LIGHT_GRAY,   170, 170, 170 }, { C_DARK_GRAY,     85,  85,  85 },
    { C_BLUE,          96,  40,   0 }, { C_RED,          190,   0,   0 },
    { C_WHITE,        255, 255, 204 },
    { C_LIGHT_RED,    222,  40,  30 }, { C_YELLOW,       248, 196,  16 },
    { C_BLACK,         52,  52,  62 }, { C_LIGHT_BLUE,    50, 100, 240 },
    { C_WHITE,        255, 255, 255 }, { C_GREEN,         20, 140,  45 },
    { C_YELLOW,       255, 255, 170 }
};

static void
Area(word c)
{
    const byte *q = colTab[c];

    if (sTrue && c != CL_BAR) KAreaRGB(q[1], q[2], q[3]);
    else KAreaColor(q[0]);
}
static void
TextColor(word c)
{
    const byte *q = colTab[c];

    if (sTrue) KTextRGB(q[1], q[2], q[3]);
    else KTextColor(q[0]);
}
static void
Fill(word c, sword l, sword t, sword r, sword b)
{
    if (l >= r || t >= b) return;
    Area(c);
    KFillRect(l, t, r - 1, b - 1);      /* GeoWorks 1 zaehlt den Rand mit */
}

/***********************************************************************
 *              Text
 ***********************************************************************/

static char  tBuf[100];                 /* hier werden Texte zusammengesetzt */
static word  tLen;

static void
TNew(void)
{
    tLen = 0;
    tBuf[0] = 0;
}

/* Text anhaengen */
static void
TStr(const char *s)
{
    while (*s && tLen < sizeof(tBuf) - 1) tBuf[tLen++] = *s++;
    tBuf[tLen] = 0;
}

/* Zahl anhaengen */
static void
TNum(word v)
{
    static char d[6];
    word n = 5;

    d[5] = 0;
    do {
        d[--n] = (char) ('0' + v % 10);
        v /= 10;
    } while (v);
    TStr(d + n);
}

/***********************************************************************
 *              Font
 ***********************************************************************
 * ZWECK:       Schrift Berkeley einstellen; sie waechst mit dem Fenster.
 * PARAMETER:   size    10, 12 oder 18, 1fach
 * HINWEIS:     Berkeley gibt es nur fertig gezeichnet, hoechstens mit 18
 *              Punkt. Die Breiten der Zeichen stehen in berkwidth.inc.
 *              Fehlt es an Hoehe, rueckt fontDy den Text in die Mitte
 *              seiner Zeile.
 ***********************************************************************/
static const byte *fontW;               /* Breiten der Zeichen ab ' ' */
static sword       fontDy;

static void
Font(word size)
{
    static const byte *const widths[4] = { bw10, bw12, bw14, bw18 };
    static const byte points[4] = { 10, 12, 14, 18 };
    word n, want = Z(size);

    for (n = 3; n && points[n] > want; n--) ;   /* groesste, die passt */
    fontW = widths[n];
    fontDy = ((sword) want - points[n]) / 2;
    KSetFont(points[n]);
}

/* Breite von n Zeichen ab s */
static sword
TWidth(const char *s, word n)
{
    word w = 0;
    for (; n; n--, s++) w += fontW[(byte) *s - ' '];
    return (sword) w;
}

/* tBuf zeichnen: ab x, um x zentriert oder bis x */
#define AT_LEFT     0
#define AT_MID      1
#define AT_RIGHT    2
static void
TDraw(word how, sword x, sword y)
{
    sword w = TWidth(tBuf, tLen);

    if (how == AT_MID) x -= w / 2;
    if (how == AT_RIGHT) x -= w;
    if (tLen) KDrawText(x, y + fontDy, tBuf, tLen);
}

/* tBuf kuerzen, bis er in die Breite passt */
static void
TFit(sword width)
{
    while (tLen > 1 && TWidth(tBuf, tLen) > width) {
        tBuf[--tLen] = 0;
    }
}

/* Einen festen Text zeichnen */
static void
TLine(word how, sword x, sword y, word col, const char *text)
{
    TextColor(col);
    TNew();
    TStr(text);
    TDraw(how, x, y);
}

/* tBuf auf mehrere Zeilen verteilen, umgebrochen an Leerzeichen */
static void
TWrap(sword x, sword y, sword width, sword step, word lines)
{
    word a = 0, i, last;

    while (a < tLen && lines--) {
        last = 0;
        for (i = a; i <= tLen; i++) {
            if (i < tLen && tBuf[i] != ' ') continue;
            if (last && TWidth(tBuf + a, i - a) > width) break;
            last = i;
        }
        KDrawText(x, y + fontDy, tBuf + a, last - a);
        a = last + 1;
        y += step;
    }
}

/* Kasten mit Kante wie die GEOS-Bedienelemente: raised = erhaben,
 * sonst eingelassen; fill = Farbe innen */
static void
Bevel(sword l, sword t, sword r, sword b, Boolean raised, word fill)
{
    Fill(raised ? CL_WHITE : CL_BARD, l, t, r, b);
    Fill(raised ? CL_BARD : CL_WHITE, l + 1, t + 1, r, b);
    Fill(fill, l + 1, t + 1, r - 1, b - 1);
}

/***********************************************************************
 *              Seitentafel
 ***********************************************************************/

/* Beschriftung der Knoepfe, Reihenfolge BTN_... */
static const char *const btnText[NUM_BTN] = { StrTipp, StrZurueck, StrNeu };

/* Lage eines Knopfes */
static void
BtnRect(word i, Box *b)
{
    b->l = bW + Z(10);
    b->r = W - Z(8);
    b->t = btnT + Z(24) * (sword) i;
    b->b = b->t + Z(20);
}

/* Lage der Zeile eines Mitspielers */
static void
RowRect(word p, Box *b)
{
    b->l = bW + Z(6);
    b->r = W - Z(4);
    b->t = rowT + rowH * (sword) p;
    b->b = b->t + rowH - Z(2);
}

/* Figur vor dem Namen; wer dran ist, huepft */
static void
PaintMini(word p)
{
    Boolean on = (sMode == M_GAME && p == sGame.cur);
    static Box b;
    sword   y;

    RowRect(p, &b);
    y = (b.t + b.b - shH[SH_MINI]) / 2 + Z(1);
    DrawMini(ColorOf(p), (b.l & ~7) + 8, y, on ? Wave(sMiniT << 12, Z(4)) : 0,
             (byte) (on ? C_PAPER : C_GREY));
}

/* Zeile eines Mitspielers: Name, Fortschritt, Platz */
static void
PaintRow(word p)
{
    static Box b;
    sword   x, y, w;
    Boolean on = (sMode == M_GAME && p == sGame.cur);
    word    n = NumHome(p);

    RowRect(p, &b);
    Fill(on ? CL_ACTIVE : CL_BAR, b.l, b.t, b.r, b.b);
    if (on) {                                   /* Rahmen in seiner Farbe */
        Fill(CL_SEAT + ColorOf(p), b.l, b.t, b.l + Z(2), b.b);
        Fill(CL_BARD, b.l, b.b - 1, b.r, b.b);
    }
    PaintMini(p);
    x = (b.l & ~7) + 8 + ((Z(13) + 15) & ~7);
    y = b.t + (rowH - Z(23)) / 2;
    w = b.r - Z(4) - x;
    TextColor(CL_BLACK);
    Font(12);
    if (sGame.place[p]) {                       /* fertig: "1. Platz" */
        TNew();
        TNum(sGame.place[p]);
        TStr(StrPlatz);
        TextColor(CL_ACCENT);
        TDraw(AT_RIGHT, b.r - Z(4), y);
        w -= TWidth(tBuf, tLen) + Z(4);
    } else {
        Font(10);
        TNew();
        TNum(n);
        TStr("/");
        TNum(numSt);
        TDraw(AT_RIGHT, b.r - Z(4), y + Z(1));
        w -= TWidth(tBuf, tLen) + Z(4);
        Font(12);
    }
    TextColor(CL_BLACK);
    TNew();
    TStr(sGame.name[p]);
    TFit(w);
    TDraw(AT_LEFT, x, y);
    /* Balken: so viele Figuren sind am Ziel */
    y += Z(15);
    w = b.r - Z(4) - x;
    Bevel(x, y, x + w, y + Z(5), FALSE, CL_BARD);
    if (n) Fill(CL_SEAT + ColorOf(p), x + 1, y + 1,
                x + 1 + (sword) ((sdword) (w - 2) * n / numSt), y + Z(5) - 1);
}

/* Die Teile neu zeichnen, die in parts stehen (SIDE_...); SIDE_ALL malt
 * erst den ganzen Hintergrund neu */
static void
PaintSide(word parts)
{
    word    i;
    static Box b;
    sword   l = bW + Z(10), mid = (bW + W) / 2;
    Boolean can, down;

    if (parts == SIDE_ALL) {
        Fill(CL_BAR, bW, 0, W, H);
        Fill(CL_BLACK, bW, 0, bW + 1, H);
        Fill(CL_WHITE, bW + 1, 0, bW + 2, H);
    }
    if (parts & SIDE_HEAD) {
        Fill(CL_BAR, bW + 2, 0, W, rowT - Z(2));
        Font(18);
        TLine(AT_LEFT, l + 1, Z(6) + 1, CL_WHITE, StrName);
        TLine(AT_LEFT, l, Z(6), CL_TITLE, StrName);
        Font(10);
        TextColor(CL_BLACK);
        TNew();
        TStr(StrZug);
        TNum(sGame.turn);
        TDraw(AT_RIGHT, W - Z(8), Z(10));
        Fill(CL_BARD, l, rowT - Z(5), W - Z(8), rowT - Z(5) + 1);
        Fill(CL_WHITE, l, rowT - Z(5) + 1, W - Z(8), rowT - Z(5) + 2);
    }
    for (i = 0; i < numPl; i++) {
        if (parts & (SIDE_ROW << i)) PaintRow(i);
        else if ((parts & SIDE_MINI) && i == sGame.cur) PaintMini(i);
    }
    if (parts & SIDE_MSG) {
        i = rowT + rowH * numPl + Z(4);
        Fill(CL_BAR, bW + 2, i, W, btnT - Z(3));
        TNew();
        if (sNoteT) {                           /* kurzer Hinweis */
            TStr(sNote);
            TextColor(CL_TITLE);
        } else {
            if (sMsgName) {
                TStr(sMsgName);
                TStr(" ");
            }
            if (sMsg) TStr(sMsg);
            TextColor(sMsgLoud ? CL_ACCENT : CL_BLACK);
        }
        Font(12);
        TWrap(l, i, W - Z(8) - l, Z(14), (btnT - Z(3) - i) / Z(14));
    }
    if (parts & SIDE_BTN) {
        for (i = 0; i < NUM_BTN; i++) {
            BtnRect(i, &b);
            down = (sBtn == i + 1);
            can = BtnCan(i);
            Fill(CL_BLACK, b.l - 1, b.t - 1, b.r + 1, b.b + 1);
            Bevel(b.l, b.t, b.r, b.b, !down, CL_BAR);
            Font(12);
            if (!can) TLine(AT_MID, mid + 1, b.t + Z(3) + 1, CL_WHITE, btnText[i]);
            TLine(AT_MID, mid + down, b.t + Z(3) + down, can ? CL_BLACK : CL_BARD, btnText[i]);
        }
    }
}

/***********************************************************************
 *              Tafel: Begruessung, Spielende, Rekorde; siehe auch hmneu.c
 ***********************************************************************/

/* Grundplatte wie ein GEOS-Dialog: erhabene graue Flaeche mit Kopfzeile */
static void
PanelFrame(const char *head)
{
    Fill(CL_BLACK, pnl, pnt, pnr, pnb);
    Bevel(pnl + 1, pnt + 1, pnr - 1, pnb - 1, TRUE, CL_BAR);
    Bevel(pnl + 5, pnt + 5, pnr - 5, pnb - 5, FALSE, CL_BAR);
    Fill(CL_TITLE, pnl + 6, pnt + 6, pnr - 6, pnt + Z(25));
    Font(12);
    TLine(AT_MID, (pnl + pnr) / 2, pnt + Z(9), CL_WHITE, head);
}

/* Zeile mit Figur, Text links und rechts (tBuf) */
static void
PanelRow(sword y, sword col, const char *left, word right, const char *unit)
{
    if (col >= 0) DrawMini(col, (pnl & ~7) + Z(16), y - Z(3), -1, C_GREY);
    TNew();
    TStr(left);
    TFit(Z(140));
    TDraw(AT_LEFT, pnl + Z(40), y);
    TNew();
    TNum(right);
    TStr(unit);
    TDraw(AT_RIGHT, pnr - Z(18), y);
}

/* Tafel in der Brettmitte: Willkommen, Rekorde oder
 * Endstand, je nach sPanel. Sie wird von GEOS direkt
 * gezeichnet und beim Brettzeichnen ausgespart. */
static void
PaintPanel(void)
{
    static const char *const recName[NUM_REC] = {
        StrRecS2, StrRecS3, StrRecS4, StrRecS6, StrRecQ2, StrRecQ3, StrRecQ4
    };
    static const char *const help[4] = { StrTitel1, StrTitel2, StrTitel3, StrTitel4 };
    sword mid = (pnl + pnr) / 2, y = pnt + Z(32);
    word  i, k;

    switch (sPanel) {
    case PN_SETUP:
        PaintSetup();
        break;
    case PN_TITLE:
        PanelFrame(StrWillkommen);
        Font(18);
        TLine(AT_MID, mid + Z(1), y + Z(1), CL_WHITE, StrName);
        TLine(AT_MID, mid, y, CL_TITLE, StrName);
        for (i = 0; i < 6; i++) {               /* alle sechs Farben */
            k = i < 3 ? i * 22 : i * 22 + 101;
            DrawMini(i, mid - Z(112) + Z(k), y + Z(i % 2 ? 2 : 0), 0, C_GREY);
        }
        Font(12);
        for (i = 0; i < 4; i++) TLine(AT_MID, mid, y + Z(28 + 15 * i), CL_BLACK, help[i]);
        Font(12);
        TLine(AT_MID, mid, pnb - Z(24), CL_ACCENT, StrLos);
        break;
    case PN_REC:
        PanelFrame(StrRekorde);
        for (i = 0; i < NUM_REC; i++, y += Z(14)) {
            TextColor(CL_BLACK);
            Font(12);
            TNew();
            TStr(recName[i]);
            TDraw(AT_LEFT, pnl + Z(16), y);
            TNew();
            if (sRec[i].turns) {
                TStr(sRec[i].name);
                TFit(Z(90));
                TStr(", ");
                TNum(sRec[i].turns);
            } else TStr("-");
            TextColor(sRec[i].turns ? CL_ACCENT : CL_BARD);
            TDraw(AT_RIGHT, pnr - Z(16), y);
        }
        Font(12);
        TLine(AT_MID, mid, pnb - Z(20), CL_ACCENT, StrZu);
        break;
    case PN_OVER:                               /* alle nach ihrem Platz */
        PanelFrame(sNewRec ? StrNeuRek : StrEnde);
        for (k = 1; k <= numPl; k++) {
            for (i = 0; i < numPl; i++) {
                if (sGame.place[i] != k) continue;
                Font(12);
                TextColor(k == 1 ? CL_ACCENT : CL_BLACK);
                PanelRow(y, (sword) ColorOf(i), sGame.name[i], k, StrPlatz);
                y += Z(17);
            }
        }
        Font(12);
        TLine(AT_MID, mid, pnb - Z(20), CL_ACCENT, StrNochmal);
        break;
    }
}

