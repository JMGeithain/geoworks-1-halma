/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     hmlogik.c  -  Spielablauf und Bewegung
 *
 *  Ein Zug laeuft durch diese Abschnitte (sPhase):
 *      PH_DEAL     nur am Anfang: die Figuren fallen auf ihre Felder
 *      PH_IDLE     warten: auf den Menschen, oder der Computer denkt
 *      PH_MOVE     die Figur huepft von Feld zu Feld
 *      PH_PARTY    jemand ist fertig: Freudentanz und Konfetti
 *  Danach ist der Naechste dran (NextPlayer).
 *
 *  Step() rechnet alles um 1/30 Sekunde weiter. Gezeichnet wird hier
 *  nichts; was sich aendert, wird nur vermerkt: Stone.moved, sSide,
 *  sFull und Dirty().
 *
 ***********************************************************************/

/***********************************************************************
 *              Kleine Helfer
 ***********************************************************************/

/* Ist ein Mensch dran und darf etwas tun? */
static Boolean
HumanTurn(void)
{
    return sMode == M_GAME && sPhase == PH_IDLE && !sPanel &&
           sGame.kind[sGame.cur] == PL_HUMAN;
}

/* Mitteilung rechts. name = NULL: ohne Spielernamen */
static void
SetMsg(const char *name, const char *text, Boolean loud)
{
    sMsgName = name;
    sMsg = text;
    sMsgLoud = loud;
    sSide |= SIDE_MSG;
}

static void    PlacePanel(void);

static void
SetPanel(byte kind)
{
    if ((sPanel == PN_SETUP) != (kind == PN_SETUP)) sFull = TRUE;  /* andere Groesse */
    sPanel = kind;
    PlacePanel();
    sPanelNew = TRUE;
    sSide |= SIDE_BTN;
}

/* Die Felder, die im Augenblick markiert sind, neu zeichnen lassen */
static void
DirtyMarks(void)
{
    word i;
    for (i = 0; i < numTgt; i++) DirtyNode(tgt[i]);
}

/* Auswahl aufheben */
static void
Unselect(void)
{
    DirtyMarks();
    numTgt = 0;
    sHint = NO_NODE;
    if (sSel != NO_STONE) {
        stone[sSel].anim = A_NONE;
        stone[sSel].high = 0;
        stone[sSel].pose = POSE_STAND;
        stone[sSel].moved = TRUE;
    }
    sSel = NO_STONE;
}

/* Spur des letzten Zuges entfernen */
static void
ClearTrace(void)
{
    word i;
    for (i = 0; i < sTraceN; i++) DirtyNode(sTrace[i]);
    sTraceN = 0;
}

/***********************************************************************
 *              Aufteilung nach der Fenstergroesse
 ***********************************************************************/

/* Tafel mitten auf dem Brett; "Neues Spiel" ist hoeher als die anderen */
static void
PlacePanel(void)
{
    sword h;

    pnl = ((bW - Z(PANEL_W)) / 2) & ~7;
    if (pnl < 0) pnl = 0;
    pnr = (pnl + Z(PANEL_W)) & ~7;
    if (pnr > bW) pnr = bW;
    h = Z(sPanel == PN_SETUP ? SETUP_H : PANEL_H);
    pnt = (H - h) / 2;
    pnb = pnt + h;
}

/* Figur ruhig auf ihr Feld stellen */
static void
PlaceStone(Stone *s)
{
    s->anim = A_NONE;
    s->cx = nodeCX[s->node];
    s->cy = nodeCY[s->node];
    s->high = 0;
    s->shake = 0;
    s->pose = POSE_STAND;
    s->hidden = FALSE;
    s->moved = TRUE;
}

/***********************************************************************
 *              Layout
 ***********************************************************************
 * ZWECK:       Alles nach der Fenstergroesse W x H einteilen: Massstab,
 *              Seitentafel, Brett, Formen, Tafel. Laufende Bewegungen
 *              springen dabei an ihr Ziel.
 * AUFGERUFEN:  TakeSize und NewGame
 ***********************************************************************/
