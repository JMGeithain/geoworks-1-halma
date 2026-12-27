/***********************************************************************
 *
 *  PROJEKT:   Halma 1.0 fuer GeoWorks 1.*
 *  DATEI:     hmneu.c  -  die Tafel "Neues Spiel"
 *
 *  Oben Brett, Zahl der Spieler und Staerke des Computers, darunter je
 *  Spieler eine Zeile mit dem Namen zum Eintippen und einem Knopf, der
 *  zwischen Mensch und Computer wechselt. Das Programm zeichnet die Tafel
 *  selbst und wertet Klicks und Tasten selbst aus. Geaendert wird sEdit;
 *  erst SetupDone uebernimmt es.
 *
 ***********************************************************************/

static Setup   sEdit;
static word    sFocus;                  /* Zeile fuer die Tasten: FO_... */
#define FO_BOARD    0
#define FO_NUM      1
#define FO_LEVEL    2
#define FO_SEAT     3                   /* + Spieler */
static Boolean sEditNew;                /* noch nichts getippt: das erste
                                         * Zeichen ersetzt den alten Namen */

/* Teile der Tafel; bis SU_CANCEL laesst sich alles anklicken */
#define SU_NAME     0                   /* + Spieler */
#define SU_KIND     6                   /* + Spieler: Mensch, Computer */
#define SU_BOARD    12                  /* + BOARD_... */
#define SU_NUM      14                  /* + Nummer in numTab */
#define SU_LEVEL    18                  /* + LV_... */
#define SU_START    21
#define SU_CANCEL   22
#define SU_LABEL    23                  /* + FO_...: Beschriftung links */
#define NUM_SU      26
#define SU_ALL      ((1L << NUM_SU) - 1)
#define SU_DIRTY(n) sSetupDirty |= 1L << (n)

static const byte numTab[4] = { 2, 3, 4, 6 };

/* Rechteck eines Teils */
static void
SetupBox(word n, Box *b)
{
    sword l, w, y, h = 18;              /* alles 1fach, links in der Tafel = 0 */

    if (n < SU_BOARD) {
        y = 100 + 20 * (sword) (n % MAX_SEATS);
        l = (n < SU_KIND) ? 32 : 180;
        w = (n < SU_KIND) ? 142 : 96;
    } else if (n < SU_NUM) {
        y = 31;
        l = 90 + 95 * (sword) (n - SU_BOARD);
        w = 91;
    } else if (n < SU_LEVEL) {
        y = 52;
        l = 90 + 47 * (sword) (n - SU_NUM);
        w = 45;
    } else if (n < SU_START) {
        y = 73;
        l = 90 + 63 * (sword) (n - SU_LEVEL);
        w = 60;
    } else if (n < SU_LABEL) {
        y = 227;
        l = (n == SU_START) ? 12 : 148;
        w = 128;
        h = 19;
    } else {
        y = 31 + 21 * (sword) (n - SU_LABEL);
        l = 12;
        w = 77;
    }
    b->l = pnl + Z(l);
    b->t = pnt + Z(y);
    b->r = b->l + Z(w);
    b->b = b->t + Z(h);
}

/* Laesst sich der Teil gerade benutzen? Sechs Spieler gibt es nur auf dem
 * Stern; ueberzaehlige Zeilen sind grau. */
static Boolean
SetupCan(word n)
{
    if (n < SU_BOARD) return n % MAX_SEATS < sEdit.num;
    return n != SU_NUM + 3 || sEdit.board == BOARD_STAR;
}

