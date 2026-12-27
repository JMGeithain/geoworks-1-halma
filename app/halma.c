/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     halma.c  -  Hauptdatei: Zustand, Eingaben, Spielstand
 *
 *  Das alte Brettspiel um den kuerzesten Weg ins gegenueberliegende Haus,
 *  auf dem Sternbrett (2, 3, 4 oder 6 Spieler) und auf dem quadratischen
 *  Brett (2 bis 4 Spieler). Jeden Platz kann auch der Computer besetzen.
 *
 *  SPDX-License-Identifier: Apache-2.0
 *  2026 (c) Johannes Moeller, Syhra
 *
 ***********************************************************************/

/* So liest sich das Programm:
 *   halma.c       diese Datei: Konstanten, Texte, globaler Zustand, ganz
 *                 unten alles, was geruest.nasm aufruft (Game...)
 *   hmregel.c     Bretter, erlaubte Zuege, Computergegner
 *   hmlogik.c     Spielablauf, Bewegung der Figuren, Eingaben
 *   hmbild.c      das Brett und was sich darauf geaendert hat
 *   hmtafel.c     Seitentafel und Tafel
 *   hmneu.c       die Tafel "Neues Spiel"
 *   hmmal.c       Bilder im Speicher zusammensetzen
 *   hmton.c       die Klaenge
 *   geruest.nasm  die Verbindung zu GEOS: Nachrichten, Kernelaufrufe,
 *                 Info-Dialog; dazu geos.h
 *   daten.inc     Farben, Holz und Figur (erzeugt, nicht lesen), daten.h
 *
 * Ablauf: geruest.nasm schickt sich selbst immer wieder MSG_TICK. Dort
 * rechnet GameStep() weiter (Step in hmlogik.c, 30-mal je Sekunde), danach
 * zeichnet GamePaint() nur die Stellen neu, an denen sich etwas geaendert
 * hat. Maus, Tasten und Menues aendern nur den Zustand.
 *
 * Speicher: Code und Daten liegen zusammen in einem Segment (hoechstens
 * 64 KB), der Stapel in einem anderen. Ein Zeiger auf eine lokale Variable
 * wuerde also ins falsche Segment zeigen. Darum ist hier alles "static",
 * wovon eine Adresse gebraucht wird, auch jedes Feld. Holz, Formen und die
 * Leinwand liegen in eigenen Bloecken, siehe MemInit in hmmal.c.
 *
 * Groesse: Das Spielfeld W x H ist so gross wie das Fenster. Aendert es
 * sich, teilt Layout() alles neu ein und berechnet Brett und Figuren neu.
 * Schrift und Abstaende gibt es 1fach, 1,5fach und 2fach; Z(v) rechnet um.
 */

#include "geos.h"
#include "daten.h"

/***********************************************************************
 *              Konstanten
 ***********************************************************************/

#define MIN_W       560         /* kleinstes Spielfeld */
#define MIN_H       290         /* EGA: 640 x 350 */
#define MAX_W       2000        /* groesstes: 16 * W muss in ein sword passen */
#define MAX_H       1900
#define MAX_U       72          /* groesster Abstand zweier Felder; mehr
                                 * passt nicht in den Block der Formen */
#define PANEL_W     288         /* Tafel, 1fach */
#define PANEL_H     154
#define SETUP_H     254         /* ... bei "Neues Spiel" */
#define MINI_TIME   65          /* so lange huepft die Figur in der Seitentafel */

/* Spiel */
#define NAME_LEN    12
#define MAX_ALL     60          /* Figuren: 6 x 10 oder 4 x 13 oder 2 x 19 */
#define MAX_HIST    400         /* so viele Zuege merkt sich "Zurueck" */
#define MAX_TURNS   300         /* siehe AllOver */
#define NUM_REC     7           /* Rekorde: je Brett und Spielerzahl */
#define NO_STONE    0xffff
#define GAME_VERSION 1          /* Aufbau von Game */

/* Mitspieler */
#define PL_HUMAN    1
#define PL_COMP     2

/* Spielzustand (sMode) */
#define M_GAME      1
#define M_OVER      2

/* Abschnitte eines Zuges (sPhase), siehe hmlogik.c */
#define PH_IDLE     0
#define PH_DEAL     1
#define PH_MOVE     2
#define PH_PARTY    3