static void
Layout(void)
{
    word  i;
    sword aw, ah, u, v, w, h;

    sLaidW = W;
    sLaidH = H;
    sz = (W >= 1140 && H >= 720) ? 4 : (W >= 800 && H >= 500) ? 3 : 2;

    /* Seitentafel rechts */
    bW = (W - Z(150)) & ~7;
    rowT = Z(36);
    btnT = H - Z(24 * NUM_BTN + 4);
    rowH = (btnT - Z(H < 330 ? 34 : 48) - rowT) / (sword) numPl;    /* Rest: Mitteilung */
    if (rowH > Z(34)) rowH = Z(34);

    /* Brett: so gross wie moeglich. Masse in Feldabstaenden u: Der Stern
     * ist mit Rand 13,9 breit und 13,7 hoch, das Quadrat 16,2 und 14,3. */
    rimW = Z(9);
    aw = bW - 2 * rimW - Z(14);
    ah = H - 2 * rimW - Z(14);
    if (sGame.board == BOARD_STAR) {
        u = (sword) ((sdword) aw * 100 / 1385);
        v = (sword) ((sdword) ah * 100 / 1370);
    } else {
        u = (sword) ((sdword) aw * 100 / 1620);
        v = (sword) ((sdword) ah * 100 / 1430);
    }
    if (v < u) u = v;
    if (u > MAX_U) u = MAX_U;
    if (u < 14) u = 14;
    sU = u;
    /* Die Faktoren 1385/1370 und 1620/1430 sind die
     * Ausdehnung des jeweiligen Bretts in Hundertsteln
     * von sU; sie stehen so im Code, ohne Herleitung. */
    if (sGame.board == BOARD_STAR) {
        sRow = (sword) ((sdword) u * 16 * 762 / 1000);
        w = (sword) ((sdword) u * 1385 / 100);
        h = (sword) ((sdword) u * 1370 / 100);
        bdL = (bW - w) / 2;
        bdT = (H - h) / 2 - Z(1);
        sOrgX = FIX(bdL) + (FIX(w) - u * 16 * 12) / 2;
        sOrgY = FIX(bdT) + u * 15;
    } else {
        sRow = (sword) ((sdword) u * 16 * 86 / 100);
        w = u * 16 + 2 * Z(1);
        h = PIX(sRow * 16) + u / 3;
        bdL = (bW - w) / 2;
        bdT = (H - h) / 2 - Z(1);
        sOrgX = FIX(bdL + Z(1)) + u * 8;
        sOrgY = FIX(bdT + u / 3 - Z(1)) + sRow / 2;
    }
    bdR = bdL + w;
    bdB = bdT + h;
    BuildBoard();
    BuildShapes(u);

    PlacePanel();

    /* Groessenaenderung beendet laufende Bewegungen:
     * Figuren springen an ihr Ziel, Konfetti verschwindet,
     * danach wird einmal alles neu gezeichnet (sFull). */
    for (i = 0; i < NUM_BITS; i++) bits[i].on = bits[i].shown = FALSE;
    if (sPhase == PH_MOVE) {                    /* Sprung abkuerzen */
        sPathAt = sPathN;
    }
    for (i = 0; i < sStones; i++) {
        stone[i].shown = FALSE;
        if (stone[i].anim == A_HOP) stone[i].node = sPath[sPathN - 1];
        PlaceStone(&stone[i]);
    }
    if (sSel != NO_STONE) stone[sSel].anim = A_PICKED;
    sFull = TRUE;
}

/***********************************************************************
 *              HALMA.SAV
 ***********************************************************************/

/* Zu welchem Rekord gehoert dieses Spiel? Reihenfolge wie recName */
static word
RecIndex(void)
{
    if (sGame.board == BOARD_QUAD) return numPl + 2;
    return (numPl == 6) ? 3 : numPl - 2;
}

/* Hat ein Mensch mit so wenigen Zuegen gewonnen wie noch nie? */
static void
CheckRecord(word p)
{
    Record *r = &sRec[RecIndex()];

    if (sGame.kind[p] != PL_HUMAN || sGame.helped) return;
    if (r->turns && r->turns <= sGame.turn) return;
    strcpy(r->name, sGame.name[p]);
    r->turns = sGame.turn;
    sNewRec = TRUE;
    SaveAll();
}

/***********************************************************************
 *              Konfetti
 ***********************************************************************/

static void
Confetti(word count)
{
    Bit *c;

    for (c = bits; c < bits + NUM_BITS && count; c++) {
        if (c->on) continue;
        c->on = TRUE;
        c->col = (byte) Rnd(6);
        c->x = FIX(Z(20) + (sword) Rnd(bW - Z(40)));
        c->y = -FIX((sword) Rnd(H / 2));                /* nach und nach */
        c->vx = Z((sword) Rnd(33) - 16);
        c->vy = Z(30 + Rnd(30));
        c->turn = Rnd(32768U) * 2;
        c->spin = 1800 + Rnd(4000);
        count--;
    }
}

static void
StepConfetti(void)
{
    Bit *c;

    for (c = bits; c < bits + NUM_BITS; c++) {
        if (!c->on) continue;
        c->y += c->vy;
        c->x += c->vx + Wave(c->turn / 2, Z(40)) - Z(20);       /* schaukelt */
        c->turn += c->spin;
        if (c->y > FIX(H)) c->on = FALSE;
    }
}

/***********************************************************************
 *              Bewegung der Figuren
 ***********************************************************************/

/* Wurfbahn: Hoehe h bei t von d Schritten */
static sword
Arc(sword h, word t, word d)
{
    return (sword) ((sdword) h * 4 * t * (d - t) / ((sdword) d * d));
}

/* Von a nach b, t von d Schritten, mit sanftem Anfang und Ende */
static sword
Glide(sword a, sword b, word t, word d)
{
    sdword p = (sdword) t * 256 / d;
    p = p * p / 256 * (768 - 2 * p) / 256;
    return a + (sword) ((sdword) (b - a) * p / 256);
}

/* Naechsten Sprung des Weges sPath beginnen. jump wird
 * an der Feldentfernung erkannt: Sprungfelder liegen
 * doppelt so weit auseinander wie Schrittfelder. */
