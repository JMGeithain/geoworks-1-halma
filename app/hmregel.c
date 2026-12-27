/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     hmregel.c  -  Bretter, Zuege, Computergegner
 *
 *  Beide Bretter sind Netze aus Feldern. Jedes Feld kennt seine Nachbarn
 *  in 8 Richtungen (Stern: 6). So gelten fuer beide dieselben Regeln:
 *
 *      - einen Schritt auf ein freies Nachbarfeld, oder
 *      - ueber eine Figur (eigene oder fremde) auf das freie Feld dahinter
 *        springen, beliebig oft hintereinander; niemand wird geschlagen
 *      - eine Figur im Zielhaus darf darin ruecken, es aber nicht verlassen
 *      - gewonnen hat, wessen Zielhaus voll ist; stehen dort noch fremde
 *        Figuren, genuegt es, wenn mehr als die Haelfte eigene sind.
 *        So kann niemand durch Sitzenbleiben das Spiel aufhalten.
 *      - wer von Fertigen eingesperrt ist, bekommt den naechsten Platz
 *
 *  Koordinaten: waagerecht in halben Feldern, weil beim Stern jede zweite
 *  Reihe versetzt ist. Nachbarn liegen 2 daneben oder 1 daneben und eine
 *  Reihe hoeher oder tiefer.
 *
 *  Unveraendert aus Halma fuer FreeGEOS, nur sind Listen von Feldern hier
 *  Bytes, damit alles in ein Segment passt.
 *
 ***********************************************************************/

#define MAX_NODES   256         /* Felder: Stern 121, Quadrat 256 */
#define MAX_X       32
#define MAX_Y       17
#define NUM_DIRS    8
#define NO_NODE     0xffff
#define NOBODY      0xff

#define BOARD_STAR  0
#define BOARD_QUAD  1

#define MAX_SEATS   6           /* Haeuser: Stern 6, Quadrat 4 */
#define MAX_STONES  19          /* Figuren je Spieler, hoechstens */

/* Spielstaerken */
#define LV_EASY     0
#define LV_MID      1
#define LV_HARD     2

/* Das ganze Brett als Netz: nodeX/nodeY sind die Lage in
 * halben Feldern, nb[] die Nachbarn je Richtung, house[]
 * das Haus eines Feldes, who[] sein Besitzer (oder NOBODY). */
static word    numNodes;
static byte    nodeX[MAX_NODES], nodeY[MAX_NODES];
static word    nb[MAX_NODES][NUM_DIRS];         /* Nachbar oder NO_NODE */
static byte    house[MAX_NODES];                /* Haus von Platz n oder NOBODY */
static byte    dist[MAX_SEATS][MAX_NODES];      /* Weg bis zum Ziel des Platzes */
static byte    who[MAX_NODES];                  /* Spieler auf dem Feld, NOBODY = frei */

/* Richtungen: links, rechts, oben links, oben rechts, unten links,
 * unten rechts; nur beim Quadrat noch oben und unten */
#define DIR_LEFT    0
#define DIR_RIGHT   1
#define DIR_UL      2
#define DIR_UR      3
#define DIR_DL      4
#define DIR_DR      5
#define DIR_UP      6
#define DIR_DOWN    7

/* Mitspieler, soweit die Regeln sie kennen muessen */
static word    numPl;                           /* 2, 3, 4 oder 6 */
static word    numSt;                           /* Figuren je Spieler */
static byte    seatOf[MAX_SEATS];               /* Spieler -> Haus (und Farbe) */
static byte    goalOf[MAX_SEATS];               /* Spieler -> Zielhaus */
static byte    stones[MAX_SEATS][MAX_STONES];   /* Felder seiner Figuren */

/* Zufall */
static dword   sSeed = 1;
static word
Rnd(word n)                                     /* 0 .. n - 1 */
{
    sSeed = sSeed * 1103515245L + 12345;
    return (word) ((sSeed >> 16) & 0x7fff) % n;
}