/* Tafel (sPanel) */
#define PN_NONE     0
#define PN_TITLE    1
#define PN_OVER     2
#define PN_REC      3
#define PN_SETUP    4           /* Neues Spiel: Brett und Mitspieler */

/* Knoepfe in der Seitentafel; Druckknopf i hat in sBtn die Nummer i + 1 */
#define BTN_HINT    0
#define BTN_UNDO    1
#define BTN_NEW     2
#define NUM_BTN     3

/* Optionen: Bits von sOpts */
#define OPT_SOUND   1
#define OPT_FACES   2           /* Gesichter */
#define OPT_QUICK   4           /* schneller ziehen */

/* Klaenge, Index in sndTab (hmton.c) */
#define SND_HOP0    0           /* ... 7: Spruenge, immer hoeher */
#define SND_DROP    8
#define SND_PICK    9
#define SND_NO      10
#define SND_HOME    11
#define SND_HINT    12
#define SND_BACK    13
#define SND_WIN     14
#define NUM_SND     15

/* ---------- Tasten: was kein Zeichen ist, hat oben 0xff ---------- */

#define KEY_BACK    0xff08
#define KEY_TAB     0xff09
#define KEY_ENTER   0xff0d
#define KEY_ESC     0xff1b
#define KEY_UP      0xff90
#define KEY_DOWN    0xff91
#define KEY_RIGHT   0xff92
#define KEY_LEFT    0xff93

/***********************************************************************
 *              Texte
 ***********************************************************************
 * Umlaute im GEOS-Zeichensatz als Oktalzahl: \212 = ae, \232 = oe,
 * \237 = ue, \247 = scharfes s.
 ***********************************************************************/

static const char StrName[]      = "Halma";
/* Seitentafel */
static const char StrZug[]       = "Zug ";
static const char StrPlatz[]     = ". Platz";
static const char StrTipp[]      = "Tipp";
static const char StrZurueck[]   = "Zug zur\237ck";
static const char StrNeu[]       = "Neues Spiel";
/* Mitteilungen; vor den meisten steht der Name des Spielers */
static const char StrAufbau[]    = "Alle Figuren auf ihre Pl\212tze!";
static const char StrGruss[]     = "Viel Spa\247!";
static const char StrDran[]      = "ist dran. W\212hle eine Figur!";
static const char StrDenkt[]     = "\237berlegt ...";
static const char StrWohin[]     = "- wohin soll sie h\237pfen?";
static const char StrFest[]      = "Diese Figur kann gerade nicht ziehen.";
static const char StrVorschlag[] = "Vorschlag: auf den hellen Ring.";
static const char StrFertig[]    = "hat alle ins Haus gebracht!";
/* Begruessung */
static const char StrWillkommen[] = "Willkommen!";
static const char StrTitel1[]    = "Bring alle ins Haus gegen\237ber.";
static const char StrTitel2[]    = "Zieh ein Feld weit oder spring";
static const char StrTitel3[]    = "\237ber andere, so oft es geht.";
static const char StrTitel4[]    = "Mitspieler, Brett: \"Neues Spiel\"";
static const char StrLos[]       = "Klick oder Leertaste: Los geht's!";
/* Spielende und Rekorde */
static const char StrEnde[]      = "Das Spiel ist aus";
static const char StrNeuRek[]    = "Neuer Rekord!";
static const char StrNochmal[]   = "Klick: noch einmal spielen";
static const char StrRekorde[]   = "Rekorde: die wenigsten Z\237ge";
static const char StrRecS2[]     = "Stern, 2 Spieler";
static const char StrRecS3[]     = "Stern, 3 Spieler";
static const char StrRecS4[]     = "Stern, 4 Spieler";
static const char StrRecS6[]     = "Stern, 6 Spieler";
static const char StrRecQ2[]     = "Quadrat, 2 Spieler";
static const char StrRecQ3[]     = "Quadrat, 3 Spieler";
static const char StrRecQ4[]     = "Quadrat, 4 Spieler";
static const char StrZu[]        = "Klick: schlie\247en";
/* Namen beim allerersten Start */
static const char StrSpieler1[]  = "Spieler 1";
static const char StrSpieler2[]  = "Frieda";
static const char StrSpieler3[]  = "Otto";
static const char StrSpieler4[]  = "Emma";
static const char StrSpieler5[]  = "Paul";
static const char StrSpieler6[]  = "Lotte";
/* Tafel "Neues Spiel" */
static const char StrBrett[]    = "Brett:";
static const char StrSpieler[]  = "Spieler:";
static const char StrStaerke[]  = "Computer:";
static const char StrStern[]    = "Stern";
static const char StrQuadrat[]  = "Quadrat";
static const char StrLeicht[]   = "leicht";
static const char StrMittel[]   = "mittel";
static const char StrStark[]    = "stark";
static const char StrMensch[]   = "Mensch";
static const char StrComputer[] = "Computer";
static const char StrStart[]    = "Los geht's!";
static const char StrAbbruch[]  = "Abbrechen";
/* Hinweise nach einem Menuepunkt */
static const char StrToeneAn[]  = "T\232ne an";
static const char StrToeneAus[] = "T\232ne aus";
static const char StrGesiAn[]   = "Gesichter an";
static const char StrGesiAus[]  = "Gesichter aus";
static const char StrKurzAn[]   = "Schneller ziehen: an";
static const char StrKurzAus[]  = "Schneller ziehen: aus";
static const char StrLoeschen[] = "Noch einmal w\212hlen: Rekorde l\232schen";
static const char StrGeloescht[] = "Rekorde gel\232scht";