static void
NextHop(Stone *s)
{
    word  a = sPath[sPathAt], b = sPath[sPathAt + 1];
    sword dx = nodeX[a] - nodeX[b], dy = nodeY[a] - nodeY[b];

    if (dx < 0) dx = -dx;
    if (dy < 0) dy = -dy;
    sPathAt++;
    s->node = b;
    s->anim = A_HOP;
    s->t = 0;
    s->sx = nodeCX[a];
    s->sy = nodeCY[a];
    s->jump = (dx == 4 || dy == 2);     /* ueber jemanden hinweg */
    s->dur = s->jump ? 13 : 9;
    if (sOpts & OPT_QUICK) s->dur = s->dur * 5 / 9;
}

/***********************************************************************
 *              StepStone
 ***********************************************************************
 * ZWECK:       Eine Figur einen Schritt weiter bewegen.
 * HINWEIS:     Beim Huepfen gehoeren die ersten zwei Schritte dem
 *              Schwungholen, die letzten zwei dem Einfedern. So wirken die
 *              Figuren aus Gummi und nicht aus Holz.
 ***********************************************************************/
static void
StepStone(Stone *s)
{
    word  d, t;
    sword h;

    if (s->blink && !--s->blink) s->moved = TRUE;
    if (s->anim == A_NONE) return;
    s->t++;
    if (s->t <= 0) return;                      /* wartet noch */
    t = (word) s->t;
    d = s->dur;

    /* Jede Bewegungsart ist ein kleiner Ablauf ueber
     * t von dur Schritten: Fallen mit Abfedern, Huepfen
     * mit Schwungholen, Nicken, Schuetteln, Tanzen,
     * Gleiten. Negatives t heisst: noch warten. */
    switch (s->anim) {
    case A_DROP:                                /* faellt vom Himmel */
        s->moved = TRUE;
        s->hidden = FALSE;
        if (t < d) {
            h = sU * 5;
            s->high = FIX(h) - (sword) ((sdword) FIX(h) * t / d * t / d);
            s->pose = POSE_TALL;
        } else if (t == d) {
            s->high = 0;
            s->pose = POSE_DUCK;
            SndSoft(SND_DROP);
        } else if (t < d + 10) {                /* prallt noch einmal ab */
            s->high = Arc(sU * 5, t - d, 10);
            s->pose = (t < d + 3) ? POSE_SQUASH : POSE_STAND;
        } else if (t < d + 12) {
            s->high = 0;
            s->pose = POSE_SQUASH;
        } else PlaceStone(s);
        return;

    case A_HOP:                                 /* der Zug */
        s->moved = TRUE;
        if (t < 2) {
            s->pose = POSE_DUCK;
        } else if (t < d - 1) {
            t -= 1;
            d -= 2;
            s->cx = Glide(s->sx, nodeCX[s->node], t, d);
            s->cy = Glide(s->sy, nodeCY[s->node], t, d);
            s->high = Arc(s->jump ? sU * 19 : sU * 9, t, d);
            s->pose = (t * 3 < d) ? POSE_TALL : POSE_STAND;
        } else if (t < d + 1) {
            s->cx = nodeCX[s->node];
            s->cy = nodeCY[s->node];
            s->high = 0;
            if (s->pose < POSE_SQUASH || s->pose == POSE_TALL) {
                Snd(SND_HOP0 + (sPathAt > 8 ? 7 : sPathAt - 1));
            }
            s->pose = (t < d) ? POSE_DUCK : POSE_SQUASH;
        } else if (sPathAt + 1 < sPathN) NextHop(s);
        else PlaceStone(s);
        return;

    case A_PICKED:                              /* ausgewaehlt: huepft leise */
        s->moved = TRUE;
        t %= 18;
        s->high = (t < 12) ? Arc(sU * 4, t, 12) : 0;
        s->pose = (t >= 12 && t < 14) ? POSE_SQUASH : POSE_STAND;
        return;

    case A_NOD:                                 /* unter dem Mauszeiger */
        s->moved = TRUE;
        if (t < 8) s->high = Arc(sU * 3, t, 8);
        else PlaceStone(s);
        return;

    case A_SHAKE:                               /* kann nicht ziehen */
        s->moved = TRUE;
        s->shake = (t & 2) ? Z(1) : -Z(1);
        if (t > 11) PlaceStone(s);
        return;

    case A_DANCE:                               /* Freude */
        s->moved = TRUE;
        t %= 16;
        s->high = (t < 12) ? Arc(sU * 9, t, 12) : 0;
        s->pose = (t < 4) ? POSE_TALL : (t < 12) ? POSE_STAND : POSE_DUCK;
        if (s->t > (sword) d && t == 15) PlaceStone(s);
        return;

    case A_SLIDE:                               /* Zug zurueck: gleitet heim */
        s->moved = TRUE;
        if (t < d) {
            s->cx = Glide(s->sx, nodeCX[s->node], t, d);
            s->cy = Glide(s->sy, nodeCY[s->node], t, d);
            s->high = Arc(sU * 6, t, d);
        } else PlaceStone(s);
        return;
    }
}

/* Bewegt sich noch eine Figur von einem Feld zum anderen? */
static Boolean
StonesMoving(void)
{
    word i;
    for (i = 0; i < sStones; i++) {
        if (stone[i].anim == A_HOP || stone[i].anim == A_DROP || stone[i].anim == A_SLIDE) return TRUE;
    }
    return FALSE;
}

/* Leben auf dem Brett: Ab und zu blinzelt jemand oder schaut woandershin,
 * am liebsten dorthin, wo gerade etwas huepft */