/***********************************************************************
 *              Bretter aufbauen
 ***********************************************************************/

static word    gridNode[MAX_Y][MAX_X];          /* Feld an x, y */

/* Hausform im Quadrat, Zeile fuer Zeile ab der Ecke:
 * mit 19 Figuren ist die Ecke groesser als mit 13. Die
 * Zahlen sind die Brettform selbst, keine Rechnung. */
static const byte quad19[5] = { 5, 5, 4, 3, 2 };
static const byte quad13[5] = { 4, 4, 3, 2, 0 };

/* Haus, zu dem ein Feld gehoert */
static byte
HouseAt(word board, sword x, sword y)
{
    const byte *q = (numPl == 2) ? quad19 : quad13;
    word        r, c;
    byte        h;

    /* Stern: oben und unten je eine Spitze, links und
     * rechts je zwei. Die Mitte (Reihe 8) gehoert keinem
     * Haus; c misst den Abstand zur senkrechten Mitte. */
    if (board == BOARD_STAR) {
        if (y > 12) return 0;                   /* Spitze unten */
        if (y < 4) return 3;                    /* Spitze oben */
        /* seitliche Spitzen: je Reihe 4 .. 1 Felder am Rand */
        if (y == 8) return NOBODY;
        r = (y < 8) ? 7 - y : y - 9;
        c = (word) (x < 12 ? x : 24 - x);
        if (c > 3 + r) return NOBODY;
        if (y < 8) return (x < 12) ? 2 : 4;
        return (x < 12) ? 1 : 5;
    }
    x /= 2;
    r = (word) (y < 8 ? y : 15 - y);
    c = (word) (x < 8 ? x : 15 - x);
    if (r > 4 || c >= q[r]) return NOBODY;
    if (y >= 8) h = (x < 8) ? 0 : 3;            /* unten links, unten rechts */
    else h = (x < 8) ? 1 : 2;                   /* oben links, oben rechts */
    return h;
}

/***********************************************************************
 *              InitBoard
 ***********************************************************************
 * ZWECK:       Felder, Nachbarn, Haeuser und Wege fuer ein Brett anlegen
 *              und die Figuren in ihre Haeuser stellen.
 * PARAMETER:   board   BOARD_STAR oder BOARD_QUAD
 *              n       Mitspieler: 2, 3, 4, beim Stern auch 6
 ***********************************************************************/