/***********************************************************************
 *              Globaler Zustand
 ***********************************************************************/

/* Festkomma 1/16 Punkt fuer Lagen und Bewegungen,
 * damit Huepfen und Gleiten fein laufen, ohne dass
 * Gleitkomma noetig wird. Z(v) ist der Schriftmassstab. */
#define FIX(v)      ((sword) ((v) * 16))    /* Punkte -> 1/16 */
#define PIX(v)      ((sword) ((v) >> 4))    /* 1/16 -> Punkte */

/* Massstab fuer Schrift und Abstaende: sz = 2, 3, 4 bedeutet 1fach,
 * 1,5fach, 2fach */
static sword   sz = 2;
#define Z(v)        ((sword) ((sword) (v) * sz / 2))

/* Groesse des Spielfelds und die Aufteilung daraus, siehe Layout */
static sword   W = MIN_W, H = MIN_H;
static sword   sLaidW, sLaidH;              /* dafuer wurde gerechnet, 0 = nie */
static sword   bW;                          /* Breite des Brettbereichs */
static sword   sU = 20;                     /* Abstand zweier Felder, Punkte */
static sword   sRow;                        /* Abstand zweier Reihen, 1/16 */
static sword   sOrgX, sOrgY;                /* Feld mit x = 0, y = 0, 1/16 */
static sword   rowT, rowH, btnT;            /* Seitentafel: Zeilen, Knoepfe */
static sword   pnl, pnt, pnr, pnb;          /* Rechteck der Tafel */

/* Rechteck; rechts und unten gehoeren nicht mehr dazu */
typedef struct {
    sword l, t, r, b;
} Box;
#define OVERLAP(l1, t1, r1, b1, l2, t2, r2, b2) \
    ((l1) < (r2) && (l2) < (r1) && (t1) < (b2) && (t2) < (b1))

/* Dreieckswelle: 0 .. amp .. 0 auf einem vollen Umlauf von turn */
static sword
Wave(word turn, sword amp)
{
    word v = turn >> 8;
    return (sword) ((sdword) amp * (v < 128 ? v : 255 - v) / 128);
}

#include "hmregel.c"

/* ---------- Spielstand; steht so auch in HALMA.SAV ---------- */

/* Felder umordnen oder einfuegen macht alte Spielstaende
 * unlesbar; dann GAME_VERSION erhoehen und ResumeGame
 * die alte Fassung verwerfen lassen. */
typedef struct {
    byte    version;                        /* GAME_VERSION */
    byte    running;                        /* TRUE = noch nicht zu Ende */
    byte    board;                          /* BOARD_... */
    byte    num, cur;                       /* Spieler; wer dran ist */
    byte    level;                          /* LV_... */
    byte    helped;                         /* Tipp oder Zurueck benutzt */
    byte    first;                          /* wer angefangen hat */
    word    turn;                           /* der wievielte Zug */
    byte    kind[MAX_SEATS];                /* PL_... */
    byte    place[MAX_SEATS];               /* 1. Platz ..., 0 = unterwegs */
    char    name[MAX_SEATS][NAME_LEN + 1];
    byte    at[MAX_SEATS][MAX_STONES];      /* Felder, nur beim Sichern gueltig */
} Game;
static Game    sGame;