static void
StepFaces(void)
{
    Stone *s = &stone[Rnd(sStones)];
    sbyte  lx, ly;
    word   r = Rnd(12);

    if (s->blink) return;
    if (r == 0) {
        s->blink = 9;
        s->moved = TRUE;
        return;
    }
    if (sPhase == PH_MOVE || r == 1) {
        if (sPhase == PH_MOVE) {
            const Stone *m = &stone[sMover];
            sword dx = m->cx - s->cx, dy = m->cy - s->cy;
            lx = (dx < -sU * 16) ? -1 : (dx > sU * 16) ? 1 : 0;
            ly = (dy < -sU * 16) ? -1 : (dy > sU * 16) ? 1 : 0;
        } else {
            lx = (sbyte) Rnd(3) - 1;
            ly = (sbyte) Rnd(3) - 1;
        }
        if (lx != s->lx || ly != s->ly) {
            s->lx = lx;
            s->ly = ly;
            s->moved = TRUE;
        }
    }
}

/***********************************************************************
 *              Spielablauf
 ***********************************************************************/

/* Figuren aus stones[][] aufstellen. Beim Fallenlassen
 * bekommt jede eine negative Startzeit, damit sie der
 * Reihe nach und nicht alle zugleich herunterkommen. */
static void
SetStones(Boolean drop)
{
    word   p, i;
    Stone *s = stone;

    for (p = 0; p < numPl; p++) {
        for (i = 0; i < numSt; i++, s++) {
            s->pl = (byte) p;
            s->col = (byte) ColorOf(p);
            s->node = stones[p][i];
            s->blink = 0;
            s->lx = s->ly = 0;
            s->happy = FALSE;
            s->shown = FALSE;
            PlaceStone(s);
            if (drop) {
                s->anim = A_DROP;
                s->hidden = TRUE;
                s->dur = 12;
                s->t = -(sword) (p * 5 + i * 2 + Rnd(4));
            }
        }
    }
    sStones = numPl * numSt;
}

/* Wer ist jetzt dran? Mitteilung und Wartezeit setzen */
static void
AskPlayer(void)
{
    const char *n = sGame.name[sGame.cur];

    sPhase = PH_IDLE;
    sPhaseT = 0;
    sThinking = FALSE;
    if (sPanel == PN_TITLE) SetMsg(NULL, StrGruss, FALSE);
    else if (sGame.kind[sGame.cur] == PL_HUMAN) SetMsg(n, StrDran, FALSE);
    else SetMsg(n, StrDenkt, FALSE);
    sSide |= SIDE_HEAD | SIDE_BTN | SIDE_ROWS;
}

/* Wie viele sind schon fertig? */
static word
NumDone(void)
{
    word i, n = 0;
    for (i = 0; i < numPl; i++) if (sGame.place[i]) n++;
    return n;
}

/* Ist das Spiel zu Ende? Ja, wenn nur noch einer unterwegs ist oder kein
 * Mensch mehr (und wenigstens einer fertig ist). Sehr selten verkeilen sich
 * die Letzten gegenseitig; dann ist nach MAX_TURNS Zuegen Schluss. */
static Boolean
AllOver(void)
{
    word i, humans = 0, left = 0, any = 0;

    for (i = 0; i < numPl; i++) {
        if (sGame.kind[i] == PL_HUMAN) any = 1;
        if (sGame.place[i]) continue;
        left++;
        if (sGame.kind[i] == PL_HUMAN) humans++;
    }
    if (left < numPl && sGame.turn > MAX_TURNS) return TRUE;
    return left <= 1 || (any && !humans);
}

static void
GameOver(void)
{
    word i, n = NumDone(), k, best, v, at;

    /* Wer noch unterwegs ist, wird nach Figuren im Ziel eingereiht */
    for (k = n; k < numPl; k++) {
        best = 0;
        at = NO_NODE;
        for (i = 0; i < numPl; i++) {
            if (sGame.place[i]) continue;
            v = NumHome(i) + 1;
            if (v > best) {
                best = v;
                at = i;
            }
        }
        sGame.place[at] = (byte) (k + 1);
    }
    sMode = M_OVER;
    sPhase = PH_IDLE;
    sGame.running = FALSE;
    SetMsg(NULL, StrEnde, TRUE);
    sSide = SIDE_ALL;
    if (sPanel != PN_SETUP) SetPanel(PN_OVER);  /* sonst siehe ClosePanel */
}

/* Weitergeben an den Naechsten, der noch spielt und ziehen kann */
/* Erst Eingesperrte auf ihren Platz setzen, dann den
 * naechsten Spieler suchen, der noch ziehen kann.
 * turn zaehlt die Runden, nicht die einzelnen Zuege. */
static void
NextPlayer(void)
{
    word tries, i;

    for (i = 0; i < numPl; i++) {
        if (!sGame.place[i] && IsLocked(i, sGame.place)) {
            sGame.place[i] = (byte) (NumDone() + 1);
        }
    }
    if (AllOver()) {
        GameOver();
        return;
    }
    for (tries = 0; tries < numPl; tries++) {
        if (++sGame.cur >= numPl) sGame.cur = 0;
        if (sGame.cur == sGame.first) sGame.turn++;
        if (!sGame.place[sGame.cur] && CanMove(sGame.cur)) break;
    }
    AskPlayer();
}