static void
InitBoard(word board, word n)
{
    static const byte starRow[17] = { 1, 2, 3, 4, 13, 12, 11, 10, 9, 10, 11, 12, 13, 4, 3, 2, 1 };
    static const signed char dirX[NUM_DIRS] = { -2, 2, -1, 1, -1, 1, 0, 0 };
    static const signed char dirY[NUM_DIRS] = { 0, 0, -1, -1, 1, 1, -1, 1 };
    static const byte seats[2][7][MAX_SEATS] = {    /* [Brett][Mitspieler] */
        { { 0 }, { 0 }, { 0, 3 }, { 0, 2, 4 }, { 0, 1, 3, 4 }, { 0 }, { 0, 1, 2, 3, 4, 5 } },
        { { 0 }, { 0 }, { 0, 2 }, { 0, 1, 2 }, { 0, 1, 2, 3 }, { 0 }, { 0 } }
    };
    word  i, k, p, m;
    sword x, y, dx, dy, d, gx, gy;

    numPl = n;
    numNodes = 0;
    for (y = 0; y < MAX_Y; y++) for (x = 0; x < MAX_X; x++) gridNode[y][x] = NO_NODE;
    m = (board == BOARD_STAR) ? 17 : 16;
    for (y = 0; y < (sword) m; y++) {
        k = (board == BOARD_STAR) ? starRow[y] : 16;
        x = (board == BOARD_STAR) ? 13 - (sword) k : 0;
        for (; k; k--, x += 2) {
            nodeX[numNodes] = (byte) x;
            nodeY[numNodes] = (byte) y;
            house[numNodes] = HouseAt(board, x, y);
            gridNode[y][x] = numNodes++;
        }
    }
    /* Nachbarn einmal aus den Koordinaten ableiten, statt
     * sie bei jedem Zug neu zu suchen. Auf dem Stern gibt
     * es kein geradeaus hoch/runter, nur die Schraege. */
    for (i = 0; i < numNodes; i++) {
        who[i] = NOBODY;
        for (k = 0; k < NUM_DIRS; k++) {
            nb[i][k] = NO_NODE;
            if (board == BOARD_STAR && k >= DIR_UP) continue;
            dx = dirX[k];
            if (board == BOARD_QUAD) dx *= (k >= DIR_UL) ? 2 : 1;
            x = nodeX[i] + dx;
            y = nodeY[i] + dirY[k];
            if (x < 0 || y < 0 || x >= MAX_X || y >= MAX_Y) continue;
            nb[i][k] = gridNode[y][x];
        }
    }

    /* Wege: bis zur aeussersten Spitze des Zielhauses, in halben Schritten.
     * Ein kleiner Zuschlag haelt die Figuren in der Mitte des Weges. */
    /* Je Spieler Start- und Zielhaus festlegen und fuer
     * jedes Feld die Weglaenge zur Zielspitze merken.
     * dist[] ist die Grundlage der Computer-Bewertung. */
    for (p = 0; p < n; p++) {
        static const byte tipX[2][MAX_SEATS] = { { 12, 0, 0, 12, 24, 24 }, { 0, 0, 30, 30, 0, 0 } };
        static const byte tipY[2][MAX_SEATS] = { { 16, 12, 4, 0, 4, 12 }, { 15, 0, 0, 15, 0, 0 } };

        seatOf[p] = seats[board][n][p];
        goalOf[p] = (board == BOARD_STAR) ? (byte) ((seatOf[p] + 3) % 6) : (byte) ((seatOf[p] + 2) % 4);
        gx = tipX[board][goalOf[p]];
        gy = tipY[board][goalOf[p]];
        for (i = 0; i < numNodes; i++) {
            dx = nodeX[i] - gx;
            dy = nodeY[i] - gy;
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            /* Wegmass ohne Wurzel: Schraege zaehlt einfach,
             * geradeaus doppelt. Die genauen Gewichte sind
             * Erfahrungswerte, im Code nicht hergeleitet. */
            if (board == BOARD_STAR) {
                d = 2 * dy;
                if (dx > dy) d += dx - dy;
            } else {
                dx /= 2;                        /* Koenigszuege, */
                d = (dx > dy) ? 2 * dx : 2 * dy;    /* Mitte bevorzugt */
                d += (dx > dy) ? (dx - dy) / 4 : (dy - dx) / 4;
            }
            dist[p][i] = (byte) d;
        }
        k = 0;
        for (i = 0; i < numNodes; i++) {
            if (house[i] != seatOf[p]) continue;
            who[i] = (byte) p;
            stones[p][k++] = (byte) i;
        }
        numSt = k;
    }
}

/***********************************************************************
 *              Zuege einer Figur
 ***********************************************************************/

/* Ergebnis von FindMoves: erreichbare Felder und der Weg dorthin */
static byte    reach[MAX_NODES];                /* Zielfelder */
static word    numReach;
static byte    from[MAX_NODES];                 /* von hier aus erreicht */
static word    seen[MAX_NODES];                 /* == seenNow: schon erreicht */
static word    seenNow;
static byte    queue[MAX_NODES];

/***********************************************************************
 *              FindMoves
 ***********************************************************************
 * ZWECK:       Alle Felder suchen, die eine Figur in diesem Zug erreicht.
 *              Breitensuche, darum ist der Weg in from[] der kuerzeste.
 * PARAMETER:   s   Feld der Figur
 * VERAENDERT:  reach, numReach, from, seen
 ***********************************************************************/