/* Einstellung fuer das naechste Spiel */
typedef struct {
    byte    board, num, level;
    byte    kind[MAX_SEATS];
    char    name[MAX_SEATS][NAME_LEN + 1];
} Setup;
static Setup   sSetup;

/* Rekorde; turns = 0: noch keiner */
typedef struct {
    char    name[NAME_LEN + 1];
    word    turns;
} Record;
static Record  sRec[NUM_REC];
static Boolean sNewRec;

/* Farbe eines Spielers = Farbe seines Hauses. Auf dem Quadrat gibt es nur
 * vier Haeuser: rot, gelb, blau, gruen. */
static const byte quadCol[4] = { 0, 1, 3, 5 };
static word
ColorOf(word p)
{
    return (sGame.board == BOARD_STAR) ? seatOf[p] : quadCol[seatOf[p]];
}

/* ---------- Ablauf ---------- */

/* Laufender Zustand: Modus, Zugabschnitt mit seiner
 * Zeit sPhaseT, Auswahl, Zielringe, Tastatur-Zeiger,
 * Weg des huepfenden und Spur des letzten Zuges. */
static byte    sMode = M_GAME;
static byte    sPhase = PH_IDLE;
static word    sPhaseT;                     /* Schritte seit Beginn der Phase */
static Boolean sThinking;                   /* ThinkStart ist schon gelaufen */
static word    sSel = NO_STONE;             /* ausgewaehlte Figur */
static byte    tgt[MAX_NODES];              /* wohin sie kann */
static word    numTgt;
static word    sHint = NO_NODE;             /* vorgeschlagenes Ziel */
static word    sCursor = NO_NODE;           /* Zeiger der Tastatur */
static word    sHover = NO_STONE;           /* Figur unter der Maus */
static byte    sPath[MAX_NODES];            /* Weg des Zuges */
static word    sPathN, sPathAt;
static word    sMover;                      /* wer ihn geht */
static byte    sTrace[MAX_NODES];           /* Spur des letzten Zuges */
static word    sTraceN;

/* Gespielte Zuege, fuer "Zurueck" */
typedef struct {
    byte    nr;                             /* Figur */
    byte    from, to;
} Hist;
static Hist    hist[MAX_HIST];
static word    sHistN;

/* ---------- Figuren ---------- */

/* Figur Nummer i des Spielers p ist stone[p * numSt + i]; ihr Feld steht
 * auch in stones[p][i], wo die Regeln es suchen. */
typedef struct {
    byte    pl, col;            /* Spieler und Farbe */
    word    node;               /* Feld, beim Huepfen schon das naechste */
    /* So sieht sie gerade aus: */
    sword   cx, cy;             /* Fusspunkt auf dem Brett, 1/16 */
    sword   high;               /* Hoehe darueber, 1/16 */
    sword   shake;              /* seitlich verrueckt, Punkte */
    byte    pose;               /* POSE_... */
    byte    blink;              /* so viele Schritte sind die Augen noch zu */
    sbyte   lx, ly;             /* wohin sie schaut: -1, 0, 1 */
    Boolean happy;
    Boolean hidden;             /* noch nicht auf dem Brett */
    /* Bewegung, siehe StepStone: */
    byte    anim;               /* A_... */
    sword   t;                  /* Schritt; unter 0 = wartet noch */
    word    dur;                /* so viele Schritte dauert sie */
    sword   sx, sy;             /* wo sie begonnen hat */
    Boolean jump;               /* Sprung ueber eine Figur, sonst Schritt */
    /* Zeichnen: */
    Boolean moved;              /* neu zeichnen */
    Boolean shown;              /* steht in old auf dem Bildschirm */
    Box     old;
} Stone;
#define A_NONE      0
#define A_DROP      1           /* faellt aufs Brett */
#define A_HOP       2           /* zieht */
#define A_PICKED    3           /* ausgewaehlt */
#define A_NOD       4           /* Maus darueber */
#define A_SHAKE     5           /* kann nicht ziehen */
#define A_DANCE     6           /* gewonnen */
#define A_SLIDE     7           /* Zug zurueck */
static Stone   stone[MAX_ALL];
static word    sStones;

/* Konfetti */
#define NUM_BITS    30
typedef struct {
    Boolean on;
    byte    col;
    sword   x, y, vx, vy;       /* 1/16 Punkt */
    word    turn, spin;         /* Winkel und Drehung je Schritt */
    Boolean shown;
    sword   ox, oy;             /* hier steht es auf dem Bildschirm */
} Bit;
static Bit     bits[NUM_BITS];