/***********************************************************************
 *              StartMove
 ***********************************************************************
 * ZWECK:       Figur nr auf das Feld to ziehen. Der Weg dorthin kommt aus
 *              from[], rueckwaerts gelesen.
 * PARAMETER:   to muss erreichbar sein
 ***********************************************************************/
static void
StartMove(word nr, word to)
{
    Stone *s = &stone[nr];
    word   n, i, a = s->node;

    ClearTrace();
    Unselect();
    FindMoves(a);
    if (seen[to] != seenNow) return;            /* darf nicht vorkommen */
    for (n = to, sPathN = 1; n != a; n = from[n]) sPathN++;
    for (n = to, i = sPathN; i; n = from[n]) {
        sPath[--i] = (byte) n;
        if (n == a) break;
    }
    /* fuer "Zurueck" merken; ist die Liste voll, faellt die aeltere Haelfte weg */
    if (sHistN == MAX_HIST) {
        for (i = 0; i < MAX_HIST / 2; i++) hist[i] = hist[i + MAX_HIST / 2];
        sHistN = MAX_HIST / 2;
    }
    hist[sHistN].nr = (byte) nr;
    hist[sHistN].from = (byte) a;
    hist[sHistN].to = (byte) to;
    sHistN++;

    PutStone(s->pl, nr - s->pl * numSt, to);
    sMover = nr;
    sPathAt = 0;
    sPhase = PH_MOVE;
    sSide |= SIDE_BTN;
    NextHop(s);
}

/* Der Zug ist zu Ende */
static void
Landed(void)
{
    const Stone *s = &stone[sMover];
    word  i, p = sGame.cur;

    sTraceN = 0;                                /* Spur: der ganze Weg */
    for (i = 0; i + 1 < sPathN; i++) {
        sTrace[sTraceN++] = sPath[i];
        DirtyNode(sPath[i]);
    }
    sSide |= SIDE_ROW << p;
    if (HasWon(p)) {
        sGame.place[p] = (byte) (NumDone() + 1);
        if (sGame.place[p] == 1) CheckRecord(p);
        for (i = 0; i < numSt; i++) {
            Stone *q = &stone[p * numSt + i];
            q->anim = A_DANCE;
            q->happy = TRUE;
            q->moved = TRUE;
            q->t = -(sword) (i * 2);
            q->dur = 80;
        }
        Confetti(NUM_BITS);
        Snd(SND_WIN);
        SetMsg(sGame.name[p], StrFertig, TRUE);
        sPhase = PH_PARTY;
        sPhaseT = 0;
        return;
    }
    if (house[s->node] == goalOf[p] && house[sPath[0]] != goalOf[p]) SndSoft(SND_HOME);
    NextPlayer();
}

/* Figur waehlen: Zielfelder aus reach[] in tgt[] kopieren,
 * weil die naechste Zugsuche reach[] ueberschreibt.
 * Ohne Ziel schuettelt sich die Figur statt zu huepfen. */
static void
Select(word nr)
{
    Stone *s;
    word   i;

    Unselect();
    if (nr == NO_STONE) return;
    s = &stone[nr];
    FindMoves(s->node);
    PlaceStone(s);
    s->t = 0;
    if (!numReach) {
        s->anim = A_SHAKE;
        Snd(SND_NO);
        SetMsg(NULL, StrFest, FALSE);
        return;
    }
    for (i = 0; i < numReach; i++) tgt[i] = reach[i];
    numTgt = numReach;
    sSel = nr;
    s->anim = A_PICKED;
    DirtyMarks();
    Snd(SND_PICK);
    SetMsg(sGame.name[sGame.cur], StrWohin, FALSE);
}

/* Neues Spiel: Einstellungen aus sSetup in sGame
 * uebernehmen, Brett aufbauen, Startspieler zufaellig
 * ziehen, Verlauf und Markierungen leer beginnen. */
static void
NewGame(void)
{
    word i;

    if (sSetup.board == BOARD_QUAD && sSetup.num > 4) sSetup.num = 4;
    memset(&sGame, 0, sizeof(sGame));
    sGame.version = GAME_VERSION;
    sGame.running = TRUE;
    sGame.board = sSetup.board;
    sGame.num = sSetup.num;
    sGame.level = sSetup.level;
    sGame.turn = 1;
    for (i = 0; i < MAX_SEATS; i++) {
        strcpy(sGame.name[i], sSetup.name[i]);
        sGame.kind[i] = sSetup.kind[i];
    }
    InitBoard(sGame.board, sGame.num);
    sGame.cur = sGame.first = (byte) Rnd(numPl);    /* das Los entscheidet */
    sMode = M_GAME;
    sNewRec = FALSE;
    sDirtyN = 0;
    sHistN = 0;
    sTraceN = 0;
    numTgt = 0;
    sHint = NO_NODE;
    sSel = NO_STONE;
    sHover = NO_STONE;
    sCursor = NO_NODE;
    sPanel = PN_NONE;
    SetStones(FALSE);
    if (sLaidW) Layout();
    SetStones(TRUE);
    sPhase = PH_DEAL;
    SetMsg(NULL, StrAufbau, FALSE);
    sFull = TRUE;
}