static void
FindMoves(word s)
{
    word    p = who[s], goal = goalOf[p], head = 0, tail = 0, n, a, b, k;
    Boolean inside = (house[s] == goal);        /* darf das Ziel nicht verlassen */

    /* seenNow laeuft irgendwann ueber; dann einmal alle
     * Marken loeschen und von vorn zaehlen. */
    if (++seenNow == 0) {                       /* nach 65535 Suchen von vorn */
        for (n = 0; n < MAX_NODES; n++) seen[n] = 0;
        seenNow = 1;
    }
    numReach = 0;
    seen[s] = seenNow;
    queue[tail++] = (byte) s;
    who[s] = NOBODY;                            /* sie springt nicht ueber sich */
    /* Breitensuche nur ueber Spruenge: Ueber eine Figur
     * auf das freie Feld dahinter, von dort weiter. Die
     * eigene Figur wird kurz weggenommen, damit sie sich
     * nicht selbst als Sprungbrett dient. */
    while (head < tail) {
        n = queue[head++];
        for (k = 0; k < NUM_DIRS; k++) {
            a = nb[n][k];
            if (a == NO_NODE || who[a] == NOBODY) continue;
            b = nb[a][k];
            if (b == NO_NODE || who[b] != NOBODY || seen[b] == seenNow) continue;
            seen[b] = seenNow;
            from[b] = (byte) n;
            queue[tail++] = (byte) b;
            if (!inside || house[b] == goal) reach[numReach++] = (byte) b;
        }
    }
    /* Einfache Schritte erst nach den Spruengen, und nur
     * auf Felder, die kein Sprung schon erreicht hat.
     * Im Zielhaus darf man ruecken, es aber nicht verlassen. */
    for (k = 0; k < NUM_DIRS; k++) {            /* einfache Schritte */
        a = nb[s][k];
        if (a == NO_NODE || who[a] != NOBODY || seen[a] == seenNow) continue;
        seen[a] = seenNow;
        from[a] = (byte) s;
        if (!inside || house[a] == goal) reach[numReach++] = (byte) a;
    }
    who[s] = (byte) p;
}

/* Figur Nummer i des Spielers p nach b setzen */
static void
PutStone(word p, word i, word b)
{
    who[stones[p][i]] = NOBODY;
    stones[p][i] = (byte) b;
    who[b] = (byte) p;
}

/* Figuren im eigenen Zielhaus */
static word
NumHome(word p)
{
    word i, n = 0;
    for (i = 0; i < numSt; i++) if (house[stones[p][i]] == goalOf[p]) n++;
    return n;
}

/* Ist Spieler p am Ziel? */
static Boolean
HasWon(word p)
{
    word i, n = NumHome(p);

    if (n == numSt) return TRUE;
    if (n * 2 <= numSt) return FALSE;
    for (i = 0; i < numNodes; i++) {
        if (house[i] == goalOf[p] && who[i] == NOBODY) return FALSE;
    }
    return TRUE;
}

/***********************************************************************
 *              IsLocked
 ***********************************************************************
 * ZWECK:       Ist Spieler p fuer immer eingesperrt? So geht es selten
 *              einem, dessen letzte Figur noch in der Spitze des Start-
 *              hauses steht, wenn davor schon andere fertig sind: Deren
 *              Figuren ruecken nie mehr weg. Er bekommt dann den naechsten
 *              Platz, sonst waere das Spiel nie zu Ende.
 * PARAMETER:   place   je Spieler sein Platz, 0 = noch unterwegs
 ***********************************************************************/
static Boolean
IsLocked(word p, const byte *place)
{
    word i, k, a, n;

    for (i = 0; i < numSt; i++) {
        n = stones[p][i];
        if (house[n] == goalOf[p]) continue;
        for (k = 0; k < NUM_DIRS; k++) {        /* daneben und dahinter muss */
            a = nb[n][k];                       /* je ein Fertiger stehen */
            if (a == NO_NODE) continue;
            if (who[a] == NOBODY || !place[who[a]]) return FALSE;
            a = nb[a][k];
            if (a != NO_NODE && (who[a] == NOBODY || !place[who[a]])) return FALSE;
        }
    }
    return TRUE;
}