/* ---------- Zeichnen ---------- */

static Boolean sTrue;                       /* 64K und mehr Farben */
static Boolean sFull;                       /* beim naechsten Tick alles neu */
static word    sPulse, sPulseT;             /* Groesse der Ringe */
static word    sSide;                       /* Teile der Seitentafel: */
#define SIDE_HEAD   1
#define SIDE_MSG    2
#define SIDE_BTN    4
#define SIDE_MINI   8                       /* nur die huepfende Figur */
#define SIDE_ROW    16                      /* Spieler 0; << p fuer die anderen */
#define SIDE_ROWS   (63 * SIDE_ROW)
#define SIDE_ALL    0xffff

/* ---------- Seitentafel, Tafel, Einstellungen ---------- */

static byte    sPanel;                      /* PN_... */
static Boolean sPanelNew;                   /* eben erschienen, verschwunden */
static dword   sSetupDirty;                 /* Teile der Tafel "Neues Spiel" */
static const char *sMsgName;                /* Mitteilung: Name und Text */
static const char *sMsg;
static Boolean sMsgLoud;                    /* hervorgehoben */
static const char *sNote;                   /* kurzer Hinweis statt der Mitteilung */
static word    sNoteT;                      /* so viele Schritte noch */
static word    sSureT;                      /* Rueckfrage: Rekorde loeschen */
static byte    sBtn;                        /* gedrueckter Knopf + 1 */
static word    sMiniT;
static word    sQuiet;                      /* siehe Snd */
static byte    sOpts = OPT_SOUND | OPT_FACES;

/* ---------- Zeit ---------- */

static word    sLastTick;                   /* KTicks beim letzten GameStep */
static sword   sLate;                       /* so weit geht das Spiel nach,
                                             * in 1/100 Schritten */
static word    sSteps;                      /* Schritte im letzten GameStep */
static Boolean sWantMax;                    /* Fenster vergroessern */

/* Funktionen, die schon weiter oben gebraucht werden */
static Boolean BtnCan(word i);
static Boolean HasTrueColor(void);
static void    PaintPanel(void);
static void    PaintSide(word parts);
static void    PaintSetup(void);
static void    SetupClick(sword x, sword y);
static void    SaveAll(void);

#include "hmton.c"
#include "hmmal.c"
#include "hmbild.c"
#include "hmtafel.c"
#include "hmlogik.c"
#include "hmneu.c"

/***********************************************************************
 *              Spielstand auf der Platte: GEOWORKS\STATE\HALMA.SAV
 ***********************************************************************/

#define SAVE_MAGIC  0x4d48              /* "HM" */
#define SAVE_VERSION 1

static struct {
    word    magic;
    byte    version;
    byte    opts;
    Setup   setup;
    Record  rec[NUM_REC];
    Game    game;
} sSave;

static void
SaveAll(void)
{
    word i, p;

    for (p = 0; p < numPl; p++) {
        for (i = 0; i < numSt; i++) sGame.at[p][i] = stones[p][i];
    }
    sSave.magic = SAVE_MAGIC;
    sSave.version = SAVE_VERSION;
    sSave.opts = sOpts;
    sSave.setup = sSetup;
    for (i = 0; i < NUM_REC; i++) sSave.rec[i] = sRec[i];
    sSave.game = sGame;
    KSave(&sSave, sizeof(sSave));
}

/* RUECKGABE: FALSE = es gibt noch keine brauchbare Datei */
static Boolean
LoadAll(void)
{
    const Setup *s = &sSave.setup;
    word i;

    if (KLoad(&sSave, sizeof(sSave)) != sizeof(sSave) || sSave.magic != SAVE_MAGIC ||
        sSave.version != SAVE_VERSION || s->board > BOARD_QUAD || s->level > LV_HARD ||
        s->num < 2 || s->num == 5 || s->num > (s->board == BOARD_QUAD ? 4 : 6)) return FALSE;
    sOpts = sSave.opts;
    sSetup = *s;
    for (i = 0; i < NUM_REC; i++) sRec[i] = sSave.rec[i];
    sGame = sSave.game;
    return TRUE;
}

