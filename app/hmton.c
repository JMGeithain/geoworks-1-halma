/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     hmton.c  -  Klaenge ueber den Lautsprecher
 *
 *  Snd(SND_...) beginnt eine Tonfolge, SndStep() spielt sie weiter. Es
 *  gibt nur eine Stimme: Ein neuer Klang bricht den vorigen ab.
 *
 ***********************************************************************/

/* Ein Ton: Hoehe in Hertz, Dauer in Schritten zu 1/30 s. PAUSE = Stille */
#define NOTE(hz, n)     (word) (1193182L / (hz)), (n)
#define PAUSE(n)        1, (n)
#define SONG_END        0

/* Jeder Sprung klingt eine Stufe hoeher als der vorige: Eine lange Kette
 * wird so zu einer kleinen Melodie (Fuenftonleiter). */
#define HOP(name, hz)   static const word name[] = { NOTE(hz, 2), SONG_END }
HOP(sndHop0, 523);
HOP(sndHop1, 587);
HOP(sndHop2, 659);
HOP(sndHop3, 784);
HOP(sndHop4, 880);
HOP(sndHop5, 1047);
HOP(sndHop6, 1175);
HOP(sndHop7, 1319);

static const word sndDrop[] = { NOTE(330, 1), SONG_END };   /* faellt aufs Brett */
static const word sndPick[] = { NOTE(784, 1), SONG_END };   /* ausgewaehlt */
static const word sndNo[]   = {                             /* geht nicht */
    NOTE(131, 2), PAUSE(1), NOTE(131, 2), SONG_END
};
static const word sndHome[] = {                             /* Figur im Ziel */
    NOTE(784, 2), NOTE(1047, 2), NOTE(1319, 4), SONG_END
};
static const word sndHint[] = { NOTE(1319, 2), NOTE(1568, 3), SONG_END };
static const word sndBack[] = { NOTE(784, 2), NOTE(587, 3), SONG_END };
static const word sndWin[]  = {                             /* ein Haus ist voll */
    NOTE(523, 4), PAUSE(1), NOTE(523, 2), NOTE(659, 4), NOTE(784, 4),
    NOTE(1047, 7), NOTE(784, 4), NOTE(1047, 4), NOTE(1319, 14), SONG_END
};

/* Reihenfolge wie SND_... */
static const word *const sndTab[NUM_SND] = {
    sndHop0, sndHop1, sndHop2, sndHop3, sndHop4, sndHop5, sndHop6, sndHop7,
    sndDrop, sndPick, sndNo, sndHome, sndHint, sndBack, sndWin
};
static const word *sSong;               /* naechster Ton, NULL = Ruhe */
static word        sSongT;              /* so lange klingt der jetzige noch */

static void
SndOff(void)
{
    sSong = NULL;
    KSpeaker(0);
}

/* Einen Schritt weiter; ruft GameStep auf */
static void
SndStep(void)
{
    if (!sSong) return;
    if (sSongT && --sSongT) return;
    if (*sSong == SONG_END) {
        SndOff();
        return;
    }
    KSpeaker(*sSong == 1 ? 0 : *sSong);
    sSongT = sSong[1];
    sSong += 2;
}

/* sQuiet haelt leise Klaenge (SndSoft) zurueck, solange ein wichtigerer
 * klingt */
static void
Snd(word snd)
{
    if (sOpts & OPT_SOUND) {
        sSong = sndTab[snd];
        sSongT = 0;
    }
    sQuiet = 3;
}
static void
SndSoft(word snd)
{
    if (!sQuiet) Snd(snd);
}