/* Kann Spieler p ueberhaupt ziehen? */
static Boolean
CanMove(word p)
{
    word i;
    for (i = 0; i < numSt; i++) {
        FindMoves(stones[p][i]);
        if (numReach) return TRUE;
    }
    return FALSE;
}

/***********************************************************************
 *              Computergegner
 ***********************************************************************
 *  Eine Stellung ist umso besser, je kuerzer die Wege zum Ziel sind. Der
 *  Weg zaehlt im Quadrat; so bleiben keine Nachzuegler zurueck, die am
 *  Ende allein und ohne Sprungbrett wandern muessten.
 *
 *  Leicht und Mittel sehen einen eigenen Zug weit, Schwer zwei: Er nimmt
 *  die besten Zuege in die engere Wahl und probiert dazu jeden folgenden.
 *  Gerechnet wird in kleinen Happen (ThinkStep), damit nichts stockt.
 ***********************************************************************/

#define NUM_CAND    10          /* engere Wahl */
typedef struct {
    byte    stone;              /* Nummer der Figur */
    word    to;
    sword   gain;               /* Gewinn dieses Zuges */
} Cand;
static Cand    cand[NUM_CAND];
static word    numCand, thinkAt, thinkBest, thinkPl, thinkLv;
static sword   thinkVal;

/* Kosten einer Figur: Weglaenge im Quadrat, damit keine
 * Nachzuegler zurueckbleiben. Zuschlaege fuer Start- und
 * fremde Haeuser; die Zahlen sind Erfahrungswerte. */
static sword
Cost(word p, word n)
{
    sword d = dist[p][n], c = d * d / 2 + d * 6;

    if (house[n] == goalOf[p]) c -= 24;         /* drin ist drin */
    if (house[n] == seatOf[p]) c += 14;         /* raus aus dem Startloch */
    /* fremde Haeuser an der Seite halten nur auf */
    if (house[n] != NOBODY && house[n] != goalOf[p] && house[n] != seatOf[p]) c += 6;
    return c;
}

/***********************************************************************
 *              EndCost
 ***********************************************************************
 * ZWECK:       Bewertung im Endspiel, wenn nur noch wenige draussen sind:
 *              Fuer jede davon zaehlt der Weg bis zur naechsten Luecke im
 *              Zielhaus. Die kann auch am Rand liegen, wo der Weg zur
 *              Spitze des Hauses laenger wird; Cost() faende sie nie.
 * RUECKGABE:   Kosten der ganzen Stellung
 ***********************************************************************/
static Boolean endGame;                 /* TRUE = EndCost benutzen */
#define END_STONES  3                   /* so viele duerfen noch draussen sein */

/* Endspiel: Wenige Figuren draussen, dann zaehlt nur noch,
 * wie weit sie von den freien Plaetzen im Zielhaus sind.
 * 60 je Figur draussen macht Hineinkommen immer wichtiger. */
static sword
EndCost(word p)
{
    static byte hole[MAX_STONES];
    word  holes = 0, i, k, n;
    sword sum = 0, dx, dy, d, best;

    for (i = 0; i < numNodes; i++) {
        if (house[i] == goalOf[p] && who[i] == NOBODY) hole[holes++] = (byte) i;
    }
    for (i = 0; i < numSt; i++) {
        n = stones[p][i];
        if (house[n] == goalOf[p]) {
            sum += dist[p][n];          /* aufruecken, damit vorn Platz wird */
            continue;
        }
        best = holes ? 60 : 0;          /* Haus voll: Er darf draussen bleiben */
        for (k = 0; k < holes; k++) {
            dx = nodeX[n] - nodeX[hole[k]];
            dy = nodeY[n] - nodeY[hole[k]];
            if (dx < 0) dx = -dx;
            if (dy < 0) dy = -dy;
            d = (numNodes == MAX_NODES) ? ((dx > 2 * dy) ? dx : 2 * dy)
                                        : 2 * dy + ((dx > dy) ? dx - dy : 0);
            if (d < best) best = d;
        }
        sum += 60 + best * 20;
    }
    return sum;
}