/***********************************************************************
 *              ResumeGame
 ***********************************************************************
 * ZWECK:       Angefangenes Spiel fortsetzen; LoadAll hat es nach sGame
 *              gelesen. Es muss plausibel sein: jede Figur auf einem
 *              eigenen Feld.
 * RUECKGABE:   FALSE = es gibt keins, oder der Eintrag passt nicht
 ***********************************************************************/
static Boolean
ResumeGame(void)
{
    word p, i, n;

    if (sGame.version != GAME_VERSION || !sGame.running || sGame.board > BOARD_QUAD ||
        sGame.num < 2 || sGame.num == 5 || sGame.num > 6 || sGame.cur >= sGame.num ||
        sGame.first >= sGame.num ||
        (sGame.board == BOARD_QUAD && sGame.num > 4)) return FALSE;
    InitBoard(sGame.board, sGame.num);
    for (n = 0; n < numNodes; n++) who[n] = NOBODY;
    for (p = 0; p < numPl; p++) {
        sGame.name[p][NAME_LEN] = 0;
        for (i = 0; i < numSt; i++) {
            n = sGame.at[p][i];
            if (n >= numNodes || who[n] != NOBODY) return FALSE;
            stones[p][i] = (byte) n;
            who[n] = (byte) p;
        }
    }
    sMode = M_GAME;
    SetStones(FALSE);
    if (sGame.place[sGame.cur]) NextPlayer();   /* war eben fertig geworden */
    else AskPlayer();
    return TRUE;
}

/* Vor dem Speichern einen laufenden Zug zu Ende
 * bringen: Sieg werten und weitergeben, damit der
 * gespeicherte Stand immer am Zuganfang steht. */
static void
PackGame(void)
{
    /* mitten im Freudentanz: der Naechste ist noch nicht bestimmt */
    if (sMode == M_GAME && (sPhase == PH_MOVE || sPhase == PH_PARTY)) {
        if (sPhase == PH_MOVE && HasWon(sGame.cur)) {
            sGame.place[sGame.cur] = (byte) (NumDone() + 1);
            if (sGame.place[sGame.cur] == 1) CheckRecord(sGame.cur);
        }
        NextPlayer();
    }
}

/***********************************************************************
 *              Computer
 ***********************************************************************/

/* Computerzug mit Pausen: erst denken lassen, dann
 * je Takt zwei Kandidaten pruefen und fruehestens
 * nach wait Schritten ziehen, damit es lesbar bleibt. */
static void
ComputerStep(void)
{
    word wait = (sOpts & OPT_QUICK) ? 6 : 16, i;

    if (!sThinking) {
        if (sPhaseT < 4) return;
        ThinkStart(sGame.cur, sGame.level);
        sThinking = TRUE;
        return;
    }
    for (i = 0; i < 2; i++) if (ThinkStep()) break;
    if (i == 2 || sPhaseT < wait) return;
    sThinking = FALSE;
    if (thinkBest == NO_NODE) {
        NextPlayer();
        return;
    }
    StartMove(sGame.cur * numSt + cand[thinkBest].stone, cand[thinkBest].to);
}

/***********************************************************************
 *              Step
 ***********************************************************************
 * ZWECK:       Das ganze Spiel 1/30 Sekunde weiterrechnen.
 * AUFGERUFEN:  GameStep in halma.c
 ***********************************************************************/
/* Ein Schritt fuer alles: Figuren, Konfetti, Gesichter,
 * pulsierende Zielringe und die huepfende Mini-Figur
 * in der Tafel; danach entscheidet sPhase den Ablauf. */
static void
Step(void)
{
    word i;

    if (sQuiet) sQuiet--;
    if (sNoteT && --sNoteT == 0) sSide |= SIDE_MSG;
    sPhaseT++;
    for (i = 0; i < sStones; i++) StepStone(&stone[i]);
    StepConfetti();
    if ((sOpts & OPT_FACES) && sPhase != PH_DEAL) StepFaces();

    /* Ringe pulsieren: klein, mittel, gross, mittel */
    if (++sPulseT >= 24) sPulseT = 0;
    if (numTgt && sPulseT % 6 == 0) {
        static const byte size[4] = { 0, 1, 2, 1 };
        sPulse = size[sPulseT / 6];
        DirtyMarks();
    }
    /* Figur in der Seitentafel huepft */
    if (sMode == M_GAME && !sPanel && sPhaseT <= MINI_TIME && (sPhaseT & 1)) {
        sMiniT = (sPhaseT == MINI_TIME) ? 0 : sMiniT + 1;
        sSide |= SIDE_MINI;
    }

    switch (sPhase) {
    case PH_DEAL:
        if (!StonesMoving()) AskPlayer();
        break;
    case PH_IDLE:
        if (sMode == M_GAME && !sPanel && sGame.kind[sGame.cur] == PL_COMP &&
            !StonesMoving()) ComputerStep();
        break;
    case PH_MOVE:
        if (stone[sMover].anim != A_HOP) Landed();
        break;
    case PH_PARTY:
        if (sPhaseT == 40) Confetti(NUM_BITS);
        if (sPhaseT > 110) NextPlayer();
        break;
    }
}

/***********************************************************************
 *              Eingaben
 ***********************************************************************/

/* Wie weit ist x, y von Feld n entfernt? Zum Quadrat; y ist gestaucht */
static dword
NodeDist(word n, sword x, sword y)
{
    sdword dx = PIX(nodeCX[n]) - x, dy = (PIX(nodeCY[n]) - y) * 5 / 4;
    return (dword) (dx * dx + dy * dy);
}

