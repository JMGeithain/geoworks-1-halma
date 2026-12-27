/* Halma fuer GeoWorks 1.*: Farben und Groessen zu daten.inc, erzeugt von
 * tools/make_daten.py. Farbreihen von dunkel nach hell: */
#define PAL_NUM     232
#define C_WOOD      0           /* Holz: je 12 Stufen, siehe WD_... */
#define C_FELT      108         /* Tischtuch, 8 Stufen */
#define C_PAWN      116         /* Figuren: je 16 Stufen, Farbe 0 .. 5 */
#define C_GOLD      212         /* Markierungen, 16 Stufen */
#define C_INK       228         /* Schwarz, Weiss, Grau der Tafel, Papier */
#define C_SNOW      229
#define C_GREY      230
#define C_PAPER     231
#define MASTER_W    64          /* Vorlage der Figur in Punkten */
#define MASTER_H    90
extern const byte artPal[], artWood[], artPawn[], artShade[], artMix[];