/* Den Teil n der Tafel zeichnen */
static void
PaintSetupPart(word n)
{
    static Box b;
    static const char *const label[3] = { StrBrett, StrSpieler, StrStaerke };
    static const char *const words[] = {        /* ab SU_BOARD */
        StrStern, StrQuadrat, "2", "3", "4", "6",
        StrLeicht, StrMittel, StrStark, StrStart, StrAbbruch
    };
    sword   x, y;
    Boolean can = SetupCan(n), on;

    SetupBox(n, &b);
    x = (b.l + b.r) / 2;
    y = (b.t + b.b - Z(15)) / 2;
    Font(12);
    if (n >= SU_LABEL) {                        /* rot: hier wirken Pfeile */
        Fill(CL_BAR, b.l, b.t, b.r, b.b);
        TLine(AT_LEFT, b.l, y, n - SU_LABEL == sFocus ? CL_ACCENT : CL_BLACK,
              label[n - SU_LABEL]);
        return;
    }
    if (n < SU_KIND) {                          /* Name, mit Schreibmarke */
        on = (n + FO_SEAT == sFocus);
        Bevel(b.l, b.t, b.r, b.b, FALSE, !can ? CL_BAR : on ? CL_EDIT : CL_WHITE);
        TextColor(can ? CL_BLACK : CL_BARD);
        TNew();
        TStr(sEdit.name[n]);
        TFit(b.r - b.l - Z(16));
        if (on) TStr("_");
        TDraw(AT_LEFT, b.l + Z(5), y);
        return;
    }
    if (n < SU_BOARD) {
        Bevel(b.l, b.t, b.r, b.b, can, CL_BAR);
        TLine(AT_MID, x, y, can ? CL_BLACK : CL_BARD,
              sEdit.kind[n - SU_KIND] == PL_HUMAN ? StrMensch : StrComputer);
        return;
    }
    /* Auswahl: das Gewaehlte ist eingedrueckt und farbig */
    on = (n < SU_NUM) ? sEdit.board == n - SU_BOARD :
         (n < SU_LEVEL) ? sEdit.num == numTab[n - SU_NUM] :
         (n < SU_START) ? sEdit.level == n - SU_LEVEL : FALSE;
    Bevel(b.l, b.t, b.r, b.b, !on, on ? CL_TITLE : CL_BAR);
    TLine(AT_MID, x, y, on ? CL_WHITE : !can ? CL_BARD : n == SU_START ? CL_ACCENT : CL_BLACK,
          words[n - SU_BOARD]);
}

/* Die ganze Tafel; ruft PaintPanel auf */
static void
PaintSetup(void)
{
    static Box b;
    word n;

    PanelFrame(StrNeu);
    for (n = 0; n < MAX_SEATS; n++) {
        SetupBox(n, &b);
        Font(12);
        TextColor(CL_BLACK);
        TNew();
        TNum(n + 1);
        TStr(".");
        TDraw(AT_RIGHT, b.l - Z(5), (b.t + b.b - Z(15)) / 2);
    }
    for (n = 0; n < NUM_SU; n++) PaintSetupPart(n);
}

/* Tafel zeigen, mit den letzten Mitspielern */
static void
AskNew(void)
{
    if (sPanel == PN_SETUP) return;
    if (HumanTurn()) {
        SetCursor(NO_NODE);
        Unselect();
    }
    sEdit = sSetup;
    sFocus = FO_SEAT;
    sEditNew = TRUE;
    SetPanel(PN_SETUP);
}

/***********************************************************************
 *              SetupDone
 ***********************************************************************
 * ZWECK:       "Los geht's!": Einstellungen uebernehmen und ein neues
 *              Spiel anfangen. Ein leerer Name wird zu "Spieler n".
 ***********************************************************************/
static void
SetupDone(void)
{
    word i;

    for (i = 0; i < MAX_SEATS; i++) {
        if (sEdit.name[i][0]) continue;
        strcpy(sEdit.name[i], StrSpieler1);
        sEdit.name[i][sizeof(StrSpieler1) - 2] = (char) ('1' + i);
    }
    sSetup = sEdit;
    NewGame();
    SaveAll();
}