/* Feld bei x, y oder NO_NODE */
static word
NodeAt(sword x, sword y)
{
    word  i, best = NO_NODE;
    dword d, min = (dword) (word) sU * (word) sU / 3;

    for (i = 0; i < numNodes; i++) {
        d = NodeDist(i, x, y);
        if (d < min) {
            min = d;
            best = i;
        }
    }
    return best;
}

/* Figur unter dem Zeiger: Trefferflaeche schmaler am
 * Kopf als am Fuss, bei Ueberlappung gewinnt die
 * vorderste, also die mit dem groessten cy. NO_STONE = keine. */
static word
StoneAt(sword x, sword y)
{
    word  i, best = NO_STONE;
    sword w = shW[SH_PAWN], h = shH[SH_PAWN], dx, dy;

    for (i = 0; i < sStones; i++) {
        dx = x - PIX(stone[i].cx);
        dy = FOOT(&stone[i]) + PIX(stone[i].high) - y;  /* ab dem Fuss nach oben */
        if (dx < 0) dx = -dx;
        if (dy < 0 || dy >= h) continue;
        /* oben schmal, unten breit */
        if (dx > ((dy > h / 2) ? w / 4 + 1 : w / 2)) continue;
        if (best == NO_STONE || stone[i].cy > stone[best].cy) best = i;
    }
    return best;
}

static Boolean
IsTarget(word n)
{
    word i;
    for (i = 0; i < numTgt; i++) if (tgt[i] == n) return TRUE;
    return FALSE;
}

/* Feld anklicken oder mit der Tastatur bestaetigen */
static void
PickNode(word n)
{
    word i;

    if (n == NO_NODE) {
        if (sSel != NO_STONE) {
            Unselect();
            SetMsg(sGame.name[sGame.cur], StrDran, FALSE);
        }
        return;
    }
    if (sSel != NO_STONE && IsTarget(n)) {
        StartMove(sSel, n);
        return;
    }
    if (who[n] == sGame.cur) {
        for (i = 0; i < sStones && stone[i].node != n; i++) ;
        if (i == sSel) PickNode(NO_NODE);       /* noch einmal: loslassen */
        else Select(i);
        return;
    }
    PickNode(NO_NODE);
}

/* Tastatur-Zeiger versetzen; NO_NODE = ausblenden */
static void
SetCursor(word n)
{
    if (n == sCursor) return;
    if (n != NO_NODE) sHint = NO_NODE;          /* wer selbst sucht, braucht ihn nicht */
    DirtyNode(sCursor);
    sCursor = n;
    DirtyNode(sCursor);
}

static void
MoveCursor(word key)
{
    word n = sCursor, k, m;

    if (!HumanTurn()) return;
    if (n == NO_NODE) {                         /* bei der eigenen Figur anfangen */
        SetCursor(sSel != NO_STONE ? stone[sSel].node : stones[sGame.cur][0]);
        return;
    }
    switch (key) {
    case KEY_LEFT:   k = DIR_LEFT;   break;
    case KEY_RIGHT:  k = DIR_RIGHT;  break;
    case KEY_UP:     k = DIR_UP;     break;
    default:        k = DIR_DOWN;
    }
    if (sGame.board == BOARD_STAR && k >= DIR_UP) {     /* im Zickzack */
        k = (k == DIR_UP) ? DIR_UL : DIR_DL;
        if (nodeY[n] & 1) k++;
        m = nb[n][k];
        if (m == NO_NODE) m = nb[n][k ^ 1];
    } else m = nb[n][k];
    if (m != NO_NODE) SetCursor(m);
}

/* Zur naechsten eigenen Figur, die ziehen kann (Tabulator) */
static void
CycleStone(void)
{
    word i, k, base = sGame.cur * numSt;

    if (!HumanTurn()) return;
    k = (sSel != NO_STONE) ? sSel - base + 1 : 0;
    for (i = 0; i < numSt; i++, k++) {
        k %= numSt;
        FindMoves(stones[sGame.cur][k]);
        if (!numReach) continue;
        Select(base + k);
        SetCursor(stone[base + k].node);
        return;
    }
}

/* Tipp: der starke Computer schlaegt einen Zug vor */
static void
GiveHint(void)
{
    word nr, to;

    if (!HumanTurn()) return;
    ThinkStart(sGame.cur, LV_HARD);
    while (!ThinkStep()) ;
    if (thinkBest == NO_NODE) return;
    nr = sGame.cur * numSt + cand[thinkBest].stone;
    to = cand[thinkBest].to;
    SetCursor(NO_NODE);
    Select(nr);
    sHint = to;
    sGame.helped = TRUE;                        /* zaehlt nicht als Rekord */
    Snd(SND_HINT);
    SetMsg(NULL, StrVorschlag, FALSE);
}

/* Der wievielte in der Runde ist Spieler p? 0 = er hat angefangen */
static word
SinceFirst(word p)
{
    return (p + numPl - sGame.first) % numPl;
}

/***********************************************************************
 *              Undo
 ***********************************************************************
 * ZWECK:       Zuege zuruecknehmen bis zum letzten Zug eines Menschen.
 *              Alle betroffenen Figuren gleiten zugleich zurueck.
 ***********************************************************************/