/* Mitspieler beim allerersten Start: ein Mensch gegen den Computer */
static void
DefaultSetup(void)
{
    static const char *const names[MAX_SEATS] = {
        StrSpieler1, StrSpieler2, StrSpieler3, StrSpieler4, StrSpieler5, StrSpieler6
    };
    word i;

    sSetup.board = BOARD_STAR;
    sSetup.num = 2;
    sSetup.level = LV_EASY;
    for (i = 0; i < MAX_SEATS; i++) {
        strcpy(sSetup.name[i], names[i]);
        sSetup.kind[i] = i ? PL_COMP : PL_HUMAN;
    }
}

/***********************************************************************
 *              HasTrueColor
 ***********************************************************************
 * ZWECK:       Kann der Bildschirmtreiber 64K oder mehr Farben? GeoWorks 1
 *              verraet das nicht, aber in der GEOS.INI steht unter
 *              [screen 0] in der Zeile "device", wie er heisst. So machen
 *              es auch GeoMaler und Sandfall.
 * HINWEIS:     Liest die GEOS.INI in die noch leere Leinwand cvSeg.
 ***********************************************************************/

/* Beginnt bei s das Wort w (Grossbuchstaben)? */
static Boolean
IsWord(const byte __far *s, const char *w)
{
    byte c;

    for (; *w; s++, w++) {
        c = *s;
        if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
        if (c != (byte) *w) return FALSE;
    }
    return TRUE;
}

static Boolean
HasTrueColor(void)
{
    static const char *const words[] = {
        "64K", "32K", "65536", "32768", "TRUECOLOR", "16M", "-BIT RGB"
    };
    byte __far *s = MK_FP(cvSeg, 0);
    Boolean here = FALSE;               /* im Abschnitt [screen 0] */
    word    i;

    s[KReadIni(cvSeg, CANVAS_MAX)] = 0;
    while (*s) {
        if (*s == '[') here = IsWord(s, "[SCREEN 0]");
        if (here && IsWord(s, "DEVICE")) {
            for (; *s && *s != '\r' && *s != '\n'; s++) {
                for (i = 0; i < sizeof(words) / sizeof(words[0]); i++) {
                    if (IsWord(s, words[i])) return TRUE;
                }
            }
            return FALSE;
        }
        while (*s && *s != '\n') s++;   /* naechste Zeile */
        while (*s == '\n' || *s == ' ' || *s == '\t') s++;
    }
    return FALSE;
}

/***********************************************************************
 *              Von hier an: aufgerufen aus geruest.nasm
 ***********************************************************************/

/***********************************************************************
 *              GameInit
 ***********************************************************************
 * ZWECK:       Programmstart: Speicher holen, Einstellungen lesen, ein
 *              angefangenes Spiel fortsetzen oder ein neues aufstellen.
 * RUECKGABE:   FALSE = kein Speicher; beim naechsten Zeichnen noch einmal
 ***********************************************************************/
Boolean __cdecl
GameInit(void)
{
    if (!MemInit()) return FALSE;
    sLastTick = KTicks();
    sSeed = (dword) KRandom() * 40503L + sLastTick;
    ArtInit();
    if (!LoadAll()) DefaultSetup();
    if (!ResumeGame()) {
        NewGame();
        sPanel = PN_TITLE;
    }
    sWantMax = TRUE;
    return TRUE;
}

/***********************************************************************
 *              GameStep
 ***********************************************************************
 * ZWECK:       Der Herzschlag: das Spiel um die vergangene Zeit
 *              weiterrechnen.
 * AUFGERUFEN:  MSG_TICK, etwa 30-mal je Sekunde
 * RUECKGABE:   0 = es hat sich nichts geaendert, GamePaint ist unnoetig
 * HINWEIS:     Je Aufruf ein Schritt, das laeuft am gleichmaessigsten.
 *              Die grobe BIOS-Uhr (18,2 je Sekunde) sagt nur, ob das Spiel
 *              nachgeht; dann werden Schritte nachgeholt.
 ***********************************************************************/
#define MAX_CATCHUP 8           /* langsamer Rechner: so viele Schritte je
                                 * Bild nachholen, darueber laeuft es langsamer */