static void
SetFocus(word f)
{
    static word i;

    for (i = 0; i < 2; i++) {           /* alte und neue Zeile */
        SU_DIRTY(sFocus < FO_SEAT ? SU_LABEL + sFocus : SU_NAME + sFocus - FO_SEAT);
        sFocus = f;
    }
    sEditNew = TRUE;
}

/* Teil n gewaehlt, mit der Maus oder mit den Pfeilen */
static void
SetupPick(word n)
{
    if (!SetupCan(n)) return;
    if (n < SU_KIND) SetFocus(FO_SEAT + n);
    else if (n < SU_BOARD) {
        SetFocus(FO_SEAT + n - SU_KIND);
        sEdit.kind[n - SU_KIND] ^= PL_HUMAN ^ PL_COMP;
        SU_DIRTY(n);
    } else if (n < SU_NUM) {
        SetFocus(FO_BOARD);
        sEdit.board = (byte) (n - SU_BOARD);
        if (sEdit.board == BOARD_QUAD && sEdit.num > 4) sEdit.num = 4;
        sSetupDirty = SU_ALL;
    } else if (n < SU_LEVEL) {
        SetFocus(FO_NUM);
        sEdit.num = numTab[n - SU_NUM];
        sSetupDirty = SU_ALL;
    } else if (n < SU_START) {
        SetFocus(FO_LEVEL);
        sEdit.level = (byte) (n - SU_LEVEL);
        sSetupDirty |= 7L << SU_LEVEL;
    } else if (n == SU_START) SetupDone();
    else ClosePanel();
}

static void
SetupClick(sword x, sword y)
{
    static Box b;
    word n;

    for (n = 0; n < SU_LABEL; n++) {
        SetupBox(n, &b);
        if (x >= b.l && x < b.r && y >= b.t && y < b.b) {
            SetupPick(n);
            return;
        }
    }
}

/* Pfeil links oder rechts: d = -1 oder 1 */
static void
SetupTurn(word d)
{
    word i;

    if (sFocus >= FO_SEAT) SetupPick(SU_KIND + sFocus - FO_SEAT);
    else if (sFocus == FO_BOARD) SetupPick(SU_BOARD + (sEdit.board ^ 1));
    else if (sFocus == FO_LEVEL) SetupPick(SU_LEVEL + (sEdit.level + 3 + d) % 3);
    else {
        for (i = 0; numTab[i] != sEdit.num; i++) ;
        do i = (i + d) & 3; while (!SetupCan(SU_NUM + i));
        SetupPick(SU_NUM + i);
    }
}

/* Taste, solange die Tafel steht. RUECKGABE: TRUE = verbraucht */
static Boolean
SetupKey(word key)
{
    word  rows = FO_SEAT + sEdit.num, n;
    char *s;

    switch (key) {
    case KEY_ENTER:     SetupDone(); return TRUE;
    case KEY_ESC:       ClosePanel(); return TRUE;
    case KEY_UP:        SetFocus((sFocus + rows - 1) % rows); return TRUE;
    case KEY_TAB:
    case KEY_DOWN:      SetFocus((sFocus + 1) % rows); return TRUE;
    case KEY_LEFT:      SetupTurn((word) -1); return TRUE;
    case KEY_RIGHT:     SetupTurn(1); return TRUE;
    }
    if (sFocus < FO_SEAT) return key >= ' ' && key <= 0xff;
    s = sEdit.name[sFocus - FO_SEAT];
    for (n = 0; s[n]; n++) ;
    if (key == KEY_BACK) {
        if (n) s[n - 1] = 0;
    } else {
        if (key < ' ' || key > 0xff || key == 0x7f) return FALSE;
        if (sEditNew) n = 0;
        if (n < NAME_LEN) {
            s[n] = (char) key;
            s[n + 1] = 0;
        }
    }
    sEditNew = FALSE;
    SU_DIRTY(SU_NAME + sFocus - FO_SEAT);
    return TRUE;
}