static Boolean
CanUndo(void)
{
    word i;

    if (!HumanTurn()) return FALSE;
    for (i = 0; i < sHistN; i++) if (sGame.kind[stone[hist[i].nr].pl] == PL_HUMAN) return TRUE;
    return FALSE;
}

/* Undo nimmt Zuege zurueck, bis ein Mensch dran ist:
 * Computerzuege dazwischen werden mit zurueckgenommen,
 * Plaetze und Rundenzaehler dabei wieder geoeffnet. */
static void
Undo(void)
{
    const Hist *q;
    Stone *s;
    word   p;

    if (!CanUndo()) return;
    Unselect();
    ClearTrace();
    do {
        q = &hist[--sHistN];
        s = &stone[q->nr];
        p = s->pl;
        PutStone(p, q->nr - p * numSt, q->from);
        if (sGame.place[p]) {                   /* war schon fertig */
            word i;
            for (i = 0; i < numPl; i++) {
                if (sGame.place[i] > sGame.place[p]) sGame.place[i]--;
            }
            sGame.place[p] = 0;
            for (i = 0; i < numSt; i++) {
                stone[p * numSt + i].happy = FALSE;
                stone[p * numSt + i].moved = TRUE;
            }
        }
        if (s->anim != A_SLIDE) {
            s->sx = s->cx;
            s->sy = s->cy;
        }
        s->node = q->from;
        s->anim = A_SLIDE;
        s->t = 0;
        s->dur = 14;
        /* Reihenfolge ab dem, der angefangen hat: war das die Runde davor? */
        if (SinceFirst(p) >= SinceFirst(sGame.cur) && sGame.turn > 1) sGame.turn--;
        sGame.cur = (byte) p;
    } while (sGame.kind[p] != PL_HUMAN);
    sGame.helped = TRUE;
    Snd(SND_BACK);
    AskPlayer();
}

/* Kann Knopf i gerade benutzt werden? */
static Boolean
BtnCan(word i)
{
    if (i == BTN_HINT) return HumanTurn();
    if (i == BTN_UNDO) return CanUndo();
    return TRUE;
}

/* Tafel schliessen; nach dem Spielende beginnt ein neues Spiel */
static void
ClosePanel(void)
{
    byte old = sPanel;

    SetPanel(PN_NONE);
    if (old == PN_OVER) NewGame();
    if (old != PN_OVER && sMode == M_GAME && sPhase == PH_IDLE) AskPlayer();
    if ((old == PN_REC || old == PN_SETUP) && sMode == M_OVER) SetPanel(PN_OVER);
}

/* Klick-Reihenfolge: erst Tafel-Knoepfe, dann eine
 * offene Tafel schliessen, dann erst das Brett. Ein
 * Zielring geht vor der Figur, die darauf stehen kann. */
static void
ClickAt(sword x, sword y)
{
    word i, n;
    static Box b;

    if (x >= bW) {
        for (i = 0; i < NUM_BTN; i++) {
            BtnRect(i, &b);
            if (x >= b.l && x < b.r && y >= b.t && y < b.b && BtnCan(i)) {
                sBtn = (byte) (i + 1);
                sSide |= SIDE_BTN;
            }
        }
        return;
    }
    if (sPanel == PN_SETUP) {
        SetupClick(x, y);
        return;
    }
    if (sPanel) {
        ClosePanel();
        return;
    }
    if (!HumanTurn()) return;
    SetCursor(NO_NODE);
    n = NodeAt(x, y);
    /* Ein Ziel geht vor, auch wenn dort der Kopf einer Figur aus der Reihe
     * davor hineinragt */
    if (n != NO_NODE && sSel != NO_STONE && IsTarget(n)) {
        PickNode(n);
        return;
    }
    i = StoneAt(x, y);
    if (i != NO_STONE && stone[i].pl == sGame.cur) n = stone[i].node;
    PickNode(n);
}

/* Zeiger bewegt: Die eigene Figur darunter nickt kurz */
static void
HoverAt(sword x, sword y)
{
    word i = NO_STONE;

    if (HumanTurn() && x < bW) i = StoneAt(x, y);
    if (i != NO_STONE && stone[i].pl != sGame.cur) i = NO_STONE;
    if (i == sHover) return;
    sHover = i;
    if (i != NO_STONE && stone[i].anim == A_NONE) {
        stone[i].anim = A_NOD;
        stone[i].t = 0;
    }
}

/***********************************************************************
 *              Busy
 ***********************************************************************
 * RUECKGABE:   TRUE = es bewegt sich etwas, voller Takt
 *              FALSE = hoechstens die Gesichter leben
 ***********************************************************************/
static Boolean
Busy(void)
{
    word i;

    if (sFull || sSide || sPanelNew) return TRUE;
    if (sPhase != PH_IDLE || numTgt) return TRUE;
    if (sMode == M_GAME && !sPanel && sPhaseT < MINI_TIME) return TRUE;
    if (sMode == M_GAME && !sPanel && sGame.kind[sGame.cur] == PL_COMP) return TRUE;
    for (i = 0; i < sStones; i++) if (stone[i].anim != A_NONE) return TRUE;
    for (i = 0; i < NUM_BITS; i++) if (bits[i].on || bits[i].shown) return TRUE;
    return FALSE;
}