word __cdecl
GameStep(void)
{
    word now = KTicks(), d = now - sLastTick, n = 1, i;

    sLastTick = now;
    if (sWantMax) {
        sWantMax = FALSE;
        KMaximize();
    }
    if (d > 10) d = 10;
    sLate += (sword) d * 165;           /* 1,65 Schritte je Zaehlung, mal 100 */
    if (sLate > 250) n = (word) sLate / 100;
    if (sLate < -250) n = 0;
    if (n > MAX_CATCHUP) {
        n = MAX_CATCHUP;
        sLate = MAX_CATCHUP * 100;
    }
    sLate -= (sword) n * 100;
    sSteps = n;
    while (n--) {
        SndStep();
        Step();
        if (sSureT) sSureT--;
    }
    if (sFull || sPanelNew || sSide || sSetupDirty || sDirtyN) return 1;
    for (i = 0; i < sStones; i++) if (stone[i].moved) return 1;
    for (i = 0; i < NUM_BITS; i++) if (bits[i].on || bits[i].shown) return 1;
    return 0;
}

/* RUECKGABE: so viele 1/60 s darf das Programm jetzt schlafen */
word __cdecl
GameSleep(void)
{
    if (sSteps > 1) return 1;           /* es geht nach: schnell weiter */
    return (Busy() || sSong) ? 2 : 3;
}

/* Groesse des Fensters uebernehmen, in den erlaubten Grenzen */
static void
TakeSize(word w, word h)
{
    W = (w < MIN_W) ? MIN_W : (w > MAX_W) ? MAX_W : (sword) w;
    H = (h < MIN_H) ? MIN_H : (h > MAX_H) ? MAX_H : (sword) h;
    if (W != sLaidW || H != sLaidH) Layout();
}

/* Nur das Geaenderte zeichnen; w, h = Groesse des Fensters */
void __cdecl
GamePaint(word w, word h)
{
    word n;

    TakeSize(w, h);
    if (sPanel == PN_SETUP && !sFull && !sPanelNew) {
        for (n = 0; n < NUM_SU; n++) if (sSetupDirty & (1L << n)) PaintSetupPart(n);
    }
    sSetupDirty = 0;
    DrawChanges();
}

/* GEOS will das Fenster neu gezeichnet haben */
void __cdecl
GameDraw(word w, word h)
{
    sFull = TRUE;
    GamePaint(w, h);
}

/* Fenster zu oder Symbol: Ruhe. Laufende Bewegungen gehen spaeter weiter. */
void __cdecl
GameHide(void)
{
    SndOff();
}

/* Programmende: Lautsprecher aus, Spielstand sichern */
void __cdecl
GameExit(void)
{
    SndOff();
    PackGame();
    SaveAll();
}

/***********************************************************************
 *              Maus
 ***********************************************************************/

/* Zeiger bewegt; held = eine Maustaste ist gedrueckt */
void __cdecl
GamePtr(sword x, sword y, word held)
{
    if (sBtn && !held) {                /* ausserhalb losgelassen */
        sBtn = 0;
        sSide |= SIDE_BTN;
    }
    HoverAt(x, y);
}

/* Maustaste gedrueckt */
void __cdecl
GameClick(sword x, sword y)
{
    ClickAt(x, y);
}

/* ... und losgelassen: Der Knopf wirkt erst jetzt, wie bei GEOS ueblich,
 * und nur, wenn der Zeiger noch auf ihm steht */
void __cdecl
GameRelease(sword x, sword y)
{
    static Box b;
    word i;

    if (!sBtn) return;
    i = sBtn - 1;
    sBtn = 0;
    sSide |= SIDE_BTN;
    BtnRect(i, &b);
    if (x < b.l || x >= b.r || y < b.t || y >= b.b) return;
    if (i == BTN_HINT) GiveHint();
    else if (i == BTN_UNDO) Undo();
    else AskNew();
}

/***********************************************************************
 *              Menues
 ***********************************************************************/

/* Hinweis in der Seitentafel, zwei Sekunden lang */
static void
Note(const char *text)
{
    sNote = text;
    sNoteT = 60;
    sSide |= SIDE_MSG;
}

static void
ToggleOpt(byte opt, const char *on, const char *off)
{
    sOpts ^= opt;
    Note((sOpts & opt) ? on : off);
    if (!(sOpts & OPT_SOUND)) SndOff();
    if (opt == OPT_FACES) sFull = TRUE;
}

/* Rekorde zeigen oder wieder schliessen */
static void
ToggleRecords(void)
{
    if (sPanel == PN_REC) ClosePanel();
    else if (sPanel != PN_SETUP && (sPhase == PH_IDLE || sMode == M_OVER)) {
        Unselect();
        SetPanel(PN_REC);
    }
}

