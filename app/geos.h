/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     geos.h  -  Typen, Farben und Funktionen aus geruest.nasm
 *
 ***********************************************************************/

typedef unsigned char   byte;
typedef signed char     sbyte;
typedef unsigned int    word;
typedef int             sword;
typedef unsigned long   dword;
typedef long            sdword;
typedef unsigned char   Boolean;
#define TRUE    1
#define FALSE   0
#define NULL    0

#define MK_FP(s, o)     ((s):>((void __based(void) *)(o)))

/* Die 16 Standardfarben von GEOS */
#define C_BLACK         0
#define C_BLUE          1
#define C_GREEN         2
#define C_CYAN          3
#define C_RED           4
#define C_VIOLET        5
#define C_BROWN         6
#define C_LIGHT_GRAY    7
#define C_DARK_GRAY     8
#define C_LIGHT_BLUE    9
#define C_LIGHT_GREEN   10
#define C_LIGHT_CYAN    11
#define C_LIGHT_RED     12
#define C_LIGHT_VIOLET  13
#define C_YELLOW        14
#define C_WHITE         15

/* ---------- GEOS-Aufrufe (geruest.nasm). Gezeichnet wird in das Fenster,
 * das geruest.nasm vor GameDraw und GamePaint geoeffnet hat. ---------- */

void __cdecl KAreaColor(word col);
void __cdecl KTextColor(word col);
/* Farbe aus Rot, Gruen, Blau: nur fuer Treiber mit 64K und mehr Farben */
void __cdecl KAreaRGB(word r, word g, word b);
void __cdecl KTextRGB(word r, word g, word b);
/* Rechteck; r und b gehoeren mit dazu */
void __cdecl KFillRect(sword l, sword t, sword r, sword b);
void __cdecl KSetFont(word points);             /* Berkeley */
void __cdecl KDrawText(sword x, sword y, const char *s, word len);
/* Bitmap am Anfang des Segments seg zeichnen */
void __cdecl KDrawBitmap(sword x, sword y, word seg);
/* Datei HALMA.SAV in GEOWORKS\STATE. RUECKGABE: gelesene Bytes, 0 = keine */
word __cdecl KLoad(void *buf, word size);
void __cdecl KSave(const void *buf, word size);
/* GEOS.INI nach seg:0 lesen, hoechstens size Bytes. RUECKGABE: wie KLoad */
word __cdecl KReadIni(word seg, word size);
/* size Bytes Speicher, fest, mit Nullen. RUECKGABE: Segment, 0 = keiner da */
word __cdecl KAlloc(word size);
void __cdecl KMaximize(void);                   /* Fenster so gross es geht */
word __cdecl KTicks(void);                      /* BIOS-Uhr, 18,2 je Sekunde */
word __cdecl KRandom(void);                     /* schnell laufender Zaehler */
void __cdecl KSpeaker(word divisor);            /* 1193182 / Hz, 0 = aus */
/* n Bytes: aus je zwei Punkten (ein Byte je Punkt) wird ein Byte; das
 * Ergebnis beginnt an derselben Stelle. n = Bytes danach */
void __cdecl PackNibbles(byte __far *p, word n);

/* n Punkte der eigenen Palette in Rot, Gruen, Blau umrechnen, n > 0 */
void __cdecl ToRGB(const byte __far *s, byte __far *d, word n);

/* Breiten der Schrift Berkeley ab ' ' (berkwidth.inc) */
extern const byte bw10[], bw12[], bw14[], bw18[];

/* ---------- Kleine Assembler-Stuecke, direkt eingesetzt ---------- */

/* n Bytes ab d fuellen: abwechselnd unteres und oberes Byte von pair */
extern void FillPair(byte __far *d, word pair, word n);
#pragma aux FillPair =          \
    "shr cx,1"                  \
    "rep stosw"                 \
    "adc cx,cx"                 \
    "rep stosb"                 \
    parm [es di] [ax] [cx]      \
    modify exact [cx di];

/* Holz: n Punkte ab d aus der 256 Bytes langen Zeile tex, ab Spalte x;
 * am Ende der Zeile geht es vorn weiter. base = erste Farbe der Reihe.
 * n muss groesser als 0 sein. */
extern void WoodRun(byte __far *d, const byte __far *tex, word x, byte base, word n);
#pragma aux WoodRun =           \
    "push ds"                   \
    "mov ds,dx"                 \
    "xor bh,bh"                 \
    "again: mov al,[bx+si]"     \
    "add al,ah"                 \
    "stosb"                     \
    "inc bl"                    \
    "dec cx"                    \
    "jnz again"                 \
    "pop ds"                    \
    parm [es di] [dx si] [bx] [ah] [cx] \
    modify exact [al bx cx di];

/* n Punkte ab d durch die Tabelle tab (256 Bytes) ersetzen, n > 0 */
extern void MapRun(byte __far *d, const byte __far *tab, word n);
#pragma aux MapRun =            \
    "push ds"                   \
    "mov ds,dx"                 \
    "again: mov al,es:[di]"     \
    "xlatb"                     \
    "stosb"                     \
    "dec cx"                    \
    "jnz again"                 \
    "pop ds"                    \
    parm [es di] [dx bx] [cx]   \
    modify exact [al cx di];

/* n Vierergruppen ab d mit vier Tabellen umrechnen, die ab tab
 * hintereinander liegen: fuer das Raster aus 4 x 4 Punkten */
extern void MixRun(byte __far *d, const byte __far *tab, word n);
#pragma aux MixRun =            \
    "push ds"                   \
    "mov ds,dx"                 \
    "again: mov al,es:[di]"     \
    "xlatb"                     \
    "stosb"                     \
    "inc bh"                    \
    "mov al,es:[di]"            \
    "xlatb"                     \
    "stosb"                     \
    "inc bh"                    \
    "mov al,es:[di]"            \
    "xlatb"                     \
    "stosb"                     \
    "inc bh"                    \
    "mov al,es:[di]"            \
    "xlatb"                     \
    "stosb"                     \
    "sub bh,3"                  \
    "dec cx"                    \
    "jnz again"                 \
    "pop ds"                    \
    parm [es di] [dx bx] [cx]   \
    modify exact [al cx di];

/* ---------- Ersatz fuer die C-Bibliothek ---------- */

static void
memset(void *d, byte v, word n)
{
    byte *p = d;
    while (n--) *p++ = v;
}

static void
strcpy(char *d, const char *s)
{
    while ((*d++ = *s++) != 0) ;
}