/* Gewinn eines Zuges: Kosten vorher minus nachher. Im
 * Endspiel wird der Zug probeweise ausgefuehrt und die
 * ganze Stellung neu bewertet, danach zurueckgenommen. */
static sword
Gain(word p, word i, word b, sword c)
{
    word  old;
    sword g;

    if (!endGame) return c - Cost(p, b);
    old = stones[p][i];
    PutStone(p, i, b);
    g = HasWon(p) ? 8000 : c - EndCost(p);
    PutStone(p, i, old);
    return g;
}

/* Besten Gewinn eines einzelnen Zuges suchen */
static sword
BestGain(word p)
{
    word  i, k;
    sword c, g, best = -9999;

    for (i = 0; i < numSt; i++) {
        c = endGame ? EndCost(p) : Cost(p, stones[p][i]);
        FindMoves(stones[p][i]);
        for (k = 0; k < numReach; k++) {
            g = Gain(p, i, reach[k], c);
            if (g > best) best = g;
        }
    }
    return best;
}

/* Denken beginnen: engere Wahl fuer Spieler p aufstellen */
static void
ThinkStart(word p, word level)
{
    word  i, k, j;
    sword c, g;

    thinkPl = p;
    thinkLv = level;
    thinkAt = 0;
    thinkBest = NO_NODE;
    thinkVal = -32000;
    numCand = 0;
    endGame = (numSt - NumHome(p) <= END_STONES);
    for (i = 0; i < numSt; i++) {
        c = endGame ? EndCost(p) : Cost(p, stones[p][i]);
        FindMoves(stones[p][i]);
        for (k = 0; k < numReach; k++) {
            g = Gain(p, i, reach[k], c);
            if (level == LV_EASY && !endGame) g = g / 2 + (sword) Rnd(110); /* schaut nicht so genau hin */
            else g = g * 2 + (sword) Rnd(level == LV_HARD ? 3 : 7);
            /* einsortieren */
            if (numCand == NUM_CAND && g <= cand[NUM_CAND - 1].gain) continue;
            j = (numCand < NUM_CAND) ? numCand++ : NUM_CAND - 1;
            for (; j && cand[j - 1].gain < g; j--) cand[j] = cand[j - 1];
            cand[j].stone = (byte) i;
            cand[j].to = reach[k];
            cand[j].gain = g;
        }
    }
}

/* Einen Zug aus der engeren Wahl pruefen. RUECKGABE: TRUE = fertig; der
 * beste steht dann in cand[thinkBest] (NO_NODE = kein Zug moeglich) */
/* Schwer prueft je Kandidat auch den besten eigenen
 * Folgezug und nimmt den besten Gesamtwert. Ein Aufruf
 * je Kandidat, damit die Oberflaeche nicht stockt. */
static Boolean
ThinkStep(void)
{
    Cand *c = &cand[thinkAt];
    word  old;
    sword v;

    if (thinkAt >= numCand) return TRUE;
    if (thinkLv != LV_HARD) {
        thinkBest = 0;
        return TRUE;
    }
    old = stones[thinkPl][c->stone];
    PutStone(thinkPl, c->stone, c->to);
    v = HasWon(thinkPl) ? 30000 : c->gain + BestGain(thinkPl) * 2 + c->gain / 8;
    PutStone(thinkPl, c->stone, old);
    if (v > thinkVal) {
        thinkVal = v;
        thinkBest = thinkAt;
    }
    return ++thinkAt >= numCand;
}