/* cmd = MENU_...; dieselben Nummern stehen in geruest.nasm */
#define MENU_NEW    0
#define MENU_HINT   1
#define MENU_UNDO   2
#define MENU_REC    3
#define MENU_FULL   4
#define MENU_SOUND  5
#define MENU_FACES  6
#define MENU_QUICK  7
#define MENU_CLEAR  8
void __cdecl
GameMenu(word cmd)
{
    switch (cmd) {
    case MENU_NEW:      AskNew(); break;
    case MENU_HINT:     GiveHint(); break;
    case MENU_UNDO:     Undo(); break;
    case MENU_REC:      ToggleRecords(); break;
    case MENU_FULL:     sWantMax = TRUE; break;
    case MENU_SOUND:    ToggleOpt(OPT_SOUND, StrToeneAn, StrToeneAus); break;
    case MENU_FACES:    ToggleOpt(OPT_FACES, StrGesiAn, StrGesiAus); break;
    case MENU_QUICK:    ToggleOpt(OPT_QUICK, StrKurzAn, StrKurzAus); break;
    case MENU_CLEAR:                    /* zur Sicherheit zweimal waehlen */
        if (!sSureT) {
            sSureT = 300;
            Note(StrLoeschen);
            sNoteT = 120;
            break;
        }
        sSureT = 0;
        memset(sRec, 0, sizeof(sRec));
        SaveAll();
        Note(StrGeloescht);
        if (sPanel == PN_REC) sPanelNew = TRUE;
        break;
    }
}

/* Eingabe oder Leertaste: Tafel schliessen, dem Tipp folgen oder das Feld
 * unter dem Zeiger waehlen */
static void
Confirm(void)
{
    if (sPanel) ClosePanel();
    else if (!HumanTurn()) return;
    else if (sHint != NO_NODE) PickNode(sHint);
    else if (sCursor != NO_NODE) PickNode(sCursor);
}

/***********************************************************************
 *              GameKey
 ***********************************************************************
 * ZWECK:       Taste gedrueckt (auch Wiederholung).
 * PARAMETER:   key     Zeichen oder KEY_...
 *              again   0 = erster Druck, sonst Wiederholung
 * RUECKGABE:   1 = verbraucht, 0 = GEOS soll sie auswerten
 ***********************************************************************/
word __cdecl
GameKey(word key, word again)
{
    if (sPanel == PN_SETUP) {
        if (again && (key == KEY_ENTER || key == KEY_ESC)) return 1;
        return SetupKey(key);
    }
    if (key >= KEY_UP && key <= KEY_LEFT) {
        MoveCursor(key);                        /* auch mit Wiederholung */
        return 1;
    }
    if (key >= 'A' && key <= 'Z') key += 'a' - 'A';
    if (key == KEY_ESC && !sPanel && sSel == NO_STONE) return 0;
    if (again) return 1;
    switch (key) {
    case KEY_ENTER:
    case ' ':           Confirm(); break;
    case KEY_TAB:       if (!sPanel) CycleStone(); break;
    case KEY_BACK:
    case 'z':           GameMenu(MENU_UNDO); break;
    case KEY_ESC:
        if (sPanel) ClosePanel();
        else PickNode(NO_NODE);
        break;
    case 'n':           GameMenu(MENU_NEW); break;
    case 'h':           GameMenu(MENU_HINT); break;
    case 'r':           GameMenu(MENU_REC); break;
    case 'v':           GameMenu(MENU_FULL); break;
    case 't':           GameMenu(MENU_SOUND); break;
    case 'g':           GameMenu(MENU_FACES); break;
    default:            return 0;
    }
    return 1;
}

#ifdef TEST
/***********************************************************************
 *              Nur fuer tests/run_tests.py (Bau mit -dTEST)
 ***********************************************************************/

/* Adressen, damit der Test in die Variablen sehen kann; Reihenfolge wie
 * dort in VARS */
const void *const testTab[] = {
    &sMode, &sPhase, &sPanel, &sGame, &sSetup, &sEdit, sRec, stone, &sStones,
    &sOpts, &sTrue, &W, &H, &bW, &sU, &sz, &pnl, &pnt, &pnb, &btnT, nodeCX,
    nodeCY, &numNodes, who, house, stones, &numPl, &numSt, seatOf, goalOf,
    &sSel, tgt, &numTgt, &sHint, &sCursor, &sHistN, &sNoteT, &sFull, &sSeed,
    &sShapeEnd, &sFocus
};
word __cdecl TestReach(word n) { FindMoves(n); return numReach; }
const byte *__cdecl TestReachTab(void) { return reach; }
#endif
