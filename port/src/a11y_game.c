/*
 * Accessibility: what the screen reader says about the game's screens. Called once per blank from Port_VBlank
 * (plat_stub.c) on the game's thread; it reads the game's state and passes what changed to the speaker
 * (gs/a11y.c), which is off unless its library is there.
 *
 * It only reads: nothing here writes the game's memory or draws a random number, so the game runs the same with it
 * on or off and an online session stays in step. Its own variables are not game state (port/tools/make_state.py
 * lists the port files that are). Blanks being run again after a rollback say nothing.
 *
 * The game's structures are declared here only as far as they are read, at their offsets (the whole ones are in
 * include/; the port's files do not include the game's headers).
 */
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "plat_songs.h"
#include "plat_stages.h"

#if (defined(__x86_64__) || defined(__aarch64__)) && defined(__clang__)
#undef __ptr32 /* the Windows headers of mingw define these two away */
#undef __uptr
#define GAME_PTR *__ptr32 __uptr
#else
#define GAME_PTR *
#endif
/* The game's layouts. On Apple arm64 only where its pointers are 4 bytes (not in ptr32.py's libclang 18 parse there,
   which ignores __ptr32; the compile after it checks them); everywhere else always, so that a build whose game
   pointers are not 4 bytes stops here instead of reading the game's structures wrongly */
#if defined(__APPLE__) && defined(__aarch64__)
#define LAYOUT_ASSERT(c, m) _Static_assert(sizeof(void GAME_PTR) != 4 || (c), m)
#else
#define LAYOUT_ASSERT(c, m) _Static_assert(c, m)
#endif

#define A11Y_INTERRUPT 1 /* gs/a11y.c */
#define A11Y_TEXT 1024
extern int PortA11y_Begin(void);
extern const char *PortA11y_Tr(const char *label) __attribute__((format_arg(1))); /* checked like its label */
#define tr(label) PortA11y_Tr(label) /* gs/a11y.c: a label in the language of a11y_<code>.txt, when it has one */
extern const char *PortA11y_TrSense(const char *sense, const char *label) __attribute__((format_arg(2)));
#define trc(sense, label) PortA11y_TrSense(sense, label) /* a label some language says another way in this sense
                                                            (key "label|sense" of a11y_<code>.txt) */
extern void PortA11y_Say(const char *text, int flags);
extern void PortA11y_Note(const char *text);
extern int PortA11y_Utf8(char *out, int cap, const uint16_t *str);
extern int gPortResim; /* gs/state.c: blanks being run again */
extern int Port_Setting(const char *name, int def); /* plat_settings.c */
extern void Port_AudioRefresh(void);                /* gs/snd_adx.c: the streams take their volume again */

/* include/menu/menu_a.h: MenuProgress; the modes are in docs/systems/menu_overlay.md */
extern struct { int unk0[2]; int loadPack, loadRes, loadSprites; int flags; int mode; } GAME_PTR gProgress;
#define MODE_TITLE 1
#define MODE_MAIN_MENU 4
#define MODE_HIST_SEL 6 /* the story mode's saga select */
#define MODE_EPISODES 7 /* the saga's episode list */

/* The game's progress mode, for the port's own lines over the picture (gs/ui.cpp: the update's line shows over the
   main menu, 4, and the port's screens, 80, Tenkaichi Budokai Online); -1 before the menus exist. */
int Port_GameMode(void) {
    return gProgress != NULL ? gProgress->mode : -1;
}

/* include/menu/menu_a.h: Title (src/menu/menu_a_c.c) */
typedef struct {
    char unk0[0xA8];
    int flags;     /* 0xA8: TITLE_ */
    int cursor;    /* 0xAC: 0 "New Game", 1 "Continue" */
    int timer;     /* 0xB0 */
    int itemCount; /* 0xB4: 2 with a saved game */
    int state;     /* 0xB8: 0 intro, 1 "press start", 2 the two choices */
    int mcState;   /* 0xBC: not 0 while a memory card flow runs (its dialog speaks) */
} A11yTitle;
LAYOUT_ASSERT(offsetof(A11yTitle, mcState) == 0xBC, "Title");
extern A11yTitle GAME_PTR gTitle;
#define TITLE_CHOSEN 1
#define TITLE_LEAVING 2

/* include/sys/dialog.h: Dialog, the memory card window (src/sys/dialog.c) */
typedef struct {
    uint32_t GAME_PTR titleTbl; /* 0x00: the window's own text file (layout 1: the title and the body) */
    uint32_t GAME_PTR msgTbl;   /* 0x04: the caller's text file (layout 0) */
    char unk08[8];
    int windowFlags;            /* 0x10: flash[0].flags, bit 1: fully open, the choices can be used */
    char unk14[0x64 - 0x14];
    int flags;                  /* 0x64: DIALOG_FLAG_ */
    int cursor;                 /* 0x68: 0 "Yes", 1 "No" */
    int msgIdx;                 /* 0x6C */
    int defCursor;              /* 0x70 */
    int size;                   /* 0x74 */
    int layout;                 /* 0x78 */
    int titleIdx;               /* 0x7C */
    int unk80;
    int choices;                /* 0x84: not 0: "Yes" and "No" are shown */
} A11yDialog;
LAYOUT_ASSERT(offsetof(A11yDialog, choices) == 0x84, "Dialog");
extern A11yDialog GAME_PTR gDialog;
#define DIALOG_FLAG_OPEN 4

/* include/menu/menu_a.h: MainMenu (src/menu/menu_a.c). Its "subtitles" (0x0C) are the guides' mouth data, not
   text: the line about the item is in the message window (msg_window). */
typedef struct {
    char unk0[0x108];
    int flags;                   /* 0x108: MAINMENU_ */
    int cursor;                  /* 0x10C: row 0..3 */
    int timer;                   /* 0x110 */
    int unk114;
    int items[12];               /* 0x118: item ids in list order (MAINMENU_ITEM_MAX: Tenkaichi Budokai Online too) */
    int itemCount;               /* 0x148 */
    int top;                     /* 0x14C: list index of the plate above the first row (a ring) */
} A11yMainMenu;
LAYOUT_ASSERT(offsetof(A11yMainMenu, top) == 0x14C, "MainMenu");
extern A11yMainMenu GAME_PTR gMainMenu;
#define MAINMENU_CHOSEN 1
#define MAINMENU_LEAVING 2

/* include/battle/view_a.h: MsgWin (src/battle/view_a_b.c), the window that shows one line of text: the main
   menu's line about the item, the duel settings' help. */
typedef struct {
    void GAME_PTR text;      /* 0x00: NULL: drawn without text */
    char unk04[0x98 - 0x04];
    uint16_t GAME_PTR str;   /* 0x98: box (0x44) .draw.str (+0x54), the line shown (TextBox_AttachLine) */
} A11yMsgWin;
LAYOUT_ASSERT(offsetof(A11yMsgWin, str) == 0x98, "MsgWin");
extern A11yMsgWin GAME_PTR gMsgWin;

/* include/menu/menu_d.h: CharSel (src/menu/menu_c_e.c), the character, stage and music select. */
typedef struct {
    int col;          /* 0x00: cursor in the character grid (7 columns) */
    int row;          /* 0x04 */
    int form;         /* 0x08: chip of the form reel */
    int customCol;    /* 0x0C: cursor in the saved custom characters (7 x 2) */
    int customRow;    /* 0x10 */
    int customPlate;  /* 0x14: item set, 0 none */
    int colorPlate;   /* 0x18: costume */
    char unk1C[0x68 - 0x1C];
    int flags;        /* 0x68: CHARSEL_SIDE_ */
    int chara;        /* 0x6C: character under the cursor, line of the name files */
    int state;        /* 0x70: CHARSEL_ST_ */
    char unk74[0xF0 - 0x74];
} A11yCharSide;
LAYOUT_ASSERT(offsetof(A11yCharSide, chara) == 0x6C && offsetof(A11yCharSide, state) == 0x70, "CharSelSide");
LAYOUT_ASSERT(sizeof(A11yCharSide) == 0xF0, "CharSelSide");
#define CHARSEL_SIDE_CUSTOM 0x80
#define CHARSEL_ST_GRID 0
#define CHARSEL_ST_FORM 1
#define CHARSEL_ST_ITEMSET 2
#define CHARSEL_ST_ITEMS 3
#define CHARSEL_ST_ITEMINFO 4
#define CHARSEL_ST_COLOR 5
#define CHARSEL_ST_CUSTOM 6
#define CHARSEL_ST_DONE 7
#define CHARSEL_ST_STAGE 8
#define CHARSEL_ST_BGM 9

typedef struct {
    int col;          /* 0x00: cursor in the stage grid; CHARSEL_STAGE_BGM_COL is the music entry */
    int row;          /* 0x04 */
    char unk08[0x3C - 0x08];
    int stage;        /* 0x3C: stage id under the cursor (kept on the music entry) */
    int state;        /* 0x40: CHARSEL_ST_STAGE or CHARSEL_ST_BGM */
    char unk44[0x4C - 0x44];
    int bgm;          /* 0x4C: index in the music list */
    int bgmPlaying;   /* 0x50: index of the entry that plays */
} A11yCharStage;
LAYOUT_ASSERT(offsetof(A11yCharStage, state) == 0x40 && offsetof(A11yCharStage, bgmPlaying) == 0x50, "CharSelStage");
#define CHARSEL_STAGE_BGM_COL 6

typedef struct {
    int id;
    int formCount;    /* 0x04: forms on the reel, 0 = the cell is the one character */
    int form[7];
} A11yChrCell;
LAYOUT_ASSERT(sizeof(A11yChrCell) == 0x24, "MChrCell");
#define MCHR_COLS 7
#define MCHR_RANDOM 0xA1 /* to MCHR_EMPTY 0xA4: random, locked, custom characters, empty */

typedef struct {
    char unk0[0x28];
    uint32_t GAME_PTR nameText;     /* 0x28: section 43, line `chara`: the name */
    uint32_t GAME_PTR formText;     /* 0x2C: section 44, line `chara`: the form */
    char unk30[0x2FC - 0x30];
    int flags;                      /* 0x2FC: CHARSEL_ */
    char unk300[0x4F8 - 0x300];
    A11yCharSide GAME_PTR side[2];  /* 0x4F8 */
    char unk500[0x554 - 0x500];
    A11yCharStage GAME_PTR stage;   /* 0x554 */
    char unk558[0x560 - 0x558];
    A11yChrCell GAME_PTR cells[2];  /* 0x560: each side's grid */
    int cellCount[2];               /* 0x568 */
    char unk570[0x33D8 - 0x570];
    int customCount[2];             /* 0x33D8: saved custom characters */
    char unk33E0[0x37D0 - 0x33E0];
    int rows[2];                    /* 0x37D0: rows of each side's grid */
    int customRows[2];              /* 0x37D8: item sets offered */
    int colorCount[2];              /* 0x37E0: costumes */
    int stageRows;                  /* 0x37E8 */
    int players;                    /* 0x37EC: 1 = a pad a side; else pad 0 chooses side `turn` */
    char unk37F0[0x3800 - 0x37F0];
    int turn;                       /* 0x3800 */
    int unk3804;
    int GAME_PTR bgmIds;            /* 0x3808: the music list (values: kSongNames, then the markers below) */
    int stageCount;                 /* 0x380C */
    int bgmCount;                   /* 0x3810 */
} A11yCharSel;
LAYOUT_ASSERT(offsetof(A11yCharSel, flags) == 0x2FC && offsetof(A11yCharSel, side) == 0x4F8, "CharSel");
LAYOUT_ASSERT(offsetof(A11yCharSel, stage) == 0x554 && offsetof(A11yCharSel, cells) == 0x560, "CharSel");
LAYOUT_ASSERT(offsetof(A11yCharSel, customCount) == 0x33D8 && offsetof(A11yCharSel, rows) == 0x37D0, "CharSel");
LAYOUT_ASSERT(offsetof(A11yCharSel, players) == 0x37EC && offsetof(A11yCharSel, turn) == 0x3800, "CharSel");
LAYOUT_ASSERT(offsetof(A11yCharSel, bgmIds) == 0x3808 && offsetof(A11yCharSel, bgmCount) == 0x3810, "CharSel");
extern A11yCharSel GAME_PTR gCharSel;
#define CHARSEL_STARTED 2
#define CHARSEL_STAGE_PHASE 4
#define CHARSEL_LEAVING 8
#define CHARSEL_BGM_RANDOM 0x18
#define CHARSEL_STAGE_RANDOM 0x23

/* include/menu/menu_l.h LSelEntry = menu_j.h ESelEntry: the fighter being chosen in the one-fighter selects. */
typedef struct {
    int col;          /* 0x00: grid column */
    int row;          /* 0x04 */
    int form;         /* 0x08: index in the cell's forms */
    int recCol, recRow;
    int custom;       /* 0x14: item set, 0 none */
    int costume;      /* 0x18 */
    char unk1C[0x30 - 0x1C];
} A11ySelEntry;
LAYOUT_ASSERT(offsetof(A11ySelEntry, custom) == 0x14 && sizeof(A11ySelEntry) == 0x30, "LSelEntry");
/* SOLOSEL_STEP_ = ESEL_STEP_ */
#define PICK_STEP_CHARA 0
#define PICK_STEP_FORM 1
#define PICK_STEP_CUSTOM 2
#define PICK_STEP_PANEL 3
#define PICK_STEP_HELP 4
#define PICK_STEP_COLOR 5

/* include/menu/menu_l.h: SoloSel (src/menu/menu_l_b.c), one fighter for modes 15, 18, 21, 25 and 29. */
typedef struct {
    char unk0[0x14];
    uint32_t GAME_PTR nameText;    /* 0x14: section 28 */
    uint32_t GAME_PTR formText;    /* 0x18: section 29 */
    char unk1C[0x18C - 0x1C];
    int flags;                     /* 0x18C: SOLOSEL_ */
    char unk190[0x1A4 - 0x190];
    A11ySelEntry entry;            /* 0x1A4: state.entry */
    char unk1D4[0x210 - 0x1D4];
    int image;                     /* 0x210: state.image, the character whose name is shown */
    int step;                      /* 0x214: state.step */
    char unk218[0x220 - 0x218];
    int gridCount;                 /* 0x220 */
    A11yChrCell GAME_PTR grid;     /* 0x224 */
    char unk228[0x1960 - 0x228];
    int rows;                      /* 0x1960 */
    int customCount;               /* 0x1964 */
    int colorCount;                /* 0x1968 */
} A11ySoloSel;
LAYOUT_ASSERT(offsetof(A11ySoloSel, flags) == 0x18C && offsetof(A11ySoloSel, entry) == 0x1A4, "SoloSel");
LAYOUT_ASSERT(offsetof(A11ySoloSel, step) == 0x214 && offsetof(A11ySoloSel, grid) == 0x224, "SoloSel");
LAYOUT_ASSERT(offsetof(A11ySoloSel, colorCount) == 0x1968, "SoloSel");
extern A11ySoloSel GAME_PTR gSoloSel; /* NULL outside the screen */
#define SOLOSEL_STARTED 2
#define SOLOSEL_LEAVING 0x10

/* include/menu/menu_j.h: ESel (src/menu/menu_i_d.c), the tournament's entrants (mode 34). */
typedef struct {
    char unk0[0x14];
    uint32_t GAME_PTR nameText;    /* 0x14: section 30 */
    uint32_t GAME_PTR formText;    /* 0x18: section 31 */
    char unk1C[0x1D8 - 0x1C];
    int flags;                     /* 0x1D8: ESEL_ */
    char unk1DC[0x1F8 - 0x1DC];
    A11ySelEntry entry[8];         /* 0x1F8: state.entry, one per entrant */
    char unk378[0x3B4 - 0x378];
    int image;                     /* 0x3B4: state.image */
    int cur;                       /* 0x3B8: state.cur, the entrant being chosen */
    int step;                      /* 0x3BC: state.step */
    char unk3C0[0x3C8 - 0x3C0];
    int gridCount;                 /* 0x3C8 */
    A11yChrCell GAME_PTR grid;     /* 0x3CC */
    char unk3D0[0x1B08 - 0x3D0];
    int rows;                      /* 0x1B08 */
    int customCount;               /* 0x1B0C */
    int colorCount;                /* 0x1B10 */
} A11yEntrySel;
LAYOUT_ASSERT(offsetof(A11yEntrySel, flags) == 0x1D8 && offsetof(A11yEntrySel, entry) == 0x1F8, "ESel");
LAYOUT_ASSERT(offsetof(A11yEntrySel, image) == 0x3B4 && offsetof(A11yEntrySel, step) == 0x3BC, "ESel");
LAYOUT_ASSERT(offsetof(A11yEntrySel, grid) == 0x3CC && offsetof(A11yEntrySel, colorCount) == 0x1B10, "ESel");
extern A11yEntrySel GAME_PTR gEntrySel; /* NULL outside the screen */
#define ESEL_LEAVING 2
#define ESEL_STARTED 4
#define ESEL_ENTRIES 8
#define TOUR_ENTRY_NUM (0x8C / 4) /* gProgress, in ints: entrants the player chooses (menu_j.h TourSession) */

/* include/menu/menu_g.h: DuelMenu (src/menu/menu_g_c.c). The line about the item is in the message window. */
typedef struct {
    char unk0[0x10C];
    int flags;      /* 0x10C: DUELMENU_ */
    int sel[5];     /* 0x110: the cursor of each level */
    int timer;      /* 0x124 */
    int level;      /* 0x128: DUEL_LEVEL_ */
    char unk12C[0x138 - 0x12C];
    int column;     /* 0x138: which of the two values of setting 3 the cursor is on */
    int value[2];   /* 0x13C */
    int valueCount; /* 0x144 */
    int startState; /* 0x148: not 0 once a battle type is chosen */
    char unk14C[0x184 - 0x14C];
    int resetState; /* 0x184: not 0 while the "restore the default settings?" question runs (a Dialog) */
} A11yDuelMenu;
LAYOUT_ASSERT(offsetof(A11yDuelMenu, level) == 0x128 && offsetof(A11yDuelMenu, valueCount) == 0x144, "DuelMenu");
LAYOUT_ASSERT(offsetof(A11yDuelMenu, resetState) == 0x184, "DuelMenu");
extern A11yDuelMenu GAME_PTR gDuelMenu;
#define DUELMENU_CHOSEN 1
#define DUELMENU_LEAVING 2
#define DUELMENU_STARTED 4
#define DUEL_LEVEL_TOP 0
#define DUEL_LEVEL_TYPE 1
#define DUEL_LEVEL_DP 2
#define DUEL_LEVEL_SETTING 3
#define DUEL_LEVEL_VALUE 4
#define DUEL_SETTINGS 6 /* five settings and "restore the defaults" */

/* include/sys/save.h: SaveData. rule[] holds the duel settings: time, CPU level, referee, CPU transformation for
   each side (two words) and stage destruction; each is the row of its value list. */
typedef struct {
    unsigned char cleared;        /* 0x0 */
    unsigned char rank;           /* 0x1 */
    unsigned char time[3];        /* 0x2: the best time, hours, minutes, seconds */
    char unk5[3];
    int best;                     /* 0x8: the best score / 100 */
} A11yMissionRecord;               /* include/menu/menu_p.h: PSaveMission */

typedef struct {
    int defeated;                    /* opponents beaten */
    int score;                       /* shown * 100 */
    unsigned char rank, hours, minutes, seconds;
} A11ySurvRecord;                    /* include/menu/menu_s.h: SSaveSurv */

typedef struct {
    int flags;  /* 0x0: MSLOT_ (include/menu/menu_c.h) */
    int val[3]; /* 0x4: bit n is the sub menu's item n: [0] listed, [1] cleared, [2] new */
} A11ySaveSlot;                    /* include/sys/save.h: SaveSlot */

typedef struct {
    int chara;
    int score;                       /* shown * 100 */
    unsigned char cleared;           /* the ladder was finished */
    unsigned char unk9[3];
} A11ySimRank;                       /* include/menu/menu_r.h: SimRankRec */

typedef struct {
    char unk0[0xC];
    int histLevel;                /* 0x00C: the level chosen in the history menu, 0..2 */
    A11ySaveSlot slot[9];         /* 0x010: one per history sub menu */
    char unkA0[0x210 - 0xA0];
    A11ySimRank simRank[10];      /* 0x210: the Sim Dragon ranking */
    char unk288[0x28C - 0x288];
    A11yMissionRecord mission[100]; /* 0x28C: Mission 100 */
    A11ySurvRecord surv[5];       /* 0x73C: the best result of each survival course */
    char unk778[0xA08 - 0x778];
    int tourOpen;                /* 0xA08: bit n: tournament n is the open one (TOUR_SAVE_INVITE_MASK, menu_j.h) */
    int tourHour;                 /* 0xA0C: the World Tour's clock, 0..23 */
    int tourLevel;                /* 0xA10: the open tournament's level, 0..2 */
    char unkA14[0xC10 - 0xA14];
    uint32_t charaBits[6];        /* 0xC10: 3 u64, bit id: character unlocked */
    uint32_t stageBits[2];        /* 0xC28: u64, bit id: stage unlocked */
    char unkC30[4];
    int rule[6];                  /* 0xC34 */
    char unkC4C[0xE0C - 0xC4C];
    int trainClear[3];            /* 0xE0C: bit n: lesson n of the training class cleared (menu_i.h MSaveTrain) */
    char unkE18[0x1608 - 0xE18];
    int optFlags;                 /* 0x1608: bit 0 the voices in English (include/sys/save.h, SAVE_FLAG_VOICE) */
    char unk160C[0x169C - 0x160C];
    int screenX, screenY;         /* 0x169C: the screen's position, -16..16 */
    int soundMode;                /* 0x16A4: 0 stereo, 1 mono */
    int bgmVolume;                /* 0x16A8: 0..9 */
    int seVolume;                 /* 0x16AC: 0..9; the effects and the voices (sys/adx.c channels 2-5) */
    char unk16B0[0x2EC8 - 0x16B0];
    unsigned char item[350];      /* 0x2EC8: SAVE_ITEM_ bits per item, 0-based */
    char unk3026[0x3028 - 0x3026];
    int money;                    /* 0x3028 */
} A11ySave;
LAYOUT_ASSERT(sizeof(A11yMissionRecord) == 0xC && sizeof(A11ySaveSlot) == 0x10 && offsetof(A11ySave, slot) == 0x10 &&
                   offsetof(A11ySave, mission) == 0x28C && sizeof(A11ySurvRecord) == 0xC &&
                   offsetof(A11ySave, surv) == 0x73C && sizeof(A11ySimRank) == 0xC && offsetof(A11ySave, simRank) == 0x210 &&
                   offsetof(A11ySave, tourLevel) == 0xA10 && offsetof(A11ySave, rule) == 0xC34 &&
                   offsetof(A11ySave, charaBits) == 0xC10 && offsetof(A11ySave, stageBits) == 0xC28 &&
                   offsetof(A11ySave, trainClear) == 0xE0C && offsetof(A11ySave, optFlags) == 0x1608 &&
                   offsetof(A11ySave, screenX) == 0x169C && offsetof(A11ySave, bgmVolume) == 0x16A8 &&
                   offsetof(A11ySave, seVolume) == 0x16AC && offsetof(A11ySave, item) == 0x2EC8 &&
                   offsetof(A11ySave, money) == 0x3028, "SaveData");
#define SAVE_ITEM_OWNED 1
#define SAVE_ITEMS 350
extern A11ySave GAME_PTR gSaveData;

/* Labels the game draws as pictures (the plates of pzs3us1/00449.bin and the title's). All the labels of this file
   are in English and said through tr(): the other languages are in a11y_<code>.txt (gs/a11y.c; Spanish in
   port/lang/a11y_es.txt, which has every label here and must get the new ones). */
static const char *const kMainMenuItems[11] = { /* by item id: src/menu/menu_a.c, MainMenu_Init */
    "Dragon History", "Ultimate Battle", "Dragon World Tour", "Duel", "Dragon Net Battle", "Evolution Z",
    "Ultimate Training", "Data Center", "Character Reference", "Options", "Shenron",
};
static const char *const kTitleItems[2] = {"New Game", "Continue"};
static const char *const kYesNo[2] = {"Yes", "No"};
/* By stage id; the English as in gs/namefont.c (kStageNames, what the name pictures say). */
static const char *const kStageNames[CHARSEL_STAGE_RANDOM + 1] = {
    "Wasteland - Noon", "Rocky Area - Noon", "Planet Namek", "Dying Namek", "World Tournament Stage - Noon",
    "Kami's Lookout", "Cell Games Arena - Evening", "Supreme Kai's World", "Hyperbolic Time Chamber",
    "City Ruins - Noon", "Mountain Road - Noon", "Islands", "Kame House", "Planet - Night", "Glacier",
    "Ruined Earth", "Outer Space", "Penguin Village", "Hell", "Desert - Noon", "King's Castle", "Muscle Tower",
    "Mount Paozu", "Wasteland - Evening", "Wasteland - Night", "Rocky Area - Evening", "Rocky Area - Night",
    "World Tournament Stage - Evening", "Cell Game - Noon", "City Ruins - Evening", "City Ruins - Night",
    "Desert - Evening", "Desert - Night", "Mountain Road - Evening", "Planet - Evening", "Random",
};
/* By music-list value 0x00..0x13 (gs/namefont.c, kSongNames); titles, the same in both languages. */
static const char *const kSongNames[20] = {
    "The Meteor", "Vital Burner", "Innocent World", "After The Fire", "Sweet Vibration", "Survive", "Heat Capacity",
    "Overture", "Shine", "Power Scale", "Edge of Spirit", "Caution !", "Menace", "Hot Soul", "High and Scream",
    "Shootout In Meteor", "Dynamite Battle", "Burnin' Up", "Wild Rush", "Evolution",
};
/* The grid's marker cells, when the name file has no line for them. */
static const char *const kCellMarks[4] = {
    "Random", "Locked", "Custom characters", "Empty",
};
/* The duel menu (src/menu/menu_g_c.c, DuelMenu_ClipGoto): its plates by level and row, then the settings' values
   by row of their lists (DuelMenu_SetupValue). */
static const char *const kDuelTop[4] = {
    "1P vs CPU", "1P vs 2P", "CPU vs CPU", "Battle Settings",
};
static const char *const kDuelType[3] = {
    "Single Battle", "Team Battle", "DP Battle",
};
static const char *const kDuelDp[3] = {"10 DP", "15 DP", "20 DP"};
static const char *const kDuelSettings[DUEL_SETTINGS] = {
    "Duel Time", "CPU Level", "Referee", "Transformation", "Stage Destruction", "Restore Defaults",
};
static const char *const kDuelTime[5] = {
    "60", "90", "180", "240", "Infinite",
};
static const char *const kDuelCpu[5] = {
    "Very Weak", "Weak", "Normal", "Strong", "Very Strong",
};
static const char *const kDuelReferee[7] = {
    "Ox-King", "Videl", "Supreme Kai", "Shenron", "Announcer 1", "Announcer 2", "Announcer 3",
};

static int sAfterHeading; /* a screen's name or a window's text was just said */

/* A screen's name or a window's text: it cuts what was being said. */
static void heading(const char *text) {
    PortA11y_Say(text, A11Y_INTERRUPT);
    sAfterHeading = 1;
}

/* The flags for an item: the first one after a heading is queued behind it, the next ones cut the last item. */
static int follow(void) {
    int flags = sAfterHeading ? 0 : A11Y_INTERRUPT;

    sAfterHeading = 0;
    return flags;
}

/* Appends ", 2 of 5" when there is more than one. */
static void add_position(char *text, int cap, int index, int count) {
    size_t len = strlen(text);

    if (count > 1 && index >= 0 && index < count) {
        snprintf(text + len, cap - len, tr(", %d of %d"), index + 1, count);
    }
}

/* "label, 2 of 5". */
static void say_item(const char *label, int index, int count, int flags) {
    char text[256];

    snprintf(text, sizeof(text), "%s", label);
    add_position(text, sizeof(text), index, count);
    PortA11y_Say(text, flags);
}

/* Line `n` of one of the game's text files, as UTF-8 into out: the file is a table of byte offsets (entry n + 1;
   entry 0 is the number of lines) to UTF-16 strings that begin with U+FEFF (src/sys/dialog.c DIALOG_TEXT,
   src/battle/view_b.c TextBox_AttachLine). The strings come after the table, so the table ends where the first
   one starts: an entry from there on is not read. Empty when it does not look like such a line. Returns the
   length. */
extern const uint16_t *UiText_TranslateLine(const uint32_t *table, int line, const uint16_t *original); /* gs/ui_text_translate.c */
extern const uint16_t *UiText_TranslateString(const uint16_t *original);

static int text_line(char *out, int cap, uint32_t GAME_PTR file, int n) {
    uint32_t ofs;
    uint16_t GAME_PTR str;
    const uint16_t *shown;

    out[0] = '\0';
    if (file == NULL || n < 0 || n >= 0x1000 || (uint32_t)n + 1 >= file[1] >> 2) {
        return 0;
    }
    ofs = file[n + 1] >> 2 << 2;
    if (ofs == 0 || ofs >= 0x200000) {
        return 0;
    }
    str = (uint16_t GAME_PTR)((uint8_t GAME_PTR)file + ofs);
    if (str[0] != 0xFEFF) {
        return 0;
    }
    /* the line as the game draws it: in the language of the player's translation catalog (gs/ui_text_translate.c), when
       it has the line; src/sys/dialog.c and src/battle/view_b.c ask the same way */
    shown = UiText_TranslateLine((const uint32_t *)file, n, (const uint16_t *)str);
    return PortA11y_Utf8(out, cap, shown != NULL ? shown : (const uint16_t *)str);
}

/* The memory card window: its text when it opens or changes, then the choice under the cursor. */
static void dialog(void) {
    static char said[A11Y_TEXT], seen[A11Y_TEXT];
    static int cursor = -1;
    char text[A11Y_TEXT], body[A11Y_TEXT];
    A11yDialog GAME_PTR d = gDialog;

    if (d == NULL || !(d->flags & DIALOG_FLAG_OPEN)) {
        said[0] = seen[0] = '\0';
        cursor = -1;
        return;
    }
    if (d->layout == 0) {
        text_line(text, sizeof(text), d->msgTbl, d->msgIdx);
    } else {
        text_line(text, sizeof(text), d->titleTbl, d->titleIdx);
        if (text_line(body, sizeof(body), d->titleTbl, d->msgIdx) > 0 && strcmp(body, text) != 0) {
            snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s%s", text[0] != '\0' ? ". " : "", body);
        }
    }
    if (strcmp(text, seen) != 0) { /* a window being set up can show a line for one blank: wait a blank */
        memcpy(seen, text, sizeof(seen));
        return;
    }
    if (text[0] != '\0' && strcmp(text, said) != 0) {
        memcpy(said, text, sizeof(said));
        heading(text);
        cursor = -1;
    }
    if (d->choices != 0 && (d->windowFlags & 2) && d->cursor != cursor && (d->cursor & ~1) == 0) {
        say_item(tr(kYesNo[d->cursor]), d->cursor, 2, follow());
        cursor = d->cursor;
    }
}

/* The boot screens, which are pictures: the six logos and the copyright page that comes before the title (the game
   keeps which one in gPortBootScreen: src/menu/menu_i_c.c). Said once each, in order: the logo's name, and the
   copyright page's text (in English on every disc: it is a picture; said in the reader's language). */
extern int gPortBootScreen;
static const char *const kBootLogos[6] = {
    "Atari", "Funimation Entertainment", "Okratron 5000", "Bandai Namco Games", "Spike", "CRIWARE",
};
/* (the page's capitals written as words are said, so: "Funimation", not "FUNimation", which is spelled) */
static const char kCopyright[] =
    "\xC2\xA9 2007 Atari, Inc. All rights reserved. \xC2\xA9 2007 Bird Studio/Shueisha, Toei Animation. Licensed by "
    "Funimation Productions, Ltd. All Rights Reserved. Dragon Ball, Dragon Ball Z, Dragon Ball GT, and all logos, "
    "character names and distinctive likenesses thereof are trademarks of Toei Animation. Developed by Namco Bandai "
    "Games Inc. Game: \xC2\xA9 2007 Namco Bandai Games Inc. Marketed and distributed by Atari, Inc., New York, NY. Atari "
    "and the Atari logo are trademarks owned by Atari Interactive, Inc. All other trademarks are the property of their "
    "respective owners. \"PlayStation\" and the \"PS\" Family logo are registered trademarks of Sony Computer "
    "Entertainment Inc. The ESRB rating icons are registered trademarks of the Entertainment Software Association.";
static void say_long(const char *text, int flags);
static void boot_screens(void) {
    static int last;
    char text[2 * sizeof(kCopyright) + 128];
    int now = gPortBootScreen;

    if (now == last) {
        return;
    }
    last = now;
    if (now >= 1 && now <= 6) {
        PortA11y_Say(kBootLogos[now - 1], A11Y_INTERRUPT);
    } else if (now == 10) {
        snprintf(text, sizeof(text), "%s", tr(kCopyright)); /* (the page's text only: it says what it is) */
        say_long(text, A11Y_INTERRUPT);
    }
}

/* The title: "press start", then "New Game" / "Continue". */
static void title(void) {
    static int state = -1, cursor = -1;
    A11yTitle GAME_PTR t = gTitle;

    if (gProgress->mode != MODE_TITLE || t == NULL) {
        state = cursor = -1;
        return;
    }
    if (t->mcState != 0 || (t->flags & (TITLE_CHOSEN | TITLE_LEAVING))) {
        cursor = -1; /* (said again when the card's window closes without leaving) */
        return;
    }
    if (t->state == 1 && state != 1) {
        heading(tr("Press START button"));
    }
    if (t->state == 2 && t->cursor != cursor && t->cursor >= 0 && t->cursor < 2 && t->itemCount >= 1) {
        say_item(tr(kTitleItems[t->cursor]), t->cursor, t->itemCount, follow());
        cursor = t->cursor;
    }
    state = t->state;
}

/* The main menu: its name when it opens, then the item under the cursor (the guide's line about it is in the
   message window). */
static void main_menu(void) {
    static int open, item = -1;
    A11yMainMenu GAME_PTR m = gMainMenu;
    int index, cur;

    if (gProgress->mode != MODE_MAIN_MENU || m == NULL) {
        open = 0;
        item = -1;
        return;
    }
    if (m->itemCount < 1 || m->itemCount > 12 || m->top < 0 || m->cursor < 0 ||
        (m->flags & (MAINMENU_CHOSEN | MAINMENU_LEAVING))) {
        return;
    }
    index = (m->top + m->cursor + 1) % m->itemCount;
    cur = m->items[index];
    if (cur < 0 || cur > 11) {
        return;
    }
    if (!open) {
        heading(tr("Main Menu"));
        open = 1;
    }
    if (cur != item) {
        say_item(cur == 11 ? "Tenkaichi Budokai Online" : trc("main menu", kMainMenuItems[cur]), index, m->itemCount, follow());
        item = cur;
    }
}

/* include/menu/menu_p.h: UbMenu (src/menu/menu_p_c.c), the menu of mode 13. Its four plates lead to modes 20, 14,
   17 and 24 (Ub_Main, src/menu/menu_o_c.c); the third stays shut, and the cursor skips it, until 30 missions are
   cleared (gUbMenuPlate3Open, UbMenu_Input). The guides say each plate's name; the plates are pictures. */
typedef struct {
    char unk0[0x84];
    int flags; /* 0x84: UBMENU_ */
    int cur;   /* 0x88: plate, 0..3 */
} A11yUbMenu;
LAYOUT_ASSERT(offsetof(A11yUbMenu, cur) == 0x88, "UbMenu");
extern A11yUbMenu GAME_PTR gUbMenu;
extern int gUbMenuPlate3Open; /* src/menu/menu_p_c.c: the third plate is open */
#define UBMENU_CHOSEN 1
#define UBMENU_LEAVING 2
#define UBMENU_PLATES 4
#define UBMENU_SHUT_PLATE 2

/* As the mod's plates say them; its shut third plate shows "???", and its open name is not seen yet. */
static const char *const kUbMenuItems[UBMENU_PLATES] = {
    "Sim Dragon", "Mission 100", "Survival", "Disc Fusion",
};

static void ub_menu(void) {
    static int item = -1;
    A11yUbMenu GAME_PTR m = gUbMenu;
    int count = UBMENU_PLATES, index;

    if (m == NULL) {
        item = -1;
        return;
    }
    if (m->cur < 0 || m->cur >= UBMENU_PLATES || (m->flags & (UBMENU_CHOSEN | UBMENU_LEAVING))) {
        return;
    }
    index = m->cur;
    if (gUbMenuPlate3Open == 0) {
        count--;
        index -= index > UBMENU_SHUT_PLATE;
    }
    if (m->cur != item) {
        say_item(tr(kUbMenuItems[m->cur]), index, count, follow());
        item = m->cur;
    }
}

/* include/menu/menu_o.h: DiscFusion (src/menu/menu_o_b.c), the Disc Fusion screen of mode 24: two plates, one per
   earlier game's disc, with text line 0x15A + disc (0x15C + disc once that disc was read: DiscFusion_Init) of the
   screen's own text. Its disc swap asks through the Dialog, read by dialog(). */
typedef struct {
    char unk0[8];
    uint32_t GAME_PTR msgText; /* 0x008: section 10, the guide's lines (the message window; line = voiceLine) */
    char unkC[4];
    uint32_t GAME_PTR text; /* 0x010: section 12 */
    char unk14[0x1E0 - 0x14];
    int flags;              /* 0x1E0: UBRES_ */
    int cursor;             /* 0x1E4: cursor[0], the plate */
    char unk1E8[0x204 - 0x1E8];
    int dlgStep;            /* 0x204: 0 no disc swap running */
    int voiceLine;          /* 0x208: the guide's line, voiced with its subtitle */
    char unk20C[0x25C - 0x20C];
    int have[2];            /* 0x25C: that disc was read */
} A11yDiscFusion;
LAYOUT_ASSERT(offsetof(A11yDiscFusion, msgText) == 0x8 && offsetof(A11yDiscFusion, text) == 0x10 &&
                   offsetof(A11yDiscFusion, cursor) == 0x1E4 && offsetof(A11yDiscFusion, dlgStep) == 0x204 &&
                   offsetof(A11yDiscFusion, voiceLine) == 0x208 && offsetof(A11yDiscFusion, have) == 0x25C, "DiscFusion");
static int sSubtitles; /* (below: a11y_subtitles) */
static int sMenuGuides; /* (below: a11y_menu_guides) */
static int sDiscMsg; /* the guide's line was said by disc_fusion (msg_window leaves it then) */
static int sSimMsg; /* the message window's line is the Sim Dragon board's own (said by sim_day: msg_window leaves it) */
static int dc_pass_window_shut(void); /* the password screen's message window is closed (dc_pass) */
extern A11yDiscFusion GAME_PTR gDiscFusion;
#define DISCFUSION_DONE 1    /* UBRES_DONE */
#define DISCFUSION_LEAVING 2 /* UBRES_LEAVING */
#define DISCFUSION_STARTED 4 /* UBRES_STARTED */
#define DISCFUSION_DISCS 2
#define DISCFUSION_LINE 0x15A
#define DISCFUSION_READ_LINE 0x15C

static void disc_fusion(void) {
    static int item = -1, voice = -1;
    A11yDiscFusion GAME_PTR d = gDiscFusion;
    char line[512];
    int cur;

    if (d == NULL) {
        item = voice = -1;
        sDiscMsg = 0;
        return;
    }
    /* the guide's line (its subtitle): said when the line changes, straight from the screen's text */
    if ((d->flags & DISCFUSION_STARTED) && !(d->flags & DISCFUSION_LEAVING) && sSubtitles && sMenuGuides && d->voiceLine != voice &&
        d->voiceLine >= 0 && d->voiceLine < 0x100) {
        voice = d->voiceLine;
        sDiscMsg = text_line(line, sizeof(line), d->msgText, voice) > 0;
        if (sDiscMsg) {
            PortA11y_Say(line, 0);
        }
    }
    cur = d->cursor;
    if (!(d->flags & DISCFUSION_STARTED) || (d->flags & (DISCFUSION_DONE | DISCFUSION_LEAVING)) || d->dlgStep != 0 ||
        cur < 0 || cur >= DISCFUSION_DISCS || cur == item) {
        return;
    }
    if (text_line(line, sizeof(line), d->text, (d->have[cur] ? DISCFUSION_READ_LINE : DISCFUSION_LINE) + cur) > 0) {
        say_item(line, cur, DISCFUSION_DISCS, follow());
    }
    item = cur;
}

/* include/menu/menu_o.h: MisSel (src/menu/menu_o_d.c), the Mission 100 select of mode 14: pages of five missions
   (left and right turn the page). Confirm opens the mission's window, which shows its team kind, its rule and the
   opponents' faces; confirm again starts it. The names, the kinds and the rules are text lines 0xD8 + mission,
   0x148 + kind and 0x156 + rule of the screen's own text (MisSel_Draw). */
typedef struct {
    char unk0[0x8];
    int timeLimit; /* 0x08 */
    int stage;     /* 0x0C: RULE_RANDOM drawn */
    char unk10[0x18 - 0x10];
    int kind;   /* 0x18 */
    int rule;   /* 0x1C: 0 none */
    int opp[5]; /* 0x20: indices into the opponents */
} A11yMisDef;
LAYOUT_ASSERT(sizeof(A11yMisDef) == 0x34, "MisSelDef");

typedef struct {
    int chara; /* 0x00: MISSEL_NONE ends the team */
    char unk4[0x2C - 4];
} A11yMisOpp;
LAYOUT_ASSERT(sizeof(A11yMisOpp) == 0x2C, "MisSelOpp");

typedef struct {
    char unk0[0xC];
    uint32_t GAME_PTR text;       /* 0x0C: section 18 */
    char unk10[0x3E8 - 0x10];
    A11yMisDef GAME_PTR missions; /* 0x3E8: section 10 */
    A11yMisOpp GAME_PTR opps;     /* 0x3EC: section 11 */
    char unk3F0[0x4BC - 0x3F0];
    int flags;                    /* 0x4BC: MISSEL_ */
    int row;                      /* 0x4C0: cursor[0], the plate on the page */
    char unk4C4[0x4DC - 0x4C4];
    int level;                    /* 0x4DC: 0 choosing, 1 the mission's window is open */
    char unk4E0[0x4FC - 0x4E0];
    int pageCount;                /* 0x4FC */
    int page;                     /* 0x500 */
    int mission;                  /* 0x504: page * 5 + row, set when the window opens */
} A11yMisSel;
LAYOUT_ASSERT(offsetof(A11yMisSel, flags) == 0x4BC && offsetof(A11yMisSel, level) == 0x4DC &&
                   offsetof(A11yMisSel, mission) == 0x504, "MisSel");
extern A11yMisSel GAME_PTR gMisSel;
#define MISSEL_CHOSEN 1
#define MISSEL_LEAVING 2
#define MISSEL_STARTED 4
#define MISSEL_ROWS 5
#define MISSEL_NONE 0x3E7
#define MISSEL_NAME_LINE 0xD8
#define MISSEL_KIND_LINE 0x148
#define MISSEL_RULE_LINE 0x156
#define MISSION_COUNT 100
#define MISSEL_OPPS_MAX 1024 /* the game does not check a mission's opponent indices and the section's size is not
                                kept; one beyond this (the disc has 5 a mission at most) is not followed */

static const char *stage_name(int id);
static void cached_name(char *out, int cap, int chara);
static void say_long(const char *text, int flags);
static int say_password(void);
#define RULE_RANDOM 0x3E6 /* MISSEL_RANDOM, SURV_RANDOM: drawn when the battle is set up */
#define RULE_NONE 0x3E7

/* A battle rule's stage and time limit (include/battle/battle.h: 0 none, 1..5 = 60, 90, 180, 240, 45 seconds), as
   ". Stage: X. Time limit: Y" into out at n; returns the new length. */
static size_t rule_text(char *out, size_t cap, size_t n, int stage, int timeLimit) {
    static const char *const kLimit[6] = {NULL, "60 seconds", "90 seconds", "180 seconds", "240 seconds", "45 seconds"};

    if (n < cap) {
        n += (size_t)snprintf(out + n, cap - n, tr(". Stage: %s"), stage == RULE_RANDOM ? tr("Random") : stage_name(stage));
    }
    if (n < cap) {
        if (timeLimit >= 1 && timeLimit <= 5) {
            n += (size_t)snprintf(out + n, cap - n, tr(". Time limit: %s"), tr(kLimit[timeLimit]));
        } else {
            n += (size_t)snprintf(out + n, cap - n, "%s", tr(". No time limit"));
        }
    }
    return n;
}

static int ends_sentence(const char *line);
static void mission_select(void) {
    static int level = -1, mission = -1, page = -1;
    A11yMisSel GAME_PTR m = gMisSel;
    A11yMisDef GAME_PTR def;
    char text[A11Y_TEXT], line[256];
    A11yMissionRecord GAME_PTR rec;
    int cur, n, i, opps = 0;

    if (m == NULL) {
        level = mission = page = -1;
        return;
    }
    if (!(m->flags & MISSEL_STARTED) || (m->flags & (MISSEL_CHOSEN | MISSEL_LEAVING)) || m->row < 0 ||
        m->row >= MISSEL_ROWS || m->page < 0 || m->page >= m->pageCount) {
        return;
    }
    cur = m->level == 0 ? m->page * MISSEL_ROWS + m->row : m->mission;
    if ((m->level != 0 && m->level != 1) || cur < 0 || cur >= MISSION_COUNT || (m->level == level && cur == mission)) {
        return;
    }
    n = 0;
    if (m->level == 0) {
        if (m->page != page && m->pageCount > 1) {
            n = snprintf(text, sizeof(text), tr("Page %d of %d: "), m->page + 1, m->pageCount);
        }
        n += snprintf(text + n, sizeof(text) - n, tr("Mission %d"), cur + 1);
        if (text_line(line, sizeof(line), m->text, MISSEL_NAME_LINE + cur) > 0) {
            n += snprintf(text + n, sizeof(text) - n, ", %s", line);
        }
        rec = gSaveData != NULL ? &gSaveData->mission[cur] : NULL;
        if (rec != NULL && rec->cleared) {
            n += snprintf(text + n, sizeof(text) - n, "%s", tr(", cleared"));
            if (rec->best > 0 && n < (int)sizeof(text)) {
                snprintf(text + n, sizeof(text) - n, tr(". Best time %d:%02d:%02d, score %d"), rec->time[0], rec->time[1],
                         rec->time[2], rec->best * 100);
            }
        }
    } else {
        if (m->missions == NULL || m->opps == NULL) {
            return;
        }
        def = &m->missions[cur];
        if (text_line(line, sizeof(line), m->text, MISSEL_KIND_LINE + def->kind) > 0) {
            n += snprintf(text + n, sizeof(text) - n, "%s%s ", line, ends_sentence(line) ? "" : ".");
        }
        if (def->rule != 0 && text_line(line, sizeof(line), m->text, MISSEL_RULE_LINE + def->rule) > 0) {
            n += snprintf(text + n, sizeof(text) - n, "%s%s ", line, ends_sentence(line) ? "" : ".");
        }
        n += snprintf(text + n, sizeof(text) - n, "%s", tr("Opponents: "));
        for (i = 0; i < 5 && (unsigned)def->opp[i] < MISSEL_OPPS_MAX && m->opps[def->opp[i]].chara != MISSEL_NONE &&
                    n < (int)sizeof(text);
             i++) {
            if (m->opps[def->opp[i]].chara == RULE_RANDOM) {
                snprintf(line, sizeof(line), "%s", tr("Random"));
            } else {
                cached_name(line, sizeof(line), m->opps[def->opp[i]].chara);
            }
            n += snprintf(text + n, sizeof(text) - n, "%s%s", opps++ > 0 ? ", " : "", line);
        }
        if (n < (int)sizeof(text)) {
            n = (int)rule_text(text, sizeof(text), (size_t)n, def->stage, def->timeLimit);
        }
        if (n < (int)sizeof(text)) {
            snprintf(text + n, sizeof(text) - n, "%s", tr(". X to start, triangle to go back"));
        }
        say_long(text, follow());
        level = m->level;
        mission = cur;
        page = m->page;
        return;
    }
    PortA11y_Say(text, follow());
    level = m->level;
    mission = cur;
    page = m->page;
}

/* include/menu/menu_j.h: TourMenu (src/menu/menu_j_b.c), the World Tour's menu of mode 33. One cursor per level
   (TOURMENU_LV_): the two top plates (0 the open tournament, for prizes, at the saved level and alone; 1 free play),
   the five tournaments, the tournament's explanation (the guide speaks it), the level and the number of entrants.
   TourMenu_Draw shows the two prizes of the tournament under the cursor and dims the shut ones in the top plate 0.
   The plates and the levels are pictures. */
typedef struct {
    char unk0[0x10];
    int prize[2][3]; /* 0x10: the two prize sums for each level */
    char unk28[0x64 - 0x28];
} A11yTourInfo;
LAYOUT_ASSERT(sizeof(A11yTourInfo) == 0x64, "TourInfo");

typedef struct {
    char unk0[0x108];
    int flags;                   /* 0x108: TOURMENU_ */
    int cursor[5];               /* 0x10C: one per level */
    char unk120[0x12C - 0x120];
    int level;                   /* 0x12C: TOURMENU_LV_ */
    char unk130[0x144 - 0x130];
    A11yTourInfo GAME_PTR info;  /* 0x144: one per tournament */
} A11yTourMenu;
LAYOUT_ASSERT(offsetof(A11yTourMenu, level) == 0x12C && offsetof(A11yTourMenu, info) == 0x144, "TourMenu");
extern A11yTourMenu GAME_PTR gTourMenu;
#define TOURMENU_DONE 1
#define TOURMENU_LEAVING 2
#define TOURMENU_STARTED 4
#define TOURMENU_LV_TOP 0
#define TOURMENU_LV_TOUR 1
#define TOURMENU_LV_INFO 2
#define TOURMENU_LV_LEVEL 3
#define TOURMENU_LV_NUM 4
#define TOUR_COUNT 5
#define TOUR_LEVELS 3
#define TOUR_ENTRY_MAX 8

static const char *const kTourTop[2] = {
    "Open tournament", "Free play",
};
static const char *const kTourNames[TOUR_COUNT] = {
    "World Tournament", "World Martial Arts Big Tournament", "Cell Games", "Other World Tournament", "Yamcha Game",
};
static const char *const kTourLevels[TOUR_LEVELS] = {
    "Novice", "Advanced", "Expert",
};

/* The World Tour's clock and the tournament it has open (the save's), once when the menu opens. */
static void tour_status(void) {
    char text[256];
    int i, open = -1;

    if (gSaveData == NULL || gSaveData->tourHour < 0 || gSaveData->tourHour > 23) {
        return;
    }
    for (i = 0; i < TOUR_COUNT; i++) {
        if (gSaveData->tourOpen & (1 << i)) {
            open = i;
            break;
        }
    }
    if (open >= 0 && gSaveData->tourLevel >= 0 && gSaveData->tourLevel < TOUR_LEVELS) {
        snprintf(text, sizeof(text), tr("It is %d o'clock. Open tournament: %s, level %s"), gSaveData->tourHour,
                 tr(kTourNames[open]), tr(kTourLevels[gSaveData->tourLevel]));
    } else {
        snprintf(text, sizeof(text), tr("It is %d o'clock. No tournament is open"), gSaveData->tourHour);
    }
    PortA11y_Say(text, follow());
}

static void tour_menu(void) {
    static int level = -1, item = -1, told;
    A11yTourMenu GAME_PTR m = gTourMenu;
    char text[256];
    int cur, open, n;

    if (m == NULL) {
        level = item = -1;
        told = 0;
        return;
    }
    if (!told && (m->flags & TOURMENU_STARTED)) {
        told = 1;
        tour_status();
    }
    if (!(m->flags & TOURMENU_STARTED) || (m->flags & (TOURMENU_DONE | TOURMENU_LEAVING)) ||
        m->level < TOURMENU_LV_TOP || m->level > TOURMENU_LV_NUM) {
        return;
    }
    cur = m->cursor[m->level];
    if (m->level == level && cur == item) {
        return;
    }
    level = m->level;
    item = cur;
    open = m->cursor[TOURMENU_LV_TOP] == 0; /* the open tournament: the level and the entrants are fixed */
    switch (m->level) {
    case TOURMENU_LV_TOP:
        if (cur >= 0 && cur < 2) {
            say_item(tr(kTourTop[cur]), cur, 2, follow());
        }
        break;
    case TOURMENU_LV_TOUR:
        if (cur < 0 || cur >= TOUR_COUNT) {
            break;
        }
        n = snprintf(text, sizeof(text), "%s", tr(kTourNames[cur]));
        if (open && gSaveData != NULL && !(gSaveData->tourOpen & (1 << cur))) {
            snprintf(text + n, sizeof(text) - n, "%s", tr(", closed"));
        } else if (open && gSaveData != NULL && m->info != NULL && gSaveData->tourLevel >= 0 &&
                   gSaveData->tourLevel < TOUR_LEVELS) {
            snprintf(text + n, sizeof(text) - n, tr(", prizes %d and %d"),
                     m->info[cur].prize[0][gSaveData->tourLevel], m->info[cur].prize[1][gSaveData->tourLevel]);
        }
        say_item(text, cur, TOUR_COUNT, follow());
        break;
    case TOURMENU_LV_LEVEL:
        if (cur >= 0 && cur < TOUR_LEVELS) {
            snprintf(text, sizeof(text), tr("Level: %s"), tr(kTourLevels[cur]));
            say_item(text, open ? -1 : cur, TOUR_LEVELS, follow());
        }
        break;
    case TOURMENU_LV_NUM:
        if (cur >= 0 && cur < TOUR_ENTRY_MAX) {
            snprintf(text, sizeof(text), tr("Entrants: %d"), cur + 1);
            say_item(text, -1, 1, follow());
        }
        break;
    default: /* TOURMENU_LV_INFO: the guide explains the tournament */
        break;
    }
}

/* include/menu/menu_c.h: HistSel (src/menu/menu_b_d.c), the story mode's saga select of mode 6. Focus 0 is the menu
   (0 the sagas, 1 the level), focus 1 the ring of sagas and focus 2 the level; HistSel_Input reads the pad only while
   no guide script runs. The plates and the saga names are pictures; Goku's voice speaks each move. */
typedef struct {
    char unk0[0x1CC];
    int flags;           /* 0x1CC: HISTSEL_ */
    int cursor[3];       /* 0x1D0: by focus */
    char unk1DC[0x1EC - 0x1DC];
    int focus;           /* 0x1EC */
    int script;          /* 0x1F0: guide script step, 0 = none */
    int items[9];        /* 0x1F4: listed sagas (8 the ending movie), padded with HISTSEL_ITEM_NONE */
    int itemCount;       /* 0x218 */
    char unk21C[0x228 - 0x21C];
    int percent;         /* 0x228: cleared episodes, in percent */
} A11yHistSel;
LAYOUT_ASSERT(offsetof(A11yHistSel, focus) == 0x1EC && offsetof(A11yHistSel, percent) == 0x228, "HistSel");
extern A11yHistSel GAME_PTR gHistSel;
#define HISTSEL_CHOSEN 1
#define HISTSEL_LEAVING 2
#define HISTSEL_STARTED 4
#define HISTSEL_ITEM_ENDING 8
#define HISTSEL_ITEM_NONE 9
#define HIST_SAGAS 8
#define HIST_LEVELS 3

/* Episodes of each saga: ModeMenu's itemMax (MD_SETUP in ModeMenu_Init). */
static const int kHistEpisodes[HIST_SAGAS] = {3, 4, 7, 5, 16, 5, 4, 4};
/* Provisional: the plates are pictures, not yet read from the disc. */
static const char *const kHistMenu[2] = {
    "Choose a saga", "Level",
};
static const char *const kHistLevels[HIST_LEVELS] = {
    "Easy", "Normal", "Hard",
};

static int bit_count(unsigned v) {
    int n = 0;

    for (; v != 0; v &= v - 1) {
        n++;
    }
    return n;
}

static const char *hist_level(int level) {
    return level >= 0 && level < HIST_LEVELS ? tr(kHistLevels[level]) : "";
}

/* The English names of the sagas and of their episodes (pictures in the game): said when no line of the language's file
   has the name. Tenkaichi 3's episode lists, in the order of the game (kHistEpisodes). */
static const struct {
    const char *saga;
    const char *episode[16];
} kHistNames[HIST_SAGAS] = {
    {"Saiyan Saga", {"Common Enemy", "Goku's Quiet Rage", "Ultimate Decisive Battle"}},
    {"Frieza Saga", {"Super Saiyan?!", "Frieza's Ultimate Transformation!", "Defeat Frieza!", "Legendary Super Saiyan"}},
    {"Android Saga", {"Enraged Android", "Vegeta's Curiosity", "Perfect Body", "Cell Games Begin", "Gohan Explodes!", "Final Battle", "Future Peace"}},
    {"Majin Buu Saga", {"Destined Battle: Goku vs. Vegeta", "Farewell to the Proud Warrior", "Final Fusion", "Battle for the Universe", "Conclusion"}},
    {"Special Saga", {"Alone for the Final Battle", "Strongest in the World", "Final Battle For Earth", "Super Saiyan Goku", "Destroy the Makyo Star", "Strongest Vs. Strongest", "Clash of the Ultimate Warriors", "Ultimate Battle! Three Super Saiyans", "Legendary Super Saiyan", "Blaze! Ultimate Burning Battle", "Galactic Crisis", "I Will Protect the Earth!", "Dangerous Duo! The Ultimate Warrior Doesn't Sleep", "Innocent Monster", "Fusion Reborn! Goku and Vegeta", "Dragon Fist Explosion! If Goku Doesn't, Who Will?"}},
    {"Dragon Ball GT Saga", {"Immortal Monster", "Ultimate Android", "Solar Warrior 6000 Degrees of Power!", "Ultimate Super Gogeta", "A Miracle Saves The Day!"}},
    {"Dragon Ball Saga", {"Ceiling Vs. Ground", "Battle in Korin Tower", "Goku Strikes Back", "Penguin Village"}},
    {"What If Saga", {"Dream Match: Goku Vs. Arale", "Affectionate Android", "Galaxy Battle", "Unexpected Help"}},
};

/* The name of a saga (episode 0) or of one of its episodes: the line "Saga 3" or "Saga 3, episode 2" as a11y_<code>_own.txt
   says it (the names are pictures in the game, not text: port/tools/a11y_names.py makes those lines from a list of names),
   or NULL when the file has none (PortA11y_Tr gives the key itself back then). */
static const char *story_name(int saga, int episode) {
    static char key[48];
    const char *name;

    if (episode > 0) {
        snprintf(key, sizeof(key), "Saga %d, episode %d", saga, episode);
    } else {
        snprintf(key, sizeof(key), "Saga %d", saga);
    }
    name = PortA11y_Tr(key);
    if (name != NULL && name != key && name[0] != '\0') {
        return name;
    }
    if (saga >= 1 && saga <= HIST_SAGAS) { /* (no line of the language's file: the English name) */
        if (episode == 0) {
            return kHistNames[saga - 1].saga;
        }
        if (episode >= 1 && episode <= kHistEpisodes[saga - 1]) {
            return kHistNames[saga - 1].episode[episode - 1];
        }
    }
    return NULL;
}

static void hist_select(void) {
    static int focus = -1, item = -1, told = 0;
    A11yHistSel GAME_PTR m = gHistSel;
    char text[256];
    const char *nm;
    int cur, id, real, i, n;

    /* the object is freed, not cleared, when the screen leaves: trust it only in its own mode */
    if (m == NULL || gProgress == NULL || gProgress->mode != MODE_HIST_SEL) {
        focus = item = -1;
        told = 0;
        return;
    }
    if (!(m->flags & HISTSEL_STARTED) || (m->flags & (HISTSEL_CHOSEN | HISTSEL_LEAVING)) || m->script != 0 ||
        m->focus < 0 || m->focus > 2) {
        return;
    }
    cur = m->cursor[m->focus];
    if (m->focus == focus && cur == item) {
        return;
    }
    focus = m->focus;
    item = cur;
    switch (m->focus) {
    case 0:
        if (cur < 0 || cur > 1) {
            break;
        }
        n = snprintf(text, sizeof(text), "%s", tr(kHistMenu[cur]));
        if (cur == 1 && gSaveData != NULL) {
            snprintf(text + n, sizeof(text) - n, ": %s", hist_level(gSaveData->histLevel));
        }
        say_item(text, cur, 2, follow());
        if (!told) {
            snprintf(text, sizeof(text), tr("Completed: %d percent"), m->percent);
            PortA11y_Say(text, 0);
            told = 1;
        }
        break;
    case 1:
        if (cur < 0 || cur >= m->itemCount || cur >= 9) {
            break;
        }
        id = m->items[cur];
        for (real = 0, i = 0; i < m->itemCount && i < 9; i++) {
            real += m->items[i] != HISTSEL_ITEM_NONE;
        }
        if (id == HISTSEL_ITEM_NONE) {
            say_item(tr("Empty"), -1, 1, follow());
            break;
        }
        if (id == HISTSEL_ITEM_ENDING) {
            say_item(tr("Watch the ending"), cur, real, follow());
            break;
        }
        nm = story_name(id + 1, 0);
        if (nm != NULL) {
            n = snprintf(text, sizeof(text), "%s", nm);
        } else {
            n = snprintf(text, sizeof(text), "Saga %d", id + 1);
        }
        if (gSaveData != NULL && id >= 0 && id < HIST_SAGAS) {
            if (gSaveData->slot[id].flags & 2) { /* MSLOT_NEW */
                n += snprintf(text + n, sizeof(text) - n, tr(", new"));
            }
            snprintf(text + n, sizeof(text) - n, tr(", %d of %d episodes cleared"),
                     bit_count((unsigned)gSaveData->slot[id].val[1] & ((1U << kHistEpisodes[id]) - 1)),
                     kHistEpisodes[id]);
        }
        say_item(text, cur, real, follow());
        break;
    default:
        if (cur >= 0 && cur < HIST_LEVELS) {
            snprintf(text, sizeof(text), tr("Level: %s"), hist_level(cur));
            say_item(text, cur, HIST_LEVELS, follow());
        }
        break;
    }
}

/* include/menu/menu_b.h: ModeMenu (src/menu/menu_a_d.c), the episode list of mode 7 for the saga gProgress->subMenu.
   Left and right move without wrapping, X opens the episode's description, which the narrator reads aloud (its
   lines are real text and already reach the speech through the text boxes). The episode titles are pictures. */
typedef struct {
    char unk0[0xF4];
    int flags;           /* 0xF4: MODEMENU_ */
    int cursor[2];       /* 0xF8: [0] the index into items */
    char unk100[0x104 - 0x100];
    int focus;           /* 0x104: 0 the list, 1 the description */
    char unk108[0x114 - 0x108];
    int step;            /* 0x114: MODEMENU_STEP_, 0 = idle */
    char unk118[0x128 - 0x118];
    int items[16];       /* 0x128: episode ids, padded with itemMax */
    int itemCount;       /* 0x168 */
    char unk16C[0x178 - 0x16C];
    int itemMax;         /* 0x178 */
} A11yModeMenu;
LAYOUT_ASSERT(offsetof(A11yModeMenu, step) == 0x114 && offsetof(A11yModeMenu, itemMax) == 0x178, "ModeMenu");
extern A11yModeMenu GAME_PTR gModeMenu;
#define MODEMENU_CHOSEN 1
#define MODEMENU_LEAVING 2
#define MODEMENU_STARTED 4
#define PROGRESS_SUB_MENU (0x34 / 4) /* gProgress, in ints: the saga of the story mode */

static void episode_list(void) {
    static int item = -1;
    A11yModeMenu GAME_PTR m = gModeMenu;
    char text[256];
    const char *nm;
    int cur, id, saga, real, i, n;

    if (m == NULL || gProgress == NULL || gProgress->mode != MODE_EPISODES) {
        item = -1;
        return;
    }
    if (!(m->flags & MODEMENU_STARTED) || (m->flags & (MODEMENU_CHOSEN | MODEMENU_LEAVING)) || m->focus != 0 ||
        m->step != 0) {
        item = -1; /* back from the description: say the episode again */
        return;
    }
    cur = m->cursor[0];
    if (cur == item || cur < 0 || cur >= m->itemCount || cur >= 16) {
        return;
    }
    item = cur;
    id = m->items[cur];
    if (id == m->itemMax) {
        return;
    }
    for (real = 0, i = 0; i < m->itemCount && i < 16; i++) {
        real += m->items[i] != m->itemMax;
    }
    saga = gProgress != NULL ? ((int GAME_PTR)gProgress)[PROGRESS_SUB_MENU] : -1;
    nm = saga >= 0 && saga < HIST_SAGAS ? story_name(saga + 1, id + 1) : NULL;
    if (nm != NULL) {
        n = snprintf(text, sizeof(text), "%s", nm); /* (its name) */
    } else {
        n = snprintf(text, sizeof(text), tr("Episode %d"), id + 1);
    }
    if (gSaveData != NULL && saga >= 0 && saga < 9 && id >= 0 && id < 32) {
        if (gSaveData->slot[saga].val[2] & (1 << id)) {
            n += snprintf(text + n, sizeof(text) - n, trc("episode", ", new"));
        }
        if (gSaveData->slot[saga].val[1] & (1 << id)) {
            snprintf(text + n, sizeof(text) - n, trc("episode", ", cleared"));
        }
    }
    say_item(text, cur, real, follow());
}

/* include/menu/menu_i.h: Train (src/menu/menu_h_d.c), the training menu of mode 44. Level 0 has two plates (0 the
   character select for free practice, 1 the lessons), level 1 the three classes and level 2 the class's lessons,
   three rows of a scrolling list whose names are real text. The explanation pages that follow are the message
   window's text (msg_window). The plates and the class names are pictures. */
typedef struct {
    char unk0[0x420];
    uint32_t GAME_PTR text;  /* 0x420: the lesson names */
    char unk424[0x440 - 0x424];
    int page;                /* 0x440: the explanation page shown */
    int sel[2];              /* 0x444: the cursor of levels 0 and 1 */
    char unk44C[0x458 - 0x44C];
    int level;               /* 0x458: TRAIN_LV_ */
    int top;                 /* 0x45C: first visible lesson */
    int row;                 /* 0x460: row of the cursor, 0..2 */
    char unk464[0x478 - 0x464];
    int flags;               /* 0x478: TRAIN_ */
    char unk47C[0x1994 - 0x47C];
    int nameLine[3][15];     /* 0x1994: text line of each listed lesson's name */
    char unk1A48[0x1BB0 - 0x1A48];
    int count[3];            /* 0x1BB0: lessons listed per class */
    char unk1BBC[0x1BD8 - 0x1BBC];
    int pageNum;             /* 0x1BD8: pages of the lesson being explained */
} A11yTrain;
LAYOUT_ASSERT(offsetof(A11yTrain, level) == 0x458 && offsetof(A11yTrain, nameLine) == 0x1994 &&
                   offsetof(A11yTrain, count) == 0x1BB0 && offsetof(A11yTrain, page) == 0x440 &&
                   offsetof(A11yTrain, sel) == 0x444 && offsetof(A11yTrain, pageNum) == 0x1BD8, "Train");
#define TRAIN_LV_INTRO 3
#define TRAIN_LV_PAGES 4
#define TRAIN_LV_CLEAR 5
extern A11yTrain GAME_PTR gTrain;
#define TRAIN_LEAVING 8
#define TRAIN_LV_TOP 0
#define TRAIN_LV_CLASS 1
#define TRAIN_LV_LESSON 2
#define TRAIN_CLASSES 3

/* Provisional: they say what the plates lead to; the pictures are not yet read from the disc. */
static const char *const kTrainClasses[3] = {"Basic", "Intermediate", "Advanced"};
static const char *const kTrainTop[2] = {
    "Free practice, choose a character", "Lessons",
};

static void train_menu(void) {
    static int level = -1, item = -1;
    A11yTrain GAME_PTR m = gTrain;
    char text[256], name[200];
    int cur = -1, class, done, n;

    if (m == NULL) {
        level = item = -1;
        return;
    }
    if (!(m->flags & TRAIN_LEAVING) && m->level == TRAIN_LV_PAGES && m->pageNum > 1 && m->pageNum <= 30 &&
        (level != TRAIN_LV_PAGES || item != m->page)) { /* the page's text is the message window's (msg_window) */
        level = TRAIN_LV_PAGES;
        item = m->page;
        snprintf(text, sizeof(text), tr("Page %d of %d"), m->page + 1, m->pageNum);
        PortA11y_Say(text, A11Y_INTERRUPT);
        return;
    }
    if (!(m->flags & TRAIN_LEAVING) && m->level == TRAIN_LV_CLEAR && level != TRAIN_LV_CLEAR) {
        level = TRAIN_LV_CLEAR;
        PortA11y_Say(tr("Lesson cleared"), A11Y_INTERRUPT);
        return;
    }
    if ((m->flags & TRAIN_LEAVING) || m->level < TRAIN_LV_TOP || m->level > TRAIN_LV_LESSON) {
        if (m->level != TRAIN_LV_PAGES && m->level != TRAIN_LV_CLEAR) {
            level = -1; /* the lesson's introduction: say the lesson again when back */
        }
        return;
    }
    class = m->sel[1];
    cur = m->level == TRAIN_LV_LESSON ? m->top + m->row : m->sel[m->level];
    if (m->level == level && cur == item) {
        return;
    }
    level = m->level;
    item = cur;
    switch (m->level) {
    case TRAIN_LV_TOP:
        if (cur >= 0 && cur < 2) {
            say_item(tr(kTrainTop[cur]), cur, 2, follow());
        }
        break;
    case TRAIN_LV_CLASS:
        if (cur < 0 || cur >= TRAIN_CLASSES) {
            break;
        }
        n = snprintf(text, sizeof(text), "%s", tr(kTrainClasses[cur]));
        if (gSaveData != NULL && m->count[cur] > 0 && m->count[cur] <= 15) {
            snprintf(text + n, sizeof(text) - n, tr(", %d of %d lessons cleared"),
                     bit_count((unsigned)gSaveData->trainClear[cur] & ((1U << m->count[cur]) - 1)), m->count[cur]);
        }
        say_item(text, cur, TRAIN_CLASSES, follow());
        break;
    default:
        if (class < 0 || class >= TRAIN_CLASSES || cur < 0 || cur >= m->count[class] || cur >= 15) {
            break;
        }
        if (!text_line(name, sizeof(name), m->text, m->nameLine[class][cur])) {
            snprintf(name, sizeof(name), tr("Lesson %d"), cur + 1);
        }
        done = gSaveData != NULL && (gSaveData->trainClear[class] & (1 << cur));
        snprintf(text, sizeof(text), "%s%s", name, done ? tr(", cleared") : "");
        say_item(text, cur, m->count[class], follow());
        break;
    }
}

/* include/menu/menu_s.h: SurvSel (src/menu/menu_s_b.c), the survival course select of mode 17. Up and down move
   through the three courses (wrapping), X opens the course's window (level 1) and X there starts it. The course
   names are real text (lines 0x13C.. of the screen's text); the best result is drawn with digit pictures. */
typedef struct {
    char unk0[0x8];
    int timeLimit;           /* 0x08 */
    int stage;               /* 0x0C: RULE_RANDOM drawn */
    char unk10[0x18 - 0x10];
    int opp[50];             /* 0x18: indices into the opponents */
} A11ySurvCourse;            /* SurvCourse */
LAYOUT_ASSERT(sizeof(A11ySurvCourse) == 0xE0, "SurvCourse");
typedef struct {
    int chara;               /* 0x00: RULE_RANDOM drawn, RULE_NONE none */
    char unk4[0x2C - 4];
} A11ySurvOpp;               /* SurvOpp */
typedef struct {
    char unk0[0x8];
    uint32_t GAME_PTR text;  /* 0x008 */
    char unkC[0x2E4 - 0xC];
    A11ySurvCourse GAME_PTR courses; /* 0x2E4: section 12 */
    int GAME_PTR randomChara;
    A11ySurvOpp GAME_PTR opps;       /* 0x2EC: section 13 */
    int flags;               /* 0x2F0: SURVSEL_ */
    int cur[2];              /* 0x2F4: only cur[0], the course, is used */
    char unk2FC[0x308 - 0x2FC];
    int level;               /* 0x308: 0 choosing, 1 the course's window is open */
} A11ySurvSel;
LAYOUT_ASSERT(offsetof(A11ySurvSel, courses) == 0x2E4 && offsetof(A11ySurvSel, opps) == 0x2EC &&
                  offsetof(A11ySurvSel, flags) == 0x2F0 && offsetof(A11ySurvSel, level) == 0x308, "SurvSel");
extern A11ySurvSel GAME_PTR gSurvSel;
#define SURVSEL_CHOSEN 1
#define SURVSEL_LEAVING 2
#define SURVSEL_STARTED 4
#define SURV_COURSES 3
#define SURV_NAME_LINE 0x13C

static void survival_select(void) {
    static int level = -1, item = -1;
    A11ySurvSel GAME_PTR m = gSurvSel;
    A11ySurvRecord GAME_PTR r;
    A11ySurvCourse GAME_PTR c;
    char text[A11Y_TEXT], name[200];
    int cur, n, i, opps, random;

    if (m == NULL) {
        level = item = -1;
        return;
    }
    cur = m->cur[0];
    if (!(m->flags & SURVSEL_STARTED) || (m->flags & (SURVSEL_CHOSEN | SURVSEL_LEAVING)) || cur < 0 ||
        cur >= SURV_COURSES || (m->level == level && cur == item)) {
        return;
    }
    level = m->level;
    item = cur;
    if (!text_line(name, sizeof(name), m->text, SURV_NAME_LINE + cur)) {
        snprintf(name, sizeof(name), tr("Course %d"), cur + 1);
    }
    if (m->level != 0) { /* the course's window: its opponents (how many, how many drawn at random), stage, time */
        n = snprintf(text, sizeof(text), "%s", name);
        if (m->courses != NULL && m->opps != NULL) {
            c = &m->courses[cur];
            for (opps = random = i = 0; i < 50 && (unsigned)c->opp[i] < MISSEL_OPPS_MAX && m->opps[c->opp[i]].chara != RULE_NONE;
                 i++) {
                opps++;
                random += m->opps[c->opp[i]].chara == RULE_RANDOM;
            }
            n += snprintf(text + n, sizeof(text) - n, tr(". %d opponents"), opps);
            if (random > 0 && n < (int)sizeof(text)) {
                n += snprintf(text + n, sizeof(text) - n, tr(", %d of them at random"), random);
            }
            if (n < (int)sizeof(text)) {
                n = (int)rule_text(text, sizeof(text), (size_t)n, c->stage, c->timeLimit);
            }
        }
        if (n < (int)sizeof(text)) {
            snprintf(text + n, sizeof(text) - n, "%s", tr(". X to start, triangle to go back"));
        }
        say_long(text, follow());
        return;
    }
    snprintf(text, sizeof(text), "%s", name);
    add_position(text, sizeof(text), cur, SURV_COURSES);
    n = (int)strlen(text);
    r = gSaveData != NULL ? &gSaveData->surv[cur] : NULL;
    if (r != NULL && r->defeated > 0) {
        snprintf(text + n, sizeof(text) - n,
                 tr(". Best: %d opponents beaten, time %d:%02d:%02d, score %d"),
                 r->defeated, r->hours, r->minutes, r->seconds, r->score * 100);
    }
    PortA11y_Say(text, follow());
}

/* include/menu/menu_r.h: SimTop (src/menu/menu_r_d.c), the Sim Dragon entry screen of mode 20. Up and down move
   through three plates drawn as pictures (start, ranking, how to play; wrapping), X opens one and triangle goes back.
   The ranking shows five of its ten rows and scrolls one row at a time; the help is one text line per page. */
typedef struct {
    char unk0[0xC];
    uint32_t GAME_PTR text;  /* 0x00C: section 8; line n is help page n */
    char unk10[0x170 - 0x10];
    int flags;               /* 0x170: SIMTOP_ */
    int cur[6];              /* 0x174: only cur[0], the plate, is used */
    char unk18C[0x190 - 0x18C];
    int level;               /* 0x190: SIMTOP_LV_ */
    char unk194[0x1B8 - 0x194];
    int top;                 /* 0x1B8: first ranking row shown, 0..5 */
    int cursor;              /* 0x1BC */
    int page;                /* 0x1C0: help page, 0..10 */
} A11ySimTop;
LAYOUT_ASSERT(offsetof(A11ySimTop, flags) == 0x170 && offsetof(A11ySimTop, level) == 0x190 &&
               offsetof(A11ySimTop, top) == 0x1B8 && offsetof(A11ySimTop, page) == 0x1C0, "SimTop");
extern A11ySimTop GAME_PTR gSimTop;
#define SIMTOP_CHOSEN 1
#define SIMTOP_LEAVING 2
#define SIMTOP_STARTED 4
#define SIMTOP_LV_MENU 0
#define SIMTOP_LV_RANKING 1
#define SIMTOP_LV_HELP 2
#define SIMTOP_PLATES 3
#define SIMTOP_SHOWN 5
#define SIMTOP_RANKS 10
#define SIMTOP_PAGES 11

/* Descriptive: the plates are pictures. */
static const char *const kSimTopPlates[SIMTOP_PLATES] = {
    "Start", "Battle record", "Explanation",
};

/* Row `row` of the ranking. Its portrait is the only thing that says who it was, so the character is left out. */
static void sim_rank_row(char *out, int cap, int row) {
    A11ySimRank GAME_PTR r = gSaveData != NULL ? &gSaveData->simRank[row] : NULL;

    if (r == NULL || r->score <= 0) {
        snprintf(out, cap, tr("Rank %d: no record"), row + 1);
        return;
    }
    snprintf(out, cap, tr("Rank %d: %d points%s"), row + 1, r->score * 100,
             r->cleared ? trc("ranking", ", cleared") : "");
}

static void sim_top(void) {
    static int level = -1, item = -1, top = -1, page = -1;
    A11ySimTop GAME_PTR m = gSimTop;
    char text[1024];
    int i, n;

    if (m == NULL) {
        level = item = top = page = -1;
        return;
    }
    if (!(m->flags & SIMTOP_STARTED) || (m->flags & (SIMTOP_CHOSEN | SIMTOP_LEAVING))) {
        return;
    }
    switch (m->level) {
    case SIMTOP_LV_MENU:
        if (m->cur[0] < 0 || m->cur[0] >= SIMTOP_PLATES || (level == SIMTOP_LV_MENU && m->cur[0] == item)) {
            return;
        }
        level = m->level;
        item = m->cur[0];
        say_item(trc("sim", kSimTopPlates[item]), item, SIMTOP_PLATES, follow());
        break;
    case SIMTOP_LV_RANKING:
        if (m->top < 0 || m->top > SIMTOP_RANKS - SIMTOP_SHOWN || (level == SIMTOP_LV_RANKING && m->top == top)) {
            return;
        }
        if (level != SIMTOP_LV_RANKING) {
            /* Just opened: the five rows on screen. */
            n = 0;
            for (i = 0; i < SIMTOP_SHOWN && n < (int)sizeof(text) - 2; i++) {
                sim_rank_row(text + n, (int)sizeof(text) - n - 2, m->top + i);
                n = (int)strlen(text);
                text[n++] = '.';
                text[n++] = ' ';
                text[n] = '\0';
            }
            PortA11y_Say(text, follow());
        } else {
            /* Scrolled: only the row that came in. */
            sim_rank_row(text, sizeof(text), m->top > top ? m->top + SIMTOP_SHOWN - 1 : m->top);
            PortA11y_Say(text, A11Y_INTERRUPT);
        }
        level = m->level;
        top = m->top;
        break;
    case SIMTOP_LV_HELP:
        if (m->page < 0 || m->page >= SIMTOP_PAGES || (level == SIMTOP_LV_HELP && m->page == page)) {
            return;
        }
        level = m->level;
        page = m->page;
        n = text_line(text, sizeof(text) - 40, m->text, page);
        snprintf(text + n, sizeof(text) - n, tr("%sPage %d of %d"), n > 0 ? ". " : "",
                 page + 1, SIMTOP_PAGES);
        PortA11y_Say(text, follow());
        break;
    }
}

/* Every name a select's text gave, kept for the screens that show the characters only as pictures (the replay
   list). Only in memory: it comes from the disc each run. */
static char sNameCache[MCHR_RANDOM][64];

/* 1 when a line already ends a sentence ("Defeat enemies using 2 fighters!"): no full stop is added after it. */
static int ends_sentence(const char *line) {
    size_t n = strlen(line);

    return n > 0 && strchr(".!?", line[n - 1]) != NULL;
}

/* Takes out of a name the marks the English disc's name lines carry after some names ("Krillin \xC2\xAE",
   "Yamcha \xE3\x8C\xA7": font codes of the game's, no letters), with the space before them. */
static void strip_marks(char *s) {
    static const char *const marks[] = {"\xC2\xAE", "\xE3\x8C\xA7"};
    char *p;
    size_t i, n;

    for (i = 0; i < sizeof(marks) / sizeof(marks[0]); i++) {
        n = strlen(marks[i]);
        while ((p = strstr(s, marks[i])) != NULL) {
            char *from = p;

            while (from > s && from[-1] == ' ') {
                from--;
            }
            memmove(from, p + n, strlen(p + n) + 1);
        }
    }
}

/* The name of character `chara` from a select's own text (line chara of its name and form files: sections 43 and 44
   of the versus select, as CharSel_Draw shows them), and its form after it when that says something else. */
static void chara_name(char *out, int cap, uint32_t GAME_PTR nameText, uint32_t GAME_PTR formText, int chara) {
    char form[256];
    size_t len;

    if (text_line(out, cap, nameText, chara) == 0) {
        if (chara >= MCHR_RANDOM && chara < MCHR_RANDOM + 4) {
            snprintf(out, cap, "%s", tr(kCellMarks[chara - MCHR_RANDOM]));
        } else {
            snprintf(out, cap, tr("Character %d"), chara);
        }
        return;
    }
    strip_marks(out);
    if (text_line(form, sizeof(form), formText, chara) > 0 && (strip_marks(form), strcmp(form, out) != 0)) {
        len = strlen(out);
        snprintf(out + len, cap - len, ", %s", form);
    }
    if (chara >= 0 && chara < MCHR_RANDOM) {
        snprintf(sNameCache[chara], sizeof(sNameCache[chara]), "%s", out);
    }
}

/* Reads every character's name once from a select's text into sNameCache. */
static void name_cache_fill(uint32_t GAME_PTR nameText, uint32_t GAME_PTR formText) {
    char name[A11Y_TEXT];
    int chara, lines = MCHR_RANDOM;

    if (nameText == NULL) {
        return;
    }
    /* the offset table ends where the first line starts: no line past it */
    if (nameText[1] >> 2 != 0 && (int)(nameText[1] >> 2) - 1 < lines) {
        lines = (int)(nameText[1] >> 2) - 1;
    }
    for (chara = 0; chara < lines; chara++) {
        chara_name(name, sizeof(name), nameText, formText, chara);
    }
}

extern const char *Port_CharaNameEn(int chara); /* gs/fight_panels_ui.cpp: the English names, by id */

/* A name from sNameCache; when no select has given it yet, the English name the port keeps (the fighter panels'), or
   the character's number. */
static void cached_name(char *out, int cap, int chara) {
    const char *en = chara >= 0 && chara < MCHR_RANDOM ? Port_CharaNameEn(chara) : NULL;

    if (chara >= 0 && chara < MCHR_RANDOM && sNameCache[chara][0] != '\0') {
        snprintf(out, cap, "%s", sNameCache[chara]);
    } else if (en != NULL && en[0] != '\0') {
        snprintf(out, cap, "%s", en);
    } else {
        snprintf(out, cap, tr("Character %d"), chara);
    }
}

static void char_name(char *out, int cap, A11yCharSel GAME_PTR cs, int chara) {
    chara_name(out, cap, cs->nameText, cs->formText, chara);
}

/* include/menu/menu_k.h: Bracket (src/menu/menu_k_b.c), the tournament tree of mode 35. While BRK_INPUT is set the
   tree can be scrolled and X starts the next match; the winner's chip moving up (BRK_MOVE_B) shows who won. The
   names come from the screen's own name and form text, as its versus panel shows them. */
typedef struct {
    unsigned short flags;    /* 0x00: TOUR_ENT_ */
    unsigned short unk2;
    int chara;               /* 0x04 */
    int costume;             /* 0x08 */
    int player;              /* 0x0C: which of the player's entrants, the "1P".."8P" plate */
    char unk10[0x28 - 0x10];
} A11yBrkEntrant;            /* include/menu/menu_k.h: BrkEntrant */

typedef struct {
    unsigned short flags;    /* 0x00: TOUR_MATCH_ */
    unsigned short ent[2];   /* 0x02: entrant indices, left and right */
    char unk6[0x10 - 0x6];
} A11yTourMatch;             /* include/menu/menu_k.h: TourMatch */

typedef struct {
    char unk0[0x24];
    uint32_t GAME_PTR nameText;  /* 0x024: section 21 */
    uint32_t GAME_PTR formText;  /* 0x028: section 22 */
    char unk2C[0x2DC - 0x2C];
    int flags;                   /* 0x2DC: BRK_ */
    int voiceLine;               /* 0x2E0 */
    int winSide;                 /* 0x2E4: side of the current match that won, 0 left, 1 right */
    char unk2E8[0x1A44 - 0x2E8];
    int round;                   /* 0x1A44 */
    int match;                   /* 0x1A48: index into m[] */
    char unk1A4C[0x1A68 - 0x1A4C];
    A11yBrkEntrant ent[17];      /* 0x1A68 */
    A11yTourMatch m[16];         /* 0x1D10 */
} A11yBracket;
LAYOUT_ASSERT(sizeof(A11yBrkEntrant) == 0x28 && sizeof(A11yTourMatch) == 0x10, "Bracket");
LAYOUT_ASSERT(offsetof(A11yBracket, flags) == 0x2DC && offsetof(A11yBracket, round) == 0x1A44 &&
               offsetof(A11yBracket, ent) == 0x1A68 && offsetof(A11yBracket, m) == 0x1D10, "Bracket");
extern A11yBracket GAME_PTR gBracket;
#define BRK_INPUT 4
#define BRK_MOVE_B 0x20
#define BRK_ENTRANTS 17
#define BRK_MATCHES 16
#define BRK_REC_NAME_LINE 0xA3   /* the versus panel's name line of a saved custom character */
#define TOUR_ENT_PLAYER 1
#define TOUR_ENT_REC 0x10
#define TOUR_MATCH_FINAL 0x10

static void brk_entrant(char *out, int cap, A11yBracket GAME_PTR b, int e) {
    A11yBrkEntrant GAME_PTR p;
    size_t len;

    if (e < 0 || e >= BRK_ENTRANTS) {
        snprintf(out, cap, "%s", tr("nobody"));
        return;
    }
    p = &b->ent[e];
    chara_name(out, cap, b->nameText, b->formText, (p->flags & TOUR_ENT_REC) ? BRK_REC_NAME_LINE : p->chara);
    if (p->flags & TOUR_ENT_PLAYER) {
        len = strlen(out);
        snprintf(out + len, cap - len, tr(" (player %d)"), p->player + 1);
    }
}

static void bracket(void) {
    static int input = 0, moving = 0, match = -1;
    A11yBracket GAME_PTR b = gBracket;
    A11yTourMatch GAME_PTR mt;
    char text[640], left[256], right[256];
    int n;

    if (b == NULL) {
        input = moving = 0;
        match = -1;
        return;
    }
    if (b->match < 0 || b->match >= BRK_MATCHES) {
        return;
    }
    mt = &b->m[b->match];
    if ((b->flags & BRK_MOVE_B) && !moving && (b->winSide == 0 || b->winSide == 1)) {
        brk_entrant(left, sizeof(left), b, mt->ent[b->winSide]);
        snprintf(text, sizeof(text), tr("%s wins"), left);
        PortA11y_Say(text, A11Y_INTERRUPT);
    }
    moving = (b->flags & BRK_MOVE_B) != 0;
    if (!(b->flags & BRK_INPUT)) {
        input = 0;
        return;
    }
    if (input && b->match == match) {
        return;
    }
    input = 1;
    match = b->match;
    brk_entrant(left, sizeof(left), b, mt->ent[0]);
    brk_entrant(right, sizeof(right), b, mt->ent[1]);
    if (mt->flags & TOUR_MATCH_FINAL) {
        n = snprintf(text, sizeof(text), "%s", "Final: ");
    } else {
        n = snprintf(text, sizeof(text), tr("Round %d: "), b->round + 1);
    }
    snprintf(text + n, sizeof(text) - n, tr("%s versus %s. X to go on"), left, right);
    PortA11y_Say(text, 0);
}

/* What each side of the character select showed when it was last told. */
static struct { int state, pos, row, chara; } sSide[2];
static int sSideSaid; /* the side last spoken for, -1 none */

/* One side of the character select: the character under the cursor, and each step after it (form, item set,
   costume, done) with its place in the list. */
static void char_side(A11yCharSel GAME_PTR cs, int i) {
    A11yCharSide GAME_PTR s = cs->side[i];
    A11yChrCell GAME_PTR cell;
    char text[A11Y_TEXT], what[A11Y_TEXT];
    int pos = 0, count = 0, cellIdx, newRow, flags;

    if (s == NULL || s->state < CHARSEL_ST_GRID || s->state > CHARSEL_ST_DONE) {
        return;
    }
    newRow = s->state != sSide[i].state || s->row != sSide[i].row;
    what[0] = '\0';
    switch (s->state) {
    case CHARSEL_ST_GRID:
        pos = s->col;
        char_name(what, sizeof(what), cs, s->chara);
        if (newRow && cs->rows[i] > 1) {
            snprintf(what + strlen(what), sizeof(what) - strlen(what), tr(", row %d of %d"),
                     s->row + 1, cs->rows[i]);
        }
        break;
    case CHARSEL_ST_FORM:
        pos = s->form;
        char_name(what, sizeof(what), cs, s->chara);
        cellIdx = s->col + s->row * MCHR_COLS;
        if (!(s->flags & CHARSEL_SIDE_CUSTOM) && cs->cells[i] != NULL && cellIdx >= 0 && cellIdx < cs->cellCount[i]) {
            cell = &cs->cells[i][cellIdx];
            count = cell->formCount >= 1 && cell->formCount <= 7 ? cell->formCount : 0;
        }
        if (s->state != sSide[i].state || pos != sSide[i].pos) { /* (for a11y_log: which character each chip is) */
            char note[96];

            snprintf(note, sizeof(note), "select: player %d, form chip %d of %d: character %d", i + 1, pos + 1, count,
                     s->chara);
            PortA11y_Note(note);
        }
        break;
    case CHARSEL_ST_ITEMSET:
        pos = s->customPlate;
        count = cs->customRows[i];
        if (pos == 0) {
            snprintf(what, sizeof(what), "%s", trc("item set", "No items"));
        } else {
            snprintf(what, sizeof(what), tr("Item set %d"), pos);
        }
        break;
    case CHARSEL_ST_ITEMS: /* the item panel: item_panel() reads it */
    case CHARSEL_ST_ITEMINFO: /* the item's description window over the panel */
        sSide[i].state = s->state;
        return;
    case CHARSEL_ST_COLOR:
        pos = s->colorPlate;
        count = cs->colorCount[i];
        snprintf(what, sizeof(what), tr("Costume %d"), pos + 1);
        break;
    case CHARSEL_ST_CUSTOM:
        pos = s->customCol + s->customRow * MCHR_COLS;
        count = cs->customCount[i];
        char_name(what, sizeof(what), cs, s->chara);
        break;
    case CHARSEL_ST_DONE:
        snprintf(what, sizeof(what), "%s", tr("Ready"));
        break;
    }
    if (s->state == sSide[i].state && pos == sSide[i].pos && s->row == sSide[i].row && s->chara == sSide[i].chara) {
        return;
    }
    sSide[i].state = s->state;
    sSide[i].pos = pos;
    sSide[i].row = s->row;
    sSide[i].chara = s->chara;
    add_position(what, sizeof(what), pos, count);
    flags = follow();
    if (i != sSideSaid) { /* the other side spoke last: say whose this is, after it */
        snprintf(text, sizeof(text), tr("Player %d: %s"), i + 1, what);
        if (sSideSaid != -1) {
            flags = 0;
        }
    } else {
        snprintf(text, sizeof(text), "%s", what);
    }
    sSideSaid = i;
    PortA11y_Say(text, flags);
}

/* A stage's name by id: the disc's, then the ones the port adds (plat_stages.h), then the grid's markers. */
static const char *stage_name(int id) {
    if (id >= 0 && id <= CHARSEL_STAGE_RANDOM) {
        return tr(kStageNames[id]);
    }
    if (id >= PORT_STAGE_FIRST && id - PORT_STAGE_FIRST < gPortExtraStageCount && id - PORT_STAGE_FIRST < PORT_STAGE_MAX) {
        return gPortStageNames[id - PORT_STAGE_FIRST];
    }
    return tr("Locked"); /* STGGRID_ID_LOCKED; the empty cells are not reached */
}

/* A song's name by music-list value: the disc's, "random", the ones the port adds (plat_songs.h), else locked. */
static const char *song_name(int v) {
    if (v >= 0 && v < 20) {
        return kSongNames[v];
    }
    if (v == CHARSEL_BGM_RANDOM) {
        return trc("song", "Random");
    }
    if (v >= PORT_SONG_FIRST_OFFSET && v - PORT_SONG_FIRST_OFFSET < gPortSongCount && v - PORT_SONG_FIRST_OFFSET < PORT_SONG_MAX) {
        return gPortSongNames[v - PORT_SONG_FIRST_OFFSET];
    }
    return trc("song", "Locked"); /* 0x19, and the disc's four "********" */
}

/* The stage and music choice: the stage under the cursor, the music entry with the song that plays, and in the
   music list the song under the cursor. `stStage` and `stBgm` are the select's own state numbers for its stage grid
   and its music list (the team select's stage work has the same layout under other numbers). NULL: it starts
   (again). */
static void stage_pick(A11yCharStage GAME_PTR st, int GAME_PTR bgmIds, int bgmCount, int rows, int stStage,
                       int stBgm) {
    static int open, state, col, row, value;
    char text[A11Y_TEXT];
    int v;

    if (st == NULL) {
        open = 0;
        state = -1;
        return;
    }
    if (bgmIds == NULL || bgmCount < 1 || bgmCount > 64) {
        return;
    }
    if (!open) {
        heading(tr("Stage and music"));
        open = 1;
    }
    if (st->state == stStage && st->col == CHARSEL_STAGE_BGM_COL) {
        v = st->bgmPlaying >= 0 && st->bgmPlaying < bgmCount ? bgmIds[st->bgmPlaying] : -1;
        snprintf(text, sizeof(text), tr("Music: %s"), song_name(v));
    } else if (st->state == stStage) {
        v = st->stage;
        snprintf(text, sizeof(text), "%s", stage_name(v));
        if ((st->row != row || state != stStage) && rows > 1) {
            snprintf(text + strlen(text), sizeof(text) - strlen(text), tr(", row %d of %d"),
                     st->row + 1, rows);
        }
    } else if (st->state == stBgm && st->bgm >= 0 && st->bgm < bgmCount) {
        v = bgmIds[st->bgm];
        snprintf(text, sizeof(text), "%s", song_name(v));
        add_position(text, sizeof(text), st->bgm, bgmCount);
    } else {
        return;
    }
    if (st->state == state && st->col == col && st->row == row && v == value) {
        return;
    }
    state = st->state;
    col = st->col;
    row = st->row;
    value = v;
    PortA11y_Say(text, follow());
}

/* The character select: its name when the cursors light, each side's choice, then the stage and music. Quiet once
   the stage is confirmed. */
static void char_select(void) {
    static int open, stage;
    A11yCharSel GAME_PTR cs = gCharSel;
    int i;

    if (cs == NULL || !(cs->flags & CHARSEL_STARTED)) {
        open = 0;
        return;
    }
    if (cs->flags & CHARSEL_LEAVING) {
        return;
    }
    if (!open) {
        heading(tr("Character select"));
        name_cache_fill(cs->nameText, cs->formText);
        open = 1;
        stage = 0;
        sSideSaid = -1;
        for (i = 0; i < 2; i++) {
            sSide[i].state = sSide[i].pos = sSide[i].row = sSide[i].chara = -1;
        }
    }
    if (cs->flags & CHARSEL_STAGE_PHASE) {
        if (!stage) {
            stage = 1;
            stage_pick(NULL, NULL, 0, 0, 0, 0);
        }
        if (cs->stage != NULL) {
            stage_pick(cs->stage, cs->bgmIds, cs->bgmCount, cs->stageRows, CHARSEL_ST_STAGE, CHARSEL_ST_BGM);
        }
        return;
    }
    if (stage) { /* back from the stage choice to the sides */
        stage = 0;
        for (i = 0; i < 2; i++) {
            sSide[i].state = -1;
        }
    }
    for (i = 0; i < 2; i++) { /* with one pad, the sides it has reached (`turn`) */
        if (cs->players == 1 || i <= cs->turn) {
            char_side(cs, i);
        }
    }
}

/* What a one-fighter select shows, from either layout. */
typedef struct {
    uint32_t GAME_PTR nameText;
    uint32_t GAME_PTR formText;
    A11ySelEntry GAME_PTR entry;
    A11yChrCell GAME_PTR grid;
    int gridCount, image, step, rows, customCount, colorCount;
} A11yPick;

/* What the one-fighter select showed when it was last told (all -1 when it opens). */
static struct { int step, pos, row, image, entrant; } sPick;

/* One step of a one-fighter select: the character under the cursor, then its form, item set and costume, with the
   place in the list; in the tournament, before it, the entrant being chosen when that changes. */
static void fighter_pick(const A11yPick *p, int entrant, int entrants, int team) {
    A11ySelEntry GAME_PTR e = p->entry;
    A11yChrCell GAME_PTR cell;
    char text[A11Y_TEXT], what[A11Y_TEXT];
    int pos = 0, count = 0, cellIdx;
    size_t len;

    switch (p->step) {
    case PICK_STEP_CHARA:
        pos = e->col;
        chara_name(what, sizeof(what), p->nameText, p->formText, p->image);
        if ((p->step != sPick.step || e->row != sPick.row) && p->rows > 1) {
            len = strlen(what);
            snprintf(what + len, sizeof(what) - len, tr(", row %d of %d"), e->row + 1, p->rows);
        }
        break;
    case PICK_STEP_FORM:
        pos = e->form;
        chara_name(what, sizeof(what), p->nameText, p->formText, p->image);
        cellIdx = e->col + e->row * MCHR_COLS;
        if (p->grid != NULL && cellIdx >= 0 && cellIdx < p->gridCount) {
            cell = &p->grid[cellIdx];
            count = cell->formCount >= 1 && cell->formCount <= 7 ? cell->formCount : 0;
        }
        break;
    case PICK_STEP_CUSTOM:
        pos = e->custom;
        count = p->customCount;
        if (pos == 0) {
            snprintf(what, sizeof(what), "%s", trc("item set", "No items"));
        } else {
            snprintf(what, sizeof(what), tr("Item set %d"), pos);
        }
        break;
    case PICK_STEP_PANEL: /* the item panel: item_panel() reads it */
        sPick.step = p->step;
        return;
    case PICK_STEP_COLOR:
        pos = e->costume;
        count = p->colorCount;
        snprintf(what, sizeof(what), tr("Costume %d"), pos + 1);
        break;
    default: /* the item's help window over the panel (its text is drawn: shown_text) */
        sPick.step = p->step;
        return;
    }
    if (p->step == sPick.step && pos == sPick.pos && e->row == sPick.row && p->image == sPick.image &&
        entrant == sPick.entrant) {
        return;
    }
    add_position(what, sizeof(what), pos, count);
    if (entrant != sPick.entrant && entrants > 1) {
        snprintf(text, sizeof(text), team ? tr("Fighter %d of %d: %s") : tr("Entrant %d of %d: %s"), entrant + 1,
                 entrants, what);
    } else {
        snprintf(text, sizeof(text), "%s", what);
    }
    sPick.step = p->step;
    sPick.pos = pos;
    sPick.row = e->row;
    sPick.image = p->image;
    sPick.entrant = entrant;
    PortA11y_Say(text, follow());
}

/* A one-fighter select opens: its name, and nothing told yet. */
static void pick_open(const char *name) {
    heading(tr(name));
    sPick.step = sPick.pos = sPick.row = sPick.image = sPick.entrant = -1;
}

/* The one-fighter select of the main menu's second item (modes 15, 18, 21, 25 and 29). Quiet once it leaves. */
static void solo_select(void) {
    static int open;
    A11ySoloSel GAME_PTR s = gSoloSel;
    A11yPick p;

    if (s == NULL || !(s->flags & SOLOSEL_STARTED)) {
        open = 0;
        return;
    }
    if (s->flags & SOLOSEL_LEAVING) {
        return;
    }
    if (!open) {
        pick_open("Choose your fighter");
        name_cache_fill(s->nameText, s->formText);
        open = 1;
    }
    p.nameText = s->nameText;
    p.formText = s->formText;
    p.entry = &s->entry;
    p.grid = s->grid;
    p.gridCount = s->gridCount;
    p.image = s->image;
    p.step = s->step;
    p.rows = s->rows;
    p.customCount = s->customCount;
    p.colorCount = s->colorCount;
    fighter_pick(&p, 0, 1, 0);
}

/* The tournament's entrants (mode 34), one after the other. Quiet once it leaves. */
static void entry_select(void) {
    static int open;
    A11yEntrySel GAME_PTR s = gEntrySel;
    A11yPick p;
    int cur = s != NULL ? s->cur : -1;
    int entrants = gProgress != NULL ? ((int GAME_PTR)gProgress)[TOUR_ENTRY_NUM] : ESEL_ENTRIES;

    if (s == NULL || !(s->flags & ESEL_STARTED)) {
        open = 0;
        return;
    }
    if ((s->flags & ESEL_LEAVING) || cur < 0 || cur >= ESEL_ENTRIES || cur >= entrants) {
        /* past the last entrant the cursor rests on an empty entry until the screen leaves */
        return;
    }
    if (!open) {
        pick_open("Tournament entry");
        name_cache_fill(s->nameText, s->formText);
        open = 1;
    }
    p.nameText = s->nameText;
    p.formText = s->formText;
    p.entry = &s->entry[cur];
    p.grid = s->grid;
    p.gridCount = s->gridCount;
    p.image = s->image;
    p.step = s->step;
    p.rows = s->rows;
    p.customCount = s->customCount;
    p.colorCount = s->colorCount;
    fighter_pick(&p, cur, entrants, 0);
}

/* include/menu/menu_m.h: UbTeamSel (src/menu/menu_m_b.c), the team select of the Ultimate Battle's modes (mode 15
   with a team size of 2 or more): one side, up to five fighters, each chosen like in the one-fighter selects (grid,
   form, item set, costume), then the "done" plate. A member (UbMember) has the same first 0x1C bytes as the
   one-fighter selects' entry, and its character at 0x1C. Only what is read is declared, at its offsets. */
typedef struct {
    char unk0[0x14];
    uint32_t GAME_PTR nameText;    /* 0x14: section 28 */
    uint32_t GAME_PTR formText;    /* 0x18: section 29 */
    char unk1C[0x1EC - 0x1C];
    int flags;                     /* 0x1EC: UBSEL_ */
    char unk1F0[0x200 - 0x1F0];
    A11ySelEntry member[5];        /* 0x200: state.team */
    char unk2F0[0x32C - 0x2F0];
    int cur;                       /* 0x32C: state.cur, the member being chosen; 5 on the "done" plate */
    int cost;                      /* 0x330: the DP of the team */
    int memberCount;               /* 0x334 */
    int image;                     /* 0x338: state.chara, the character whose name is shown */
    int step;                      /* 0x33C: state.step, UBTEAM_STEP_ (0..5 as PICK_STEP_, 6 the team's plate) */
    char unk340[0x378 - 0x340];
    int gridCount;                 /* 0x378 */
    A11yChrCell GAME_PTR grid;     /* 0x37C */
    char unk380[0x1AB8 - 0x380];
    int rows;                      /* 0x1AB8 */
    int customCount;               /* 0x1ABC: plateCount */
    int colorCount;                /* 0x1AC0 */
    int teamMax;                   /* 0x1AC4: the fighters the team may have */
    int dpLevel;                   /* 0x1AC8 */
    int dpMax;                     /* 0x1ACC: 10, 15 or 20 */
} A11yUbTeamSel;
LAYOUT_ASSERT(offsetof(A11yUbTeamSel, member) == 0x200 && offsetof(A11yUbTeamSel, cur) == 0x32C, "UbTeamSel");
LAYOUT_ASSERT(offsetof(A11yUbTeamSel, step) == 0x33C && offsetof(A11yUbTeamSel, gridCount) == 0x378, "UbTeamSel");
LAYOUT_ASSERT(offsetof(A11yUbTeamSel, grid) == 0x37C && offsetof(A11yUbTeamSel, rows) == 0x1AB8, "UbTeamSel");
LAYOUT_ASSERT(offsetof(A11yUbTeamSel, teamMax) == 0x1AC4 && offsetof(A11yUbTeamSel, dpMax) == 0x1ACC, "UbTeamSel");
extern A11yUbTeamSel GAME_PTR gUbTeamSel; /* NULL outside the screen */
#define UBSEL_STARTED 2
#define UBSEL_LEAVING 0x10
#define UBSEL_DP 0x20        /* the team has a DP limit */
#define UBTEAM_STEP_TEAM 6
#define UBTEAM_CUR_MENU 5
#define UBTEAM_MEMBERS 5

/* The team chosen so far, once for each change of it: the names, and the DP when there is a limit. */
static void ub_team_list(A11yUbTeamSel GAME_PTR s) {
    static int said = -1;
    char text[A11Y_TEXT], name[96], list[A11Y_TEXT];
    size_t len = 0;
    int i, n = 0, chara, key;

    key = (s->memberCount << 16) ^ (s->cost << 4) ^ (s->step == UBTEAM_STEP_TEAM);
    if (key == said) {
        return;
    }
    said = key;
    list[0] = '\0';
    for (i = 0; i < UBTEAM_MEMBERS && i < s->memberCount; i++) {
        chara = ((int GAME_PTR)&s->member[i])[7]; /* UbMember.chara, 0x1C */
        if (chara < 0 || chara >= MCHR_RANDOM) {
            continue;
        }
        cached_name(name, sizeof(name), chara);
        len += (size_t)snprintf(list + len, sizeof(list) - len, "%s%s", n > 0 ? ", " : "", name);
        if (len >= sizeof(list)) {
            len = sizeof(list) - 1;
        }
        n++;
    }
    if (n == 0) {
        snprintf(text, sizeof(text), "%s", tr("No fighters chosen yet"));
    } else {
        len = (size_t)snprintf(text, sizeof(text), tr("Team: %s"), list);
        if ((s->flags & UBSEL_DP) && len < sizeof(text)) {
            snprintf(text + len, sizeof(text) - len, tr(", DP %d of %d"), s->cost, s->dpMax);
        }
    }
    PortA11y_Say(text, follow());
}

/* The Ultimate Battle's team select, member by member as the one-fighter selects are read; on the "done" plate, the
   team. Quiet once it leaves. */
static void ub_team_select(void) {
    static int open;
    A11yUbTeamSel GAME_PTR s = gUbTeamSel;
    A11yPick p;
    int cur;

    if (s == NULL || !(s->flags & UBSEL_STARTED)) {
        open = 0;
        return;
    }
    if (s->flags & UBSEL_LEAVING) {
        return;
    }
    if (!open) {
        pick_open("Choose your team");
        open = 1;
        name_cache_fill(s->nameText, s->formText);
    }
    cur = s->cur;
    if (cur == UBTEAM_CUR_MENU || s->step == UBTEAM_STEP_TEAM) {
        ub_team_list(s);
        return;
    }
    if (cur < 0 || cur >= UBTEAM_MEMBERS) {
        return;
    }
    p.nameText = s->nameText;
    p.formText = s->formText;
    p.entry = &s->member[cur];
    p.grid = s->grid;
    p.gridCount = s->gridCount;
    p.image = s->image;
    p.step = s->step;
    p.rows = s->rows;
    p.customCount = s->customCount;
    p.colorCount = s->colorCount;
    fighter_pick(&p, cur, s->teamMax, 1);
}

/* include/menu/menu_e.h and menu_f.h: TeamSel (src/menu/menu_e_b.c), the team select of the versus modes. Each side
   fills a list of up to five members, each chosen like in the versus select (grid, form, item set, costume), and
   confirms the list on its last plate; then pad 0 chooses the stage and the music. */
typedef struct {
    int col;          /* 0x00: cursor in the character grid */
    int row;          /* 0x04 */
    int form;         /* 0x08: chip of the form reel */
    int customCol;    /* 0x0C: cursor in the saved custom characters */
    int customRow;    /* 0x10 */
    int plate;        /* 0x14: item set, 0 none */
    int color;        /* 0x18: costume */
    int chara;        /* 0x1C: the chosen character, -1 none yet */
    char unk20[0x30 - 0x20];
} A11yTsMember;       /* include/menu/menu_e.h: TsMember */

typedef struct {
    A11yTsMember member[5]; /* 0x000 */
    char unkF0[0x128 - 0xF0];
    int flags;        /* 0x128: TEAMSEL_SIDE_ */
    int cur;          /* 0x12C: member being chosen; TS_CUR_MENU = on the plate that confirms the team */
    int cost;         /* 0x130: DP total of the team */
    int memberCount;  /* 0x134 */
    int chara;        /* 0x138: character under the cursor, line of the name files */
    int state;        /* 0x13C: TEAMSEL_ST_ */
} A11yTeamSide;       /* include/menu/menu_e.h: TeamSelSide */
LAYOUT_ASSERT(sizeof(A11yTsMember) == 0x30 && offsetof(A11yTeamSide, state) == 0x13C, "TeamSelSide");

typedef struct {
    char unk0[0x28];
    uint32_t GAME_PTR nameText;     /* 0x028: section 43 */
    uint32_t GAME_PTR formText;     /* 0x02C: section 44 */
    char unk30[0x3BC - 0x30];
    int flags;                      /* 0x3BC: TEAMSEL_ */
    char unk3C0[0x8E8 - 0x3C0];
    A11yTeamSide GAME_PTR side[2];  /* 0x8E8 */
    char unk8F0[0x9A4 - 0x8F0];
    A11yCharStage GAME_PTR stage;   /* 0x9A4: TeamSelStage, the versus select's layout; states 9 and 10 */
    char unk9A8[0x9B0 - 0x9A8];
    A11yChrCell GAME_PTR cells[2];  /* 0x9B0: each side's grid */
    int cellCount[2];               /* 0x9B8 */
    char unk9C0[0x3828 - 0x9C0];
    int customCount[2];             /* 0x3828 */
    char unk3830[0x3C20 - 0x3830];
    int rows[2];                    /* 0x3C20: rows of each side's grid */
    int plateCount[2];              /* 0x3C28: item sets offered */
    int colorCount[2];              /* 0x3C30 */
    int players;                    /* 0x3C38: TEAMSEL_PLAYERS_ */
    int battleType;                 /* 0x3C3C: 2 = with a DP limit */
    int dpLevel;                    /* 0x3C40 */
    int dpMax;                      /* 0x3C44: 10, 15 or 20 */
    char unk3C48[0x3C58 - 0x3C48];
    int base;                       /* 0x3C58: the side pad 0 chooses for */
    int GAME_PTR stageIds;          /* 0x3C5C */
    int GAME_PTR bgmIds;            /* 0x3C60 */
    int stageCount;                 /* 0x3C64 */
    int bgmCount;                   /* 0x3C68 */
} A11yTeamSel;
LAYOUT_ASSERT(offsetof(A11yTeamSel, flags) == 0x3BC && offsetof(A11yTeamSel, side) == 0x8E8 &&
               offsetof(A11yTeamSel, stage) == 0x9A4 && offsetof(A11yTeamSel, cells) == 0x9B0, "TeamSel");
LAYOUT_ASSERT(offsetof(A11yTeamSel, customCount) == 0x3828 && offsetof(A11yTeamSel, rows) == 0x3C20 &&
               offsetof(A11yTeamSel, base) == 0x3C58 && offsetof(A11yTeamSel, bgmCount) == 0x3C68, "TeamSel");
extern A11yTeamSel GAME_PTR gTeamSel;
#define TEAMSEL_STARTED 2
#define TEAMSEL_STAGE_PHASE 4
#define TEAMSEL_LEAVING 0x10
#define TEAMSEL_PLAYERS_TWO 1
#define TEAMSEL_DP 2
#define TEAMSEL_SIDE_CUSTOM 0x80
#define TEAMSEL_ST_GRID 0
#define TEAMSEL_ST_FORM 1
#define TEAMSEL_ST_PLATE 2
#define TEAMSEL_ST_PANEL 3
#define TEAMSEL_ST_PANEL_HELP 4
#define TEAMSEL_ST_COLOR 5
#define TEAMSEL_ST_TEAM 6
#define TEAMSEL_ST_CUSTOM 7
#define TEAMSEL_ST_DONE 8
#define TEAMSEL_STAGE_GRID 9
#define TEAMSEL_STAGE_BGM 10
#define TS_MEMBERS 5
#define TS_CUR_MENU 5

/* One side of the team select, as char_side does it for the versus select; in the member list, the member under the
   cursor (or the plate that confirms the team) and, with a DP limit, the team's total. */
static void team_side(A11yTeamSel GAME_PTR ts, int i) {
    static int cur[2] = {-1, -1};
    A11yTeamSide GAME_PTR s = ts->side[i];
    A11yTsMember GAME_PTR mb;
    A11yChrCell GAME_PTR cell;
    char text[A11Y_TEXT], what[A11Y_TEXT];
    int pos = 0, count = 0, cellIdx, newRow, flags, chara;
    size_t len;

    if (ts == NULL) { /* the choice starts (again) */
        cur[0] = cur[1] = -1;
        return;
    }
    if (s == NULL || s->state < TEAMSEL_ST_GRID || s->state > TEAMSEL_ST_DONE || s->cur < 0 || s->cur > TS_CUR_MENU) {
        return;
    }
    mb = &s->member[s->cur < TS_MEMBERS ? s->cur : 0];
    newRow = s->state != sSide[i].state || mb->row != sSide[i].row;
    chara = s->chara;
    what[0] = '\0';
    switch (s->state) {
    case TEAMSEL_ST_GRID:
        pos = mb->col;
        chara_name(what, sizeof(what), ts->nameText, ts->formText, chara);
        if (newRow && ts->rows[i] > 1) {
            len = strlen(what);
            snprintf(what + len, sizeof(what) - len, tr(", row %d of %d"), mb->row + 1,
                     ts->rows[i]);
        }
        break;
    case TEAMSEL_ST_FORM:
        pos = mb->form;
        chara_name(what, sizeof(what), ts->nameText, ts->formText, chara);
        cellIdx = mb->col + mb->row * MCHR_COLS;
        if (!(s->flags & TEAMSEL_SIDE_CUSTOM) && ts->cells[i] != NULL && cellIdx >= 0 && cellIdx < ts->cellCount[i]) {
            cell = &ts->cells[i][cellIdx];
            count = cell->formCount >= 1 && cell->formCount <= 7 ? cell->formCount : 0;
        }
        break;
    case TEAMSEL_ST_PLATE:
        pos = mb->plate;
        count = ts->plateCount[i];
        if (pos == 0) {
            snprintf(what, sizeof(what), "%s", trc("item set", "No items"));
        } else {
            snprintf(what, sizeof(what), tr("Item set %d"), pos);
        }
        break;
    case TEAMSEL_ST_PANEL: /* the item panel: item_panel() reads it */
    case TEAMSEL_ST_PANEL_HELP: /* the item's description window over the panel */
        sSide[i].state = s->state;
        return;
    case TEAMSEL_ST_COLOR:
        pos = mb->color;
        count = ts->colorCount[i];
        snprintf(what, sizeof(what), tr("Costume %d"), pos + 1);
        break;
    case TEAMSEL_ST_TEAM:
        chara = -1;
        if (s->cur == TS_CUR_MENU) {
            snprintf(what, sizeof(what), "%s", tr("Confirm the team"));
            pos = -1;
        } else {
            pos = s->cur;
            count = s->memberCount < TS_MEMBERS ? s->memberCount + 1 : TS_MEMBERS;
            if (s->cur < s->memberCount && mb->chara >= 0) {
                chara = mb->chara;
                len = (size_t)snprintf(what, sizeof(what), tr("Member %d: "), s->cur + 1);
                chara_name(what + len, sizeof(what) - len, ts->nameText, ts->formText, chara);
            } else {
                snprintf(what, sizeof(what), tr("Member %d: empty"), s->cur + 1);
            }
        }
        break;
    case TEAMSEL_ST_CUSTOM:
        pos = mb->customCol + mb->customRow * MCHR_COLS;
        count = ts->customCount[i];
        chara_name(what, sizeof(what), ts->nameText, ts->formText, chara);
        break;
    case TEAMSEL_ST_DONE:
        snprintf(what, sizeof(what), "%s", tr("Team ready"));
        break;
    }
    if (s->state == sSide[i].state && pos == sSide[i].pos && mb->row == sSide[i].row && chara == sSide[i].chara &&
        s->cur == cur[i]) {
        return;
    }
    add_position(what, sizeof(what), pos, count);
    if (s->state == TEAMSEL_ST_TEAM && sSide[i].state != TEAMSEL_ST_TEAM && ts->battleType == TEAMSEL_DP) {
        len = strlen(what);
        snprintf(what + len, sizeof(what) - len, tr(". Team DP: %d of %d"), s->cost,
                 ts->dpMax);
    }
    if (s->state != TEAMSEL_ST_TEAM && s->cur != cur[i] && s->cur < TS_MEMBERS) {
        /* choosing another member: say which */
        snprintf(text, sizeof(text), tr("Member %d: %s"), s->cur + 1, what);
        snprintf(what, sizeof(what), "%s", text);
    }
    sSide[i].state = s->state;
    sSide[i].pos = pos;
    sSide[i].row = mb->row;
    sSide[i].chara = chara;
    cur[i] = s->cur;
    flags = follow();
    if (i != sSideSaid) { /* the other side spoke last: say whose this is, after it */
        snprintf(text, sizeof(text), tr("Team %d: %s"), i + 1, what);
        if (sSideSaid != -1) {
            flags = 0;
        }
    } else {
        snprintf(text, sizeof(text), "%s", what);
    }
    sSideSaid = i;
    PortA11y_Say(text, flags);
}

/* The team select (mode 40 and the others that use it): its name when the cursors light, each side's choice, then
   the stage and music. Quiet once it leaves. */
static void team_select(void) {
    static int open, stage;
    A11yTeamSel GAME_PTR ts = gTeamSel;
    int i, rows;

    if (ts == NULL || !(ts->flags & TEAMSEL_STARTED)) {
        open = 0;
        return;
    }
    if (ts->flags & TEAMSEL_LEAVING) {
        return;
    }
    if (!open) {
        heading(tr("Team select"));
        name_cache_fill(ts->nameText, ts->formText);
        open = 1;
        stage = 0;
        sSideSaid = -1;
        team_side(NULL, 0);
        for (i = 0; i < 2; i++) {
            sSide[i].state = sSide[i].pos = sSide[i].row = sSide[i].chara = -1;
        }
    }
    if (ts->flags & TEAMSEL_STAGE_PHASE) {
        if (!stage) {
            stage = 1;
            stage_pick(NULL, NULL, 0, 0, 0, 0);
        }
        /* rows of six, at least six (menu_e_b.c, the stages the port adds) */
        rows = (ts->stageCount + 5) / 6;
        if (ts->stage != NULL) {
            stage_pick(ts->stage, ts->bgmIds, ts->bgmCount, rows < 6 ? 6 : rows, TEAMSEL_STAGE_GRID,
                       TEAMSEL_STAGE_BGM);
        }
        return;
    }
    if (stage) { /* back from the stage choice to the teams */
        stage = 0;
        for (i = 0; i < 2; i++) {
            sSide[i].state = -1;
        }
    }
    if (ts->players == TEAMSEL_PLAYERS_TWO) {
        team_side(ts, 0);
        team_side(ts, 1);
    } else if (ts->base == 0 || ts->base == 1) { /* one pad chooses both teams, one after the other */
        team_side(ts, ts->base);
    }
}

/* include/menu/menu_za.h: ReplayMenu (src/menu/menu_za_d.c), the replay list of mode 56. It shows one of the seven
   replay files at a time, its number and the two teams as chips; confirm loads it (from the Data Center) or saves
   the last fight into it (after a fight). The card's questions and messages are a Dialog, read by dialog(). */
typedef struct {
    char unk0[0xE8];
    int busy;       /* 0xE8: REPLAY_BUSY_, a card flow running */
    int unkEC;
    int cursor;     /* 0xF0: slot shown, 0..6 */
    int timer;      /* 0xF4 */
    int flags;      /* 0xF8: REPLAY_ */
    int unkFC;
    int mcState;    /* 0x100: not 0 while a card flow runs */
} A11yReplayMenu;
LAYOUT_ASSERT(offsetof(A11yReplayMenu, busy) == 0xE8 && offsetof(A11yReplayMenu, mcState) == 0x100, "ReplayMenu");
extern A11yReplayMenu GAME_PTR gReplayMenu; /* NULL outside the screen */

typedef struct {
    int flags;      /* bit 0: the slot holds a replay */
    int chara[10];  /* two teams of five, REPLAY_NO_CHARA empty */
} A11yReplaySlot;
typedef struct {
    char unk0[0x68C];
    int replayFlags;              /* 0x68C: ZAPROG_REPLAY_SAVE */
    char unk690[0x69C - 0x690];
    A11yReplaySlot replay[7];     /* 0x69C */
} A11yZaProgress;                 /* include/menu/menu_za.h: ZaProgress, the view of gProgress */
LAYOUT_ASSERT(sizeof(A11yReplaySlot) == 0x2C && offsetof(A11yZaProgress, replay) == 0x69C, "ZaProgress");
#define REPLAY_LEAVE 1
#define REPLAY_STARTED 4
#define REPLAY_BUSY_NONE 0
#define REPLAY_SLOTS 7
#define REPLAY_MEMBERS 5
#define REPLAY_NO_CHARA 0xA4
#define ZAPROG_REPLAY_SAVE 1

/* The replay list: whether it loads or saves, then the slot shown and who fought in it, once the card is read and
   again after each card question. */
static void replay_menu(void) {
    static int open, cursor;
    A11yReplayMenu GAME_PTR r = gReplayMenu;
    A11yZaProgress GAME_PTR prog = (A11yZaProgress GAME_PTR)gProgress;
    A11yReplaySlot GAME_PTR slot;
    char text[A11Y_TEXT], name[96];
    int team, i, n, len, chara;

    if (r == NULL || prog == NULL || !(r->flags & REPLAY_STARTED)) {
        open = 0;
        return;
    }
    if (r->flags & REPLAY_LEAVE) {
        return;
    }
    if (!open) {
        heading(prog->replayFlags & ZAPROG_REPLAY_SAVE
                    ? tr("Save replay data")
                    : tr("View replay data"));
        open = 1;
        cursor = -1;
    }
    if (r->busy != REPLAY_BUSY_NONE || r->mcState != 0) {
        cursor = -1; /* the slot is said again once the card is done */
        return;
    }
    if (r->cursor == cursor || r->cursor < 0 || r->cursor >= REPLAY_SLOTS) {
        return;
    }
    cursor = r->cursor;
    slot = &prog->replay[cursor];
    len = snprintf(text, sizeof(text), tr("Replay %d of %d: "), cursor + 1,
                   REPLAY_SLOTS);
    if (!(slot->flags & 1)) {
        snprintf(text + len, sizeof(text) - len, "%s", tr("empty"));
    } else {
        for (team = 0; team < 2; team++) {
            n = 0;
            for (i = 0; i < REPLAY_MEMBERS; i++) {
                chara = slot->chara[team * REPLAY_MEMBERS + i];
                if (chara < 0 || chara >= MCHR_RANDOM) {
                    continue;
                }
                cached_name(name, sizeof(name), chara);
                len += snprintf(text + len, sizeof(text) - len, "%s%s",
                                n > 0 ? ", " : team > 0 ? tr(" versus ") : "", name);
                n++;
                if (len >= (int)sizeof(text)) {
                    len = (int)sizeof(text) - 1;
                }
            }
        }
    }
    PortA11y_Say(text, follow());
}

/* include/menu/menu_h.h: CharRef (src/menu/menu_h_b.c), the character reference of mode 60. A list of the unlocked
   characters; X opens one's page, whose menu has the profile (real text), a voice sample, the guide's comment
   (voiced, with subtitles) and the model viewer. Left and right page through the characters there too. */
typedef struct {
    char unk0[8];
    int chara;        /* 0x08: line of the name, form and profile files */
    int commentLine;
    int commentNum;
} A11yCharRefEntry;   /* 0x14 */
typedef struct {
    char unk0[0x18];
    uint32_t GAME_PTR text[4];          /* 0x18: names, forms, voice labels, profiles */
    char unk28[0x190 - 0x28];
    A11yCharRefEntry entry[161];        /* 0x190: in list order */
    char unkE24[0x15DC - 0xE24];
    int cursor;                         /* 0x15DC: list index of the current character */
    int count;                          /* 0x15E0: listed characters */
    int total;                          /* 0x15E4 */
    int costume;                        /* 0x15E8: for the model viewer */
    char unk15EC[0x15FC - 0x15EC];
    int menuCursor;                     /* 0x15FC: item of the page's menu, 5 while the model is shown */
    char unk1600[0x1628 - 0x1600];
    int state;                          /* 0x1628: CHARREF_ST_ */
} A11yCharRef;
LAYOUT_ASSERT(sizeof(A11yCharRefEntry) == 0x14 && offsetof(A11yCharRef, cursor) == 0x15DC, "CharRef");
LAYOUT_ASSERT(offsetof(A11yCharRef, menuCursor) == 0x15FC && offsetof(A11yCharRef, state) == 0x1628, "CharRef");
extern A11yCharRef GAME_PTR gCharRef; /* NULL outside the screen */
#define CHARREF_CHARA_MAX 161
#define CHARREF_ITEMS 4
#define CHARREF_ST_INTRO 0
#define CHARREF_ST_LIST 1
#define CHARREF_ST_DETAILS 2
#define CHARREF_ST_PROFILE 3
#define CHARREF_ST_VOICE 4
#define CHARREF_ST_COMMENT 5
#define CHARREF_ST_COSTUME 6
#define CHARREF_ST_VIEW 7
#define CHARREF_ST_VIEW_WAIT 8

/* The items of a character's page: pictures (menu_h_b.c, CharRef_StateDetails). Their words are the game's, as the
   port's label catalog has them (port/translations/labels/en.json, "character-reference-normal/0/n"), through the
   reader's lines (which spell out what the pictures shorten: "Introduc. personajes", "Ver mod."); in a language the
   reader has no line for, the menu translation's text, when one in another language than English is on. */
static const char *const kCharRefItems[CHARREF_ITEMS] = {
    "Character Introduction", "Voice Playback", "Chi-Chi's Commentary", "View Model",
};
extern const char *MenuTranslation_Locale(void);      /* gs/menu_translation.c: NULL without a menu translation */
extern const char *MenuTranslation_Text(const char *id);

/* What a character page's item says on screen. */
static const char *char_ref_item(int item) {
    char id[64];
    const char *loc = MenuTranslation_Locale(), *t = tr(kCharRefItems[item]);

    if (t != kCharRefItems[item]) {
        return t; /* (the reader's line, in its language) */
    }
    if (loc != NULL && strcmp(loc, "en") != 0) {
        snprintf(id, sizeof(id), "character-reference-normal/0/%d", item);
        if ((t = MenuTranslation_Text(id)) != NULL && t[0] != '\0') {
            return t;
        }
    }
    return t;
}

/* Says a long text in two pieces if it does not fit one message, cut at a sentence or a word. */
static void say_long(const char *text, int flags) {
    char part[A11Y_TEXT];
    size_t len = strlen(text), cut;

    if (len < sizeof(part)) {
        PortA11y_Say(text, flags);
        return;
    }
    cut = sizeof(part) - 1;
    while (cut > sizeof(part) / 2 && text[cut] != '.' && text[cut] != '\n') {
        cut--;
    }
    if (cut == sizeof(part) / 2) {
        for (cut = sizeof(part) - 1; cut > 0 && text[cut] != ' '; cut--) {
        }
    }
    if (cut == 0) {
        cut = sizeof(part) - 2;
    }
    snprintf(part, sizeof(part), "%.*s", (int)cut + 1, text);
    PortA11y_Say(part, flags);
    PortA11y_Say(text + cut + 1, 0);
}

/* The character reference: the character under the cursor in the list, the item of its page, the profile when it
   opens, the voice's label, the costume of the model viewer. The guide's comment is voiced: not read. */
static void char_ref(void) {
    static int open, state, cursor, item, costume;
    A11yCharRef GAME_PTR c = gCharRef;
    char text[2 * A11Y_TEXT], name[A11Y_TEXT];
    int chara, len;

    if (c == NULL) {
        open = 0;
        return;
    }
    if (c->state < CHARREF_ST_LIST || c->state > CHARREF_ST_VIEW_WAIT || c->count <= 0 ||
        c->count > CHARREF_CHARA_MAX || c->cursor < 0 || c->cursor >= c->count) {
        return; /* the intro, or leaving */
    }
    if (!open) {
        snprintf(text, sizeof(text), tr("Character reference, %d characters"), c->count);
        heading(text);
        open = 1;
        state = cursor = item = costume = -1;
    }
    chara = c->entry[c->cursor].chara;
    switch (c->state) {
    case CHARREF_ST_LIST:
        if (state == CHARREF_ST_LIST && cursor == c->cursor) {
            break;
        }
        chara_name(name, sizeof(name), c->text[0], c->text[1], chara);
        add_position(name, sizeof(name), c->cursor, c->count);
        PortA11y_Say(name, follow());
        break;
    case CHARREF_ST_DETAILS:
        if (c->menuCursor < 0 || c->menuCursor >= CHARREF_ITEMS ||
            (state == CHARREF_ST_DETAILS && cursor == c->cursor && item == c->menuCursor)) {
            break;
        }
        text[0] = '\0';
        if (cursor != c->cursor) { /* opened, or paged to another character */
            chara_name(name, sizeof(name), c->text[0], c->text[1], chara);
            add_position(name, sizeof(name), c->cursor, c->count);
            snprintf(text, sizeof(text), "%s. ", name);
        }
        len = (int)strlen(text);
        snprintf(text + len, sizeof(text) - len, "%s", char_ref_item(c->menuCursor));
        add_position(text, sizeof(text), c->menuCursor, CHARREF_ITEMS);
        PortA11y_Say(text, follow());
        break;
    case CHARREF_ST_PROFILE:
        if (state != CHARREF_ST_PROFILE && text_line(text, sizeof(text), c->text[3], chara * 2 + 1) > 0) {
            say_long(text, follow());
        }
        break;
    case CHARREF_ST_VOICE:
        if (state != CHARREF_ST_VOICE) {
            len = text_line(text, sizeof(text) - 80, c->text[2], chara * 2);
            snprintf(text + len, sizeof(text) - len, tr("%sX plays a line, triangle goes back"),
                     len > 0 ? ". " : "");
            PortA11y_Say(text, follow());
        }
        break;
    case CHARREF_ST_COSTUME:
        if (state != CHARREF_ST_COSTUME || costume != c->costume) {
            snprintf(text, sizeof(text), tr("Costume %d. X shows the model"),
                     c->costume + 1);
            PortA11y_Say(text, follow());
        }
        break;
    case CHARREF_ST_VIEW:
        if (state != CHARREF_ST_VIEW) {
            PortA11y_Say(tr("Model shown. Triangle goes back"), follow());
        }
        break;
    }
    state = c->state;
    cursor = c->cursor;
    item = c->menuCursor;
    costume = c->costume;
}

/* include/menu/menu_v.h: ItemHelp (src/menu/menu_v_c.c), the item details page: the item's name and description
   from its own text. Its owner (the shop) says when it is open and which item it shows. */
typedef struct {
    uint32_t GAME_PTR nameText;   /* 0x00: item names */
    uint32_t GAME_PTR descText;   /* 0x04: item descriptions */
} A11yItemHelp;
extern A11yItemHelp GAME_PTR gItemHelp; /* NULL while no screen has it loaded */

/* Says the details page of item `item` (0-based). */
static void item_help(int item) {
    char text[2 * A11Y_TEXT];
    int len;

    if (gItemHelp == NULL || item < 0 || item >= SAVE_ITEMS) {
        return;
    }
    len = text_line(text, sizeof(text) / 4, gItemHelp->nameText, item);
    if (len > 0) {
        text[len++] = '.';
        text[len++] = ' ';
        text[len] = '\0';
    }
    if (text_line(text + len, sizeof(text) - len, gItemHelp->descText, item) == 0 && len == 0) {
        return;
    }
    say_long(text, follow());
}

/* include/menu/menu_w.h: Shop (src/menu/menu_v_d.c), the item shop of Evolution Z (mode 50). Two plates (buy, the
   collection); each opens a list with four tabs (L1 and R1), the buy list asks for confirmation (buy, cancel,
   details) and shows what was bought. The guides' lines are voiced, with subtitles: not read. */
typedef struct {
    unsigned char type;   /* 0x00: 0..2, the list tab is type + 1 */
    unsigned char unk1;
    unsigned char picture;
    unsigned char slots;
    int price;            /* 0x04 */
    char unk8[0x14 - 8];
    int flags;            /* 0x14: WITEM_ */
    char unk18[0x28 - 0x18];
} A11yShopItem;           /* include/menu/menu_w.h: WItemEntry */
typedef struct {
    int cur[4];           /* 0x0000: cursor of each tab */
    int tab;              /* 0x0010 */
    char unk14[0x20 - 0x14];
    int count[4];         /* 0x0020 */
    int ids[4][350];      /* 0x0030: 0-based items */
    char unk1610[0x1630 - 0x1610];
} A11yShopList;           /* include/menu/menu_w.h: ShopList */
typedef struct {
    char unk0[0x10];
    uint32_t GAME_PTR itemText;   /* 0x0010: item names; line 350 is the name of an item not owned */
    char unk14[0x230 - 0x14];
    int flags;                    /* 0x0230: SHOP_ */
    int cursor[6];                /* 0x0234: by level; [0] the plate, [4] the confirmation row */
    int timer;
    int level;                    /* 0x0250: SHOP_LV_ */
    int seq;                      /* 0x0254: a scripted step, 0 = the pad is read */
    char unk258[0x26C - 0x258];
    int helpItem;                 /* 0x026C: item of the details page */
    int item;                     /* 0x0270: item just bought */
    int total;                    /* 0x0274: collectable items */
    int owned;                    /* 0x0278 */
    int percent;                  /* 0x027C */
    char unk280[4];
    A11yShopList list[2];         /* 0x0284: [0] on sale, [1] every item */
    A11yShopItem GAME_PTR items;  /* 0x2EE4 */
} A11yShop;
LAYOUT_ASSERT(sizeof(A11yShopItem) == 0x28 && offsetof(A11yShopItem, flags) == 0x14 && sizeof(A11yShopList) == 0x1630, "ShopList");
LAYOUT_ASSERT(offsetof(A11yShop, flags) == 0x230 && offsetof(A11yShop, level) == 0x250 &&
               offsetof(A11yShop, list) == 0x284 && offsetof(A11yShop, items) == 0x2EE4, "Shop");
extern A11yShop GAME_PTR gShop; /* NULL outside the screen */
#define SHOP_STARTED 4
#define SHOP_TABS 4
#define SHOP_LV_MENU 0
#define SHOP_LV_BUY 1
#define SHOP_LV_ALL 2
#define SHOP_LV_HELP 3
#define SHOP_LV_CONFIRM 4
#define SHOP_LV_BOUGHT 5
#define WITEM_HIDDEN 5
#define WITEM_SOLD 0x20

static const char *const kShopPlates[2] = {"Buy", "Collection"};
static const char *const kShopConfirm[3] = {"Buy", "Cancel", "Details"};

/* The shop: the plate, then in a list the tab, each item with its price or whether it is owned, the confirmation
   rows, what was bought and the details page. The money and the collection when the menu level comes back. */
static void shop(void) {
    static int open, level, plate, tab, cur, row;
    A11yShop GAME_PTR s = gShop;
    A11yShopList GAME_PTR l;
    A11yShopItem GAME_PTR it;
    char text[A11Y_TEXT], name[256];
    int k, item, owned, len, idx;

    if (s == NULL) {
        open = 0;
        return;
    }
    if (!(s->flags & SHOP_STARTED) || s->seq != 0 || gSaveData == NULL || s->items == NULL) {
        return; /* a scripted step: the guide is talking */
    }
    if (!open) {
        heading(tr("Item shop"));
        open = 1;
        level = plate = tab = cur = row = -1;
    }
    switch (s->level) {
    case SHOP_LV_MENU:
        if (s->cursor[0] < 0 || s->cursor[0] > 1 || (level == SHOP_LV_MENU && plate == s->cursor[0])) {
            break;
        }
        snprintf(text, sizeof(text), "%s", tr(kShopPlates[s->cursor[0]]));
        add_position(text, sizeof(text), s->cursor[0], 2);
        if (level != SHOP_LV_MENU) {
            len = (int)strlen(text);
            snprintf(text + len, sizeof(text) - len,
                     tr(". Money: %d zeni. Collection: %d of %d, %d percent"),
                     gSaveData->money, s->owned, s->total, s->percent);
        }
        PortA11y_Say(text, follow());
        break;
    case SHOP_LV_BUY:
    case SHOP_LV_ALL:
        k = s->level == SHOP_LV_BUY ? 0 : 1;
        l = &s->list[k];
        if (l->tab < 0 || l->tab >= SHOP_TABS || l->count[l->tab] <= 0 || l->count[l->tab] > SAVE_ITEMS) {
            break;
        }
        idx = l->cur[l->tab];
        if (idx < 0 || idx >= l->count[l->tab] || (level == s->level && tab == l->tab && cur == idx)) {
            break;
        }
        item = l->ids[l->tab][idx];
        if (item < 0 || item >= SAVE_ITEMS) {
            break;
        }
        it = &s->items[item];
        owned = gSaveData->item[item] & SAVE_ITEM_OWNED;
        text[0] = '\0';
        if (level != s->level || tab != l->tab) {
            snprintf(text, sizeof(text), tr("Tab %d of %d%s. "), l->tab + 1, SHOP_TABS,
                     l->tab == 0 ? tr(", all") : "");
        }
        len = (int)strlen(text);
        if (k == 1 && !owned) {
            snprintf(text + len, sizeof(text) - len, "%s", tr("Not owned"));
        } else {
            if (text_line(name, sizeof(name), s->itemText, item) == 0) {
                snprintf(name, sizeof(name), tr("Item %d"), item + 1);
            }
            if (k == 1) {
                snprintf(text + len, sizeof(text) - len, "%s", name);
            } else if (owned) {
                snprintf(text + len, sizeof(text) - len, tr("%s, owned"), name);
            } else if (!(it->flags & WITEM_HIDDEN) && (it->flags & WITEM_SOLD)) {
                snprintf(text + len, sizeof(text) - len, tr("%s, %d zeni"), name, it->price);
            } else {
                snprintf(text + len, sizeof(text) - len, "%s", name);
            }
        }
        add_position(text, sizeof(text), idx, l->count[l->tab]);
        PortA11y_Say(text, follow());
        tab = l->tab;
        cur = idx;
        break;
    case SHOP_LV_CONFIRM:
        if (s->cursor[4] < 0 || s->cursor[4] > 2 || (level == SHOP_LV_CONFIRM && row == s->cursor[4])) {
            break;
        }
        text[0] = '\0';
        if (level != SHOP_LV_CONFIRM) {
            l = &s->list[0];
            item = l->tab >= 0 && l->tab < SHOP_TABS && l->cur[l->tab] >= 0 && l->cur[l->tab] < SAVE_ITEMS
                       ? l->ids[l->tab][l->cur[l->tab]]
                       : -1;
            if (item >= 0 && item < SAVE_ITEMS && text_line(name, sizeof(name), s->itemText, item) > 0) {
                snprintf(text, sizeof(text), tr("Buy %s for %d zeni? You have %d. "),
                         name, s->items[item].price, gSaveData->money);
            }
        }
        len = (int)strlen(text);
        snprintf(text + len, sizeof(text) - len, "%s", tr(kShopConfirm[s->cursor[4]]));
        add_position(text, sizeof(text), s->cursor[4], 3);
        PortA11y_Say(text, follow());
        row = s->cursor[4];
        break;
    case SHOP_LV_BOUGHT:
        if (level != SHOP_LV_BOUGHT && s->item >= 0 && s->item < SAVE_ITEMS) {
            if (text_line(name, sizeof(name), s->itemText, s->item) == 0) {
                snprintf(name, sizeof(name), tr("Item %d"), s->item + 1);
            }
            snprintf(text, sizeof(text), tr("Bought %s. %d zeni left. X to go on"),
                     name, gSaveData->money);
            PortA11y_Say(text, follow());
        }
        break;
    case SHOP_LV_HELP:
        if (level != SHOP_LV_HELP) {
            item_help(s->helpItem);
        }
        break;
    }
    if (s->level != SHOP_LV_CONFIRM) {
        row = -1;
    }
    plate = s->cursor[0];
    level = s->level;
}

/* The label of value `v` of the duel setting in row `row`, NULL when out of range. */
static const char *duel_value(int row, int v) {
    switch (row) {
    case 0:
        return v >= 0 && v < 5 ? tr(kDuelTime[v]) : NULL;
    case 1:
        return v >= 0 && v < 5 ? tr(kDuelCpu[v]) : NULL;
    case 2:
        return v >= 0 && v < 7 ? tr(kDuelReferee[v]) : NULL;
    case 3: /* one value per side */
    case 4:
        return (v & ~1) == 0 ? tr(kYesNo[v]) : NULL;
    }
    return NULL;
}

/* A row of the duel settings as the list shows it: the name and the saved value (one per side in row 3). */
static void duel_setting(char *out, int cap, int row) {
    const char *a, *b;
    size_t len;

    snprintf(out, cap, "%s", tr(kDuelSettings[row]));
    len = strlen(out);
    if (gSaveData == NULL || row >= 5) {
        return;
    }
    if (row == 3) {
        a = duel_value(3, gSaveData->rule[3]);
        b = duel_value(3, gSaveData->rule[4]);
        if (a != NULL && b != NULL) {
            snprintf(out + len, cap - len, tr(": 1P %s, 2P %s"), a, b);
        }
    } else if ((a = duel_value(row, gSaveData->rule[row == 4 ? 5 : row])) != NULL) {
        snprintf(out + len, cap - len, ": %s", a);
    }
}

/* The duel menu: its name when the cursor lights, then the plate under the cursor of the level in use; in the
   settings each row with its saved value, then the value list. Quiet once a battle is chosen, and while the
   "restore the defaults?" question runs (dialog() reads it). */
static void duel_menu(void) {
    static int open, level;
    static char said[256];
    A11yDuelMenu GAME_PTR m = gDuelMenu;
    char text[256];
    const char *label = NULL;
    int lv, cur, count = 0;

    if (m == NULL || !(m->flags & DUELMENU_STARTED)) {
        open = 0;
        return;
    }
    if ((m->flags & (DUELMENU_CHOSEN | DUELMENU_LEAVING)) || m->startState != 0 || m->resetState != 0) {
        said[0] = '\0'; /* the row is said again when the question closes */
        return;
    }
    lv = m->level;
    if (lv < DUEL_LEVEL_TOP || lv > DUEL_LEVEL_VALUE) {
        return;
    }
    if (!open) {
        heading(trc("screen", "Duel"));
        open = 1;
        level = lv;
        said[0] = '\0';
    }
    if (lv == DUEL_LEVEL_SETTING && level == DUEL_LEVEL_TOP) {
        heading(tr(kDuelTop[3]));
    }
    level = lv;
    text[0] = '\0';
    cur = m->sel[lv];
    switch (lv) {
    case DUEL_LEVEL_TOP:
        count = 4;
        label = cur >= 0 && cur < count ? tr(kDuelTop[cur]) : NULL;
        break;
    case DUEL_LEVEL_TYPE:
        count = 3;
        label = cur >= 0 && cur < count ? tr(kDuelType[cur]) : NULL;
        break;
    case DUEL_LEVEL_DP:
        count = 3;
        label = cur >= 0 && cur < count ? tr(kDuelDp[cur]) : NULL;
        break;
    case DUEL_LEVEL_SETTING:
        count = DUEL_SETTINGS;
        if (cur >= 0 && cur < count) {
            duel_setting(text, sizeof(text), cur);
        }
        break;
    case DUEL_LEVEL_VALUE:
        if ((m->column & ~1) != 0 || m->valueCount < 1 || m->valueCount > 7) {
            return;
        }
        cur = m->value[m->column];
        count = m->valueCount;
        label = duel_value(m->sel[DUEL_LEVEL_SETTING], cur);
        if (label != NULL && m->sel[DUEL_LEVEL_SETTING] == 3) {
            snprintf(text, sizeof(text), tr("%dP: %s"), m->column + 1, label);
        }
        break;
    }
    if (label != NULL && text[0] == '\0') {
        snprintf(text, sizeof(text), "%s", label);
    }
    if (text[0] == '\0') {
        return;
    }
    add_position(text, sizeof(text), cur, count);
    if (strcmp(text, said) != 0) {
        snprintf(said, sizeof(said), "%s", text);
        PortA11y_Say(text, follow());
    }
}

/* ---- the options screen ---- */

/* include/menu/menu_x.h: Option (src/menu/menu_x_c.c, Option_Input), mode 62. The rows, the choices and the
   volumes are pictures; the guide's line under each row says what it does, not its name or value. */
typedef struct {
    char unk0[0x10];
    uint32_t flags;          /* 0x010: flash[0].flags, OPTION_PAD: the screen takes input */
    char unk14[0xF0];
    int cursor;              /* 0x104: OPT_ the row under the cursor */
    int state;               /* 0x108: OPT_; equal to a row number, that row is open */
    char unk10C[4];
    int bgmVolume;           /* 0x110: the volumes when their window opened or X was last pressed in it */
    int seVolume;            /* 0x114 */
    int bgmCursor;           /* 0x118: the sound test's row */
    char unk11C[0xC];
    int value;               /* 0x128: a two-way choice's column, the volume row (0 music, 1 effects), the player */
    char unk12C[0xC];
    int pad;                 /* 0x138: the controller page's player */
    char unk13C[0x10];
    int type;                /* 0x14C: the screen type shown, 0..2 */
    char unk150[0x38];
    int mcBusy;              /* 0x188: a memory card flow runs; dialog() reads it */
    char unk18C[0x10];
    int GAME_PTR bgmIds;     /* 0x19C: the sound test's list (values: kSongNames) */
    int bgmCount;            /* 0x1A0 */
} A11yOption;
LAYOUT_ASSERT(offsetof(A11yOption, cursor) == 0x104 && offsetof(A11yOption, value) == 0x128 &&
                   offsetof(A11yOption, type) == 0x14C && offsetof(A11yOption, bgmCount) == 0x1A0,
               "Option");
extern A11yOption GAME_PTR gOption; /* NULL outside the screen */
#define OPTION_PAD 2 /* MFLASH_PAD */
#define OPT_ST_TOP 0
#define OPT_ITEM_SAVE 1
#define OPT_ITEM_SCREEN 2
#define OPT_ITEM_SOUND 3
#define OPT_ITEM_CTRL 4
#define OPT_ITEM_TYPE 7
#define OPT_ITEM_SCR2 8
#define OPT_ITEM_POSITION 9
#define OPT_ITEM_STEREO 12
#define OPT_ITEM_VOLUME 13
#define OPT_ITEM_BGM 14
#define OPT_ITEM_VOICE 15
#define OPT_ITEM_KEYS 17
#define OPT_ITEM_VIB 18
#define OPT_ST_VIB_EDIT 20
#define OPT_ST_KEYS_PAD 21
#define OPT_ITEMS 20

/* By OPT_ number; NULL: not a row. The three pages start at 7, 12 and 17. */
static const char *const kOptionRows[OPT_ITEMS] = {
    NULL, "Save / Load", "Screen", "Sound", "Controller", "Exit", NULL, "Screen type", "Screen setting 2",
    "Screen position", "Default", NULL, "Stereo / Mono", "Volume", "Sound test", "Voices", "Default",
    "Button setup", "Vibration", "Default",
};
static const char *const kOptionSave[2] = {"Save", "Load"};
static const char *const kOptionScreenType[3] = {"Type 1", "Type 2", "Type 3"};
static const char *const kOptionScreen2[2] = {"Choice 1", "Choice 2"};
static const char *const kOptionStereo[2] = {"Stereo", "Mono"};
static const char *const kOptionVoice[2] = {"English", "Japanese"};
static const char *const kOptionOnOff[2] = {"Off", "On"};
static const char *const kOptionKeys[2] = {"default buttons", "own buttons, X edits them"};

/* The first row of a row's page and how many rows it has. */
static int option_page(int row, int *count) {
    if (row >= 1 && row <= 5) {
        *count = 5;
        return 1;
    }
    if (row >= 7 && row <= 10) {
        *count = 4;
        return 7;
    }
    if (row >= 12 && row <= 16) {
        *count = 5;
        return 12;
    }
    if (row >= 17 && row <= 19) {
        *count = 3;
        return 17;
    }
    return -1;
}

/* A row's setting as the save has it, after its name (": Stereo"): the ones the save keeps where it is known. */
static void option_value(char *text, int cap, int row) {
    size_t n = strlen(text);

    if (gSaveData == NULL || n >= (size_t)cap) {
        return;
    }
    switch (row) {
    case OPT_ITEM_STEREO:
        if ((gSaveData->soundMode & ~1) == 0) {
            snprintf(text + n, cap - n, ": %s", tr(kOptionStereo[gSaveData->soundMode]));
        }
        break;
    case OPT_ITEM_VOLUME:
        snprintf(text + n, cap - n, tr(": music %d, effects %d, of 9"), gSaveData->bgmVolume, gSaveData->seVolume);
        break;
    case OPT_ITEM_VOICE: /* (Option_Input: the first choice, English, sets the flag) */
        snprintf(text + n, cap - n, ": %s", tr(kOptionVoice[(gSaveData->optFlags & 1) ? 0 : 1]));
        break;
    case OPT_ITEM_POSITION:
        snprintf(text + n, cap - n, tr(": horizontal %d, vertical %d"), gSaveData->screenX, gSaveData->screenY);
        break;
    }
}

/* What the open row shows: the choice under the cursor, the volume being moved, the song under the cursor.
   Empty for what other readers say (the reset questions, the memory card) and for the screen position. */
static void option_open(char *text, int cap, A11yOption GAME_PTR o) {
    int v = o->value, two = (v & ~1) == 0;

    text[0] = '\0';
    switch (o->state) {
    case OPT_ITEM_SAVE:
        if (two) {
            snprintf(text, cap, "%s", tr(kOptionSave[v]));
            add_position(text, cap, v, 2);
        }
        break;
    case OPT_ITEM_TYPE:
        if (o->type >= 0 && o->type < 3) {
            snprintf(text, cap, "%s", tr(kOptionScreenType[o->type]));
            add_position(text, cap, o->type, 3);
        }
        break;
    case OPT_ITEM_SCR2:
        if (two) {
            snprintf(text, cap, "%s", tr(kOptionScreen2[v]));
            add_position(text, cap, v, 2);
        }
        break;
    case OPT_ITEM_STEREO:
        if (two) {
            snprintf(text, cap, "%s", tr(kOptionStereo[v]));
            add_position(text, cap, v, 2);
        }
        break;
    case OPT_ITEM_VOLUME:
        if (two && gSaveData != NULL) {
            /* 0..9, and the game wraps from 9 to 0 (Option_Input, src/menu/menu_x_c.c:646): the top is said */
            snprintf(text, cap, tr("%s, %d of 9"),
                     v ? tr("Effects") : tr("Music"),
                     v ? gSaveData->seVolume : gSaveData->bgmVolume);
        }
        break;
    case OPT_ITEM_BGM:
        if (o->bgmIds != NULL && o->bgmCount > 0 && o->bgmCount <= 64 && o->bgmCursor >= 0 && o->bgmCursor < o->bgmCount) {
            snprintf(text, cap, "%s", song_name(o->bgmIds[o->bgmCursor]));
            add_position(text, cap, o->bgmCursor, o->bgmCount);
        }
        break;
    case OPT_ITEM_VOICE:
        if (two) {
            snprintf(text, cap, "%s", tr(kOptionVoice[v]));
            add_position(text, cap, v, 2);
        }
        break;
    case OPT_ITEM_KEYS:
    case OPT_ITEM_VIB:
        if (two) {
            snprintf(text, cap, tr("Player %d"), v + 1);
            add_position(text, cap, v, 2);
        }
        break;
    case OPT_ST_KEYS_PAD: /* 0 the default buttons, 1 the player's own, which X opens to edit (Option_Input) */
        if (two && (o->pad & ~1) == 0) {
            snprintf(text, cap, tr("Player %d: %s"), o->pad + 1, tr(kOptionKeys[v]));
        }
        break;
    case OPT_ITEM_POSITION: /* left and right, up and down move the picture; X keeps it, triangle puts it back */
        if (gSaveData != NULL) {
            snprintf(text, cap, tr("Horizontal %d, vertical %d"), gSaveData->screenX, gSaveData->screenY);
        }
        break;
    case OPT_ST_VIB_EDIT:
        if (two && (o->pad & ~1) == 0) {
            snprintf(text, cap, tr("Player %d, vibration: %s"), o->pad + 1,
                     tr(kOptionOnOff[v]));
        }
        break;
    }
}

/* The options screen: its name, then on each page the row under the cursor; an open row says its choice, the
   volume window its number. X keeps a volume and leaves the window open; triangle leaves and puts back the last
   kept volumes (Option_Input, case OPT_ITEM_VOLUME), so that is said: once the first time the window opens, and
   when leaving drops a change. */
static void options(void) {
    static int open, page, volume, hinted, kept[2], shown[2];
    static char said[256];
    A11yOption GAME_PTR o = gOption;
    char text[256];
    int first, count, st;

    if (o == NULL || !(o->flags & OPTION_PAD)) {
        open = 0;
        return;
    }
    if (!open) {
        heading(tr("Options"));
        open = 1;
        page = 1;
        volume = 0;
        said[0] = '\0';
    }
    if (o->mcBusy) {
        said[0] = '\0'; /* the row is said again when the memory card closes */
        return;
    }
    st = o->state;
    if (volume && st != OPT_ITEM_VOLUME) {
        volume = 0;
        if (shown[0] != kept[0] || shown[1] != kept[1]) {
            heading(tr("Volume change dropped, it was not kept with X"));
        }
    }
    text[0] = '\0';
    if (st == OPT_ST_TOP || st == OPT_ITEM_SCREEN || st == OPT_ITEM_SOUND || st == OPT_ITEM_CTRL) {
        first = option_page(o->cursor, &count);
        if (first < 0 || o->cursor >= OPT_ITEMS || kOptionRows[o->cursor] == NULL) {
            return;
        }
        if (first != page) {
            heading(first == 1 ? tr("Options") : tr(kOptionRows[st]));
            page = first;
        }
        snprintf(text, sizeof(text), "%s", tr(kOptionRows[o->cursor]));
        option_value(text, sizeof(text), o->cursor);
        add_position(text, sizeof(text), o->cursor - first, count);
    } else {
        if (st == OPT_ITEM_VOLUME) {
            if (!volume) {
                volume = 1;
                kept[0] = o->bgmVolume;
                kept[1] = o->seVolume;
                if (!hinted) {
                    hinted = 1;
                    heading(tr("Volume. Left and right change it, X keeps it, triangle leaves and undoes what was not kept"));
                }
            } else if (o->bgmVolume != kept[0] || o->seVolume != kept[1]) {
                kept[0] = o->bgmVolume;
                kept[1] = o->seVolume;
                PortA11y_Say(tr("Kept"), A11Y_INTERRUPT);
            }
            if (gSaveData != NULL) {
                shown[0] = gSaveData->bgmVolume;
                shown[1] = gSaveData->seVolume;
            }
        }
        option_open(text, sizeof(text), o);
        if (text[0] == '\0') {
            said[0] = '\0'; /* the row is said again when the question or the screen position closes */
        }
    }
    if (text[0] != '\0' && strcmp(text, said) != 0) {
        snprintf(said, sizeof(said), "%s", text);
        PortA11y_Say(text, follow());
    }
}

/* ---- the battle's pause and result menus ---- */

/* include/battle/hud_0.h: BtlMenuItem, BtlMenu and BtlMenuWork (src/battle/hud_0_b.c, the menu engine), only what
   is read. */
typedef struct {
    int16_t text[2];      /* 0x00: text number per controller port (entry n + 8 of the battle's text table); negative:
                             a picture */
    char unk4[4];
    void GAME_PTR sub;    /* 0x08: menu opened by confirm */
    char unkC[8];
    int type;             /* 0x14 */
    char unk18[4];
    int disabled;         /* 0x1C: the cursor steps over it (the menus' first item, their title) */
    char unk20[0x10];
} A11yBtlMenuItem;
LAYOUT_ASSERT(sizeof(A11yBtlMenuItem) == 0x30, "BtlMenuItem");
typedef struct {
    A11yBtlMenuItem GAME_PTR items; /* 0x00 */
    int count;                      /* 0x04 */
    char unk8[0xC];
    int open;                       /* 0x14: index of the item whose sub menu is open, -1 none */
    int cursor;                     /* 0x18 */
    int state;                      /* 0x1C */
} A11yBtlMenu;
LAYOUT_ASSERT(sizeof(A11yBtlMenu) == 0x20, "BtlMenu");
typedef struct {
    char unk0[8];
    int active;              /* 0x08: the menu is shown */
    int pad;                 /* 0x0C: controller port that owns it (-1: nobody) */
    char unk10[4];
    A11yBtlMenu GAME_PTR top; /* 0x14: the tree being shown */
} A11yBtlMenuWork;
LAYOUT_ASSERT(sizeof(A11yBtlMenuWork) == 0x18, "BtlMenuWork");
extern A11yBtlMenuWork GAME_PTR gBtlMenu; /* NULL outside a battle */
extern int gPauseMenuWhich;              /* src/battle/hud_0.c: 0 the pause menu, 1 the result menu */
#define BTL_MENU_ITEM_SKILLS 3   /* as the first item: the page is the skill list */
#define BTL_MENU_ITEM_CONTROLS 4 /* as the first item: the page is the controls */
#define BTL_MENU_STATE_ACTIVE 4

/* include/sys/common.h: CommonRes; in a battle, 0x28 is its common file, whose offset table holds the menus' text
   (src/battle/hud_0_b.c, BtlMenu_GetText). */
extern struct { char unk0[0x28]; uint32_t GAME_PTR battle; } GAME_PTR gCommonRes;

/* include/battle/battle.h: BattleWork, its flags and `running` (see battle_watch below). */
extern struct { char unk0[0x19F0]; uint64_t flags; int running; } gBattleWork;
#define BATTLE_FLAG_PAUSE_MENU 0x4000 /* the pause menu is open */

/* gs/net.c: 1 in an online match, and which player this copy plays there. src/battle/hud_e_d.c: the port whose
   player opened the pause menu (it only reads). */
extern int Port_NetActive(void), Port_NetMe(void);
extern int BtlPause_GetMenuPad(void);

/* The menu of the battle's tree that takes input (the deepest one open), or NULL when none is shown. Online the
   pause menu belongs to the player who opened it: the fight goes on under it and it is not drawn on the other
   screen (src/battle/hud_0.c, PauseMenu_Draw), so there it is not a menu for this player either: it is not read
   and the gauges and the cues go on. The menu after the fight is both players'. */
static A11yBtlMenu GAME_PTR btl_menu_shown(void) {
    A11yBtlMenuWork GAME_PTR w = gBtlMenu;
    A11yBtlMenu GAME_PTR m;
    int depth;

    if (w == NULL || !w->active || w->top == NULL) {
        return NULL;
    }
    if (Port_NetActive() && gPauseMenuWhich == 0 && (gBattleWork.flags & BATTLE_FLAG_PAUSE_MENU) &&
        BtlPause_GetMenuPad() != Port_NetMe()) {
        return NULL;
    }
    m = w->top;
    for (depth = 0; depth < 8 && m->open >= 0 && m->open < m->count && m->items[m->open].sub != NULL; depth++) {
        m = (A11yBtlMenu GAME_PTR)m->items[m->open].sub;
    }
    return m->count > 0 && m->count < 64 ? m : NULL;
}

/* 1: the menu is the skill list or the controls page, which are not a list of items (left to shown_text). */
static int btl_menu_page(A11yBtlMenu GAME_PTR m) {
    return m->items[0].type == BTL_MENU_ITEM_SKILLS || m->items[0].type == BTL_MENU_ITEM_CONTROLS;
}

/* Item i's text, as the engine draws it for the menu's owner. */
static void btl_menu_item(char *out, int cap, A11yBtlMenu GAME_PTR m, int i) {
    uint32_t GAME_PTR file = gCommonRes != NULL ? gCommonRes->battle : NULL;
    uint32_t ofs;
    int pad = gBtlMenu->pad < 0 || gBtlMenu->pad > 1 ? 0 : gBtlMenu->pad, n = m->items[i].text[pad];

    out[0] = '\0';
    if (file != NULL && n >= 0 && n < 0x1000) {
        ofs = file[n + 8] >> 2 << 2;
        if (ofs != 0 && ofs < 0x200000) {
            const uint16_t *str = (const uint16_t *)(uint16_t GAME_PTR)((uint8_t GAME_PTR)file + ofs);
            const uint16_t *shown = UiText_TranslateString(str); /* (as Font_Print does: col_c.c) */

            PortA11y_Utf8(out, cap, shown != NULL ? shown : str);
        }
    }
    if (out[0] == '\0') {
        snprintf(out, cap, trc("menu", "Item %d"), i + 1);
    }
}

/* include/battle/btl_seq.h: BtlTextWork, the skill list's state behind gBtlMenu (the same block as BtlMenuWork), and
   its script (src/battle/btl_seq.c): a UTF-16 text of lines (ended by 10 or 13), each with two characters at the start
   whose second is a mask digit, perhaps "&ddd" after them, then a tag: '$n' a page's title (page n), '*abc' an entry
   (its three icon digits, then its name), '%0' and '%1' the detail lines of an entry, '#' its note, '@' the end. */
typedef struct {
    int pages;       /* 0x00 */
    int count[10];   /* 0x04: entries on each page */
    int page;        /* 0x2C */
    int scroll[10];  /* 0x30 */
    int cursor[10];  /* 0x58: the entry under the cursor on each page */
} A11yTextList;
LAYOUT_ASSERT(sizeof(A11yTextList) == 0x80, "BtlTextList");
typedef struct {
    char unk0[0xC];
    int side;                  /* 0x0C: which list is shown */
    int mask;                  /* 0x10: bit number tested against a line's mask digit */
    char unk14[4];
    uint16_t GAME_PTR text;    /* 0x18: the script of the owner's fighter */
    char unk1C[4];
    A11yTextList list[2];      /* 0x20 */
} A11ySkillWork;
LAYOUT_ASSERT(offsetof(A11ySkillWork, text) == 0x18 && offsetof(A11ySkillWork, list) == 0x20, "BtlTextWork");

static int sBlank; /* blanks counted since the speaker is on (defined with the voices, below) */
#define SKILL_FIRST_WAIT 12 /* blanks between the list's name and its first entry */

/* 1: the menu shown is the skill list's page with its menu active (said by skill_list, not by shown_text). */
static int skill_page_shown(void) {
    A11yBtlMenu GAME_PTR m = btl_menu_shown();

    return m != NULL && m->items[0].type == BTL_MENU_ITEM_SKILLS && m->state == BTL_MENU_STATE_ACTIVE;
}

/* The mask digit of a line, as BtlText_CheckLineMask reads it: 1 when the line is shown for this list. */
static int skill_line_shown(const uint16_t GAME_PTR p, int bit) {
    int mask;

    switch (p[1]) {
    case 'F': mask = 0xF; break;
    case '1': mask = 1; break;
    case '2': mask = 2; break;
    case '4': mask = 4; break;
    case '8': mask = 8; break;
    case 'E': mask = 0xE; break;
    case 'D': mask = 0xD; break;
    case 'B': mask = 0xB; break;
    case '7': mask = 7; break;
    default: mask = 0; break;
    }
    return bit >= 0 && bit < 32 && ((mask >> bit) & 1);
}

/* One line of the script from `s` to its end, as UTF-8 into out (the font's own marks, in the private use area, left
   out); 0 when there is nothing to say. */
static int skill_text(char *out, int cap, const uint16_t GAME_PTR s) {
    uint16_t buf[512];
    const uint16_t *shown = UiText_TranslateString((const uint16_t *)s); /* as Font_PrintAt draws it (col_c.c) */
    int i, n = 0;

    if (shown != NULL) {
        s = (const uint16_t GAME_PTR)shown;
    }
    for (i = 0; s[i] != 0 && s[i] != '\n' && s[i] != '\r' && n < 511; i++) {
        if (s[i] < 0xE000 || s[i] >= 0xF900) {
            buf[n++] = s[i];
        }
    }
    buf[n] = 0;
    out[0] = '\0';
    return PortA11y_Utf8(out, cap, buf);
}

static const uint16_t GAME_PTR skill_next(const uint16_t GAME_PTR p) {
    while (*p != 0) {
        if (*p == '\n' || *p == '\r') {
            return p + 1;
        }
        p++;
    }
    return p;
}

/* The skill list, as the cursor moves: when it opens, its name; for a page, its number and title; for an entry, its
   name and place in the page, then the detail lines and the note the game draws under it. Up and down say the next
   entry, left and right the next page and the entry the cursor was on there. */
static void skill_list(A11yBtlMenu GAME_PTR m) {
    static A11yBtlMenu GAME_PTR lastMenu;
    static int lastPage = -1, lastCursor = -1, openBlank;
    A11ySkillWork GAME_PTR w = (A11ySkillWork GAME_PTR)gBtlMenu;
    const uint16_t GAME_PTR p = w->text;
    int side = w->side < 0 || w->side > 1 ? 0 : w->side;
    A11yTextList GAME_PTR l = &w->list[side];
    int page = l->page, cursor, pg = -1, entry = 0, details = 0, count, go = 1;
    char text[A11Y_TEXT], title[160], name[256], line[256];
    size_t len;

    if (m != lastMenu) {
        lastMenu = m;
        lastPage = lastCursor = -1;
        openBlank = sBlank;
        heading(tr("Skill list"));
    }
    if (sBlank - openBlank < SKILL_FIRST_WAIT) {
        return; /* (the entry under the cursor is said a moment after the name, not in the same blank) */
    }
    if (p == NULL || page < 0 || page > 9) {
        return;
    }
    cursor = l->cursor[page];
    if (page == lastPage && cursor == lastCursor) {
        return;
    }
    title[0] = name[0] = '\0';
    text[0] = '\0';
    len = 0;
    for (p++; go && *p != 0;) {
        if (!skill_line_shown(p, w->mask)) {
            p = skill_next(p);
            continue;
        }
        p += 2;
        if (p[0] == '&') {
            p += 4;
        }
        switch (p[0]) {
        case '$':
            pg = p[1] - '0';
            entry = -1;
            if (pg == page) {
                skill_text(title, sizeof(title), p + 2);
            }
            break;
        case '*':
            entry++;
            if (pg == page && entry == cursor) {
                skill_text(name, sizeof(name), p + 4);
            }
            break;
        case '%':
            if (pg == page && entry == cursor && (p[1] == '0' || p[1] == '1') &&
                skill_text(line, sizeof(line), p + 2) > 0 && len + strlen(line) + 3 < sizeof(text)) {
                len += (size_t)snprintf(text + len, sizeof(text) - len, "%s%s", len > 0 ? ". " : "", line);
                details++;
            }
            break;
        case '#':
            if (pg == page && entry == cursor && skill_text(line, sizeof(line), p + 1) > 0 &&
                len + strlen(line) + 3 < sizeof(text)) {
                len += (size_t)snprintf(text + len, sizeof(text) - len, "%s%s", len > 0 ? ". " : "", line);
                details++;
            }
            break;
        case '@':
            go = 0;
            break;
        }
        p = skill_next(p);
    }
    count = l->count[page];
    if (name[0] == '\0') {
        snprintf(name, sizeof(name), trc("menu", "Item %d"), cursor + 1);
    }
    add_position(name, sizeof(name), cursor, count);
    {
        char out[A11Y_TEXT];
        size_t n = 0;

        if (page != lastPage && l->pages > 1) {
            n += (size_t)snprintf(out + n, sizeof(out) - n, tr("Page %d of %d, %s. "), page + 1, l->pages, title);
        }
        n += (size_t)snprintf(out + n, sizeof(out) - n, "%s", name);
        if (details > 0 && n < sizeof(out)) {
            snprintf(out + n, sizeof(out) - n, ". %s", text);
        }
        PortA11y_Say(out, follow());
    }
    lastPage = page;
    lastCursor = cursor;
}

/* The pause menu and the menu after a fight: its name when it opens, then the item under the cursor, one at a time
   (the engine draws the whole list at once, which the text reader would say as one message). */
static void btl_menu(void) {
    static A11yBtlMenu GAME_PTR said; /* the menu last spoken for */
    static int saidCursor, named;
    A11yBtlMenu GAME_PTR m = btl_menu_shown();
    char text[256];
    int i, pos = 0, count = 0;

    if (m == NULL) {
        said = NULL;
        named = 0;
        return;
    }
    if (btl_menu_page(m)) {
        if (skill_page_shown()) {
            skill_list(m);
        }
        said = m; /* (back from it, the item is said again) */
        return;
    }
    if (m->state != BTL_MENU_STATE_ACTIVE || m->cursor < 0 || m->cursor >= m->count) {
        return;
    }
    if (!named) {
        heading(gPauseMenuWhich ? tr("Fight over") : tr("Pause"));
        named = 1;
    }
    if (m != said || m->cursor != saidCursor) {
        for (i = 0; i < m->count; i++) { /* (counted among the items the cursor stops on) */
            if (!m->items[i].disabled) {
                pos += i < m->cursor;
                count++;
            }
        }
        btl_menu_item(text, sizeof(text), m, m->cursor);
        say_item(text, pos, count, follow());
        said = m;
        saidCursor = m->cursor;
    }
}

/* ---- the voices, and the text on screens without a reader of their own ---- */

/* include/battle/battle.h: BattleWork; `running` is set to 1 at Battle_Main's entry and to 0 at its exit
   (src/battle/battle.c), but it does not stay 1 in between in every mode: a battle that a script sets up (the
   story's) has the whole work zeroed a few blanks in, while the battle still loads (BtlScriptCmd_SetRule ->
   Battle_ClearWork, src/battle/btl_script_cmd.c). The fighters' roster and the battle's sequence are there from
   Battle_Init, after the loading, to Battle_Term in every mode, and NULL outside (src/battle/btl_char_mgr.c:
   BtlChar_AllocAll / BtlChar_FreeAll; src/battle/btl_seq.c: BtlSeq_Init / BtlSeq_Term). Only compared with NULL
   here. */
extern void GAME_PTR gBtlChars;
extern void GAME_PTR gBtlSeq;

static int sInBattle;   /* the game is in Battle_Main, as far as it can be told (battle_watch) */
static int sRosterSeen; /* this battle has had its roster */

/* Once per blank: whether the game is in a battle, from Battle_Main's entry (the loading before the fight too) to
   its end. It starts with `running` (or the roster); from there `running` is not asked again until the roster has
   come, and it is over when the roster is gone and `running` is 0, which is Battle_Main's exit, or the freeing of
   the fighters at the start of Battle_Term where a script had zeroed `running`. */
static void battle_watch(void) {
    int running = gBattleWork.running != 0, roster = gBtlChars != NULL;

    if (!sInBattle) {
        sInBattle = running || roster;
        sRosterSeen = roster;
    } else if (roster) {
        sRosterSeen = 1;
    } else if (sRosterSeen && !running) {
        sInBattle = 0;
    }
}

static int in_battle(void) {
    return sInBattle;
}

/* include/battle/hud_a.h: Hud, only its visibility bits. The fight shows the gauges from its "ready" state to the
   finish (src/battle/btl_seq.c, BtlSeqReady_Enter and the finish's Hud_ShowGauges(0)). */
typedef struct {
    char unk0[0x30];
    uint32_t flags; /* 0x30: HUD_SHOW_* */
} A11yHud;
extern A11yHud GAME_PTR gHud; /* allocated by each battle and never set back to NULL: see fighting() */
#define HUD_SHOW_GAUGES 0x01

/* 1: a fight is on, with its gauges on screen. gHud keeps the address of the last battle's HUD after it is freed,
   so it is read only while this battle's is there: it is made before the sequence (BtlGame_Init: Hud_Init, then
   BtlSeq_Init) and freed after the roster (Battle_Term: BtlChar_FreeAll, then BtlGame_Term), so with both of those
   not NULL it is this battle's. */
static int fighting(void) {
    A11yHud GAME_PTR h = gBtlChars != NULL && gBtlSeq != NULL ? gHud : NULL;

    return h != NULL && (h->flags & HUD_SHOW_GAUGES);
}

/* include/sys/file.h: AdxPlayer, one per channel (include/sys/adx.h); `adxt` is the port's player
   (gs/snd_adx.c, ADXT_Create). */
typedef struct {
    char unk0[0x10];
    void GAME_PTR adxt; /* 0x10 */
} A11yAdxPlayer;
LAYOUT_ASSERT(sizeof(A11yAdxPlayer) == 0x14, "AdxPlayer");
extern A11yAdxPlayer gAdxPlayerTbl[6];
#define ADX_CH_VOICE0 4
#define ADX_CH_VOICE1 5

/* Voices by id of partition 2 (file number + 0xD48, gs/snd_adx.c): the story's lines and the menu guides' (both
   voice sets) are the ones the game also shows as text; the fighters' and the announcer's come after them. */
#define VOICE_SUBTITLED_FIRST 0xD48
#define VOICE_SUBTITLED_END 0x8D4E

#define SUBTITLE_BEFORE 10 /* blanks: a line shown this soon after such a voice started is what it says */
#define TEXT_STABLE 20     /* blanks a line is shown before it is said (its voice may start late; a line typed in
                              letter by letter is whole by then) */
#define SHEN_VOICE_WAIT 180 /* blanks the dragon's line waits for its voice, at most */
#define TEXT_FORGET 30     /* blanks a line must be gone to be new when it shows again */
#define TEXT_SLOTS 64

/* include/sys/late_a.h: ShenWork (src/sys/late_a.c, Shen_Run; the game keeps its address in gPortShen while the wish
   screen of mode 70 runs): the dragon's wish list, a circular list of nodes with four rows on show. */
typedef struct A11yShenNode {
    uint32_t no;                      /* 0x00 */
    int id;                           /* 0x04 */
    uint32_t kind;                    /* 0x08: 0 item, 1 stage, 2 character, 3 money */
    struct A11yShenNode GAME_PTR prev; /* 0x0C */
    struct A11yShenNode GAME_PTR next; /* 0x10 */
} A11yShenNode;
typedef struct {
    char unk0[0x98];
    uint32_t GAME_PTR font; /* 0x98: the text file of the rows (the wishes' names) */
    char unk9C[0x360 - 0x9C];
    int line;               /* 0x360 */
    int state;              /* 0x364: 0 list, 1 confirmation, 2 reward, 3 leaving */
    int answer;             /* 0x368 */
    int dragon;             /* 0x36C */
    int granted;            /* 0x370 */
    int wishMax;            /* 0x374 */
    char unk378[0x38C - 0x378];
    A11yShenNode GAME_PTR top; /* 0x38C: the wish in the first row */
    A11yShenNode GAME_PTR out; /* 0x390 */
    int cursor;             /* 0x394: row, 0..3 */
    int unk398;
    int flags;              /* 0x39C */
} A11yShen;
LAYOUT_ASSERT(offsetof(A11yShen, font) == 0x98 && offsetof(A11yShen, line) == 0x360 && offsetof(A11yShen, state) == 0x364 &&
                  offsetof(A11yShen, dragon) == 0x36C && offsetof(A11yShen, top) == 0x38C && offsetof(A11yShen, cursor) == 0x394 &&
                  offsetof(A11yShen, flags) == 0x39C && sizeof(A11yShenNode) == 0x14, "ShenWork");
extern A11yShen GAME_PTR gPortShen; /* NULL outside the wish screen */
#define SHEN_FLAG_LIST_ON 0x200
#define SHEN_FLAG_GREETED 0x100
#define SHEN_ST_SELECT 0
#define SHEN_ST_CONFIRM 1
typedef struct {
    char unk0[0x44];
    int cursor; /* 0x44: 0 yes, 1 no, 2 details (ShenCfm_Update; late_a.h says details and no the other way round) */
    int detail; /* 0x48: the item details page is shown */
    int kind;   /* 0x4C */
    int id;     /* 0x50 */
    int hasDetail; /* 0x54 */
} A11yShenCfm;
LAYOUT_ASSERT(offsetof(A11yShenCfm, cursor) == 0x44 && offsetof(A11yShenCfm, hasDetail) == 0x54, "ShenCfm");
extern A11yShenCfm GAME_PTR gShenCfm;


static int sOn;                  /* set by the first blank with the speaker on */
static int sBlank;               /* blanks counted since then */
static int sVoiceBlank = -1000;  /* the blank the last voice with a shown line started in */
static int sMenuVoices = 100;    /* bt3_settings.txt a11y_menu_voices, percent */
static int sFightVoices = 100;   /* bt3_settings.txt a11y_fight_voices, percent (default: a11y_menu_voices) */
static int sSubtitles = 1;        /* bt3_settings.txt a11y_subtitles: 1 says the lines a voice also says (the guides', the story's) */
static int sMenuGuides = 1;       /* bt3_settings.txt a11y_menu_guides: 0 leaves the menus' guide lines (the voice that
                                     talks as the cursor moves: "In the World Tour mode, ...") to the voice */
static int sStorySubtitles = 1;   /* bt3_settings.txt a11y_story_subtitles: 0 leaves the lines a voice says in a fight
                                     (the story's scenes, the fighters' talk) to the voice */

/* 0: a line a voice says (`first`: the blank it was first shown in) is left to the voice, by a11y_subtitles,
   a11y_menu_guides (in the menus) or a11y_story_subtitles (in a fight); the dragon's words follow a11y_subtitles only */
static int subtitle_read(int inBattle) {
    if (!sSubtitles) {
        return 0;
    }
    if (inBattle) {
        return sStorySubtitles;
    }
    return sMenuGuides || gPortShen != NULL;
}
/* gs/ui.cpp, the settings window's UI tab: a11y_menu_guides and a11y_story_subtitles changed there, taken at once
   (the window has written them to bt3_settings.txt) */
void PortA11y_ReadingSet(int menuGuides, int storySubtitles) {
    sMenuGuides = menuGuides != 0;
    sStorySubtitles = storySubtitles != 0;
}
/* gs/snd_adx.c, ADXT_StartAfs: the game started a stream (path: its file). */
void PortA11y_StreamStart(const char *path) {
    const char *dir;
    char note[64];
    int id;

    if (!sOn || gPortResim || path == NULL || (dir = strstr(path, "pzs3us2/")) == NULL ||
        sscanf(dir + 8, "%d.bin", &id) != 1) {
        return;
    }
    id += 0xD48;
    if (id >= VOICE_SUBTITLED_FIRST && id < VOICE_SUBTITLED_END) {
        sVoiceBlank = sBlank;
        snprintf(note, sizeof(note), "voice %#x", id);
        PortA11y_Note(note);
    }
}

/* gs/a11y.c, PortA11y_StreamGain (for gs/snd_adx.c, apply_volume): the percent of the game's own volume one of its
   players gets, or -1 to leave it alone. The two voice channels play at a11y_menu_voices percent, so the screen
   reader can be heard over the guides, and in a battle at a11y_fight_voices (the same unless set: the fighters'
   voices do not jump up as the battle starts). An int, not a gain: this file is built soft-float and gs/ is not, so a
   float returned from here would not reach the caller (it would read another register). */
int PortA11y_VoicePercent(const void *player) {
    if (!sOn || player == NULL) {
        return -1;
    }
    if (player == (const void *)gAdxPlayerTbl[ADX_CH_VOICE0].adxt ||
        player == (const void *)gAdxPlayerTbl[ADX_CH_VOICE1].adxt) {
        return in_battle() ? sFightVoices : sMenuVoices;
    }
    return -1;
}

/* 1: a line first shown at blank `first` is what a voice says (it started a little before or since). */
static int subtitle(int first) {
    return sVoiceBlank >= first - SUBTITLE_BEFORE;
}

/* The message window's line, whenever it shows another one: once it has stayed TEXT_STABLE blanks, and not when a
   voice says it (the main menu's guides); queued behind the item it is about. */
/* 1: the save already has what a wish gives (late_a_b.c ShenCfm_IsOwned; `id` is 0-based). */
static int shen_owned(int kind, int id) {
    int bit;

    if (gSaveData == NULL || id < 0) {
        return 0;
    }
    switch (kind) {
    case 0:
        return id < SAVE_ITEMS && (gSaveData->item[id] & SAVE_ITEM_OWNED);
    case 1:
        return id < 35 && ((gSaveData->stageBits[id / 32] >> (id % 32)) & 1);
    case 2:
        bit = id % 64;
        return id < 161 && ((gSaveData->charaBits[(id / 64) * 2 + bit / 32] >> (bit % 32)) & 1);
    }
    return 0;
}

static void msg_window(void) {
    static uint16_t GAME_PTR shown;
    static int first, done, crState = -1;
    int cr;
    A11yMsgWin GAME_PTR w = gMsgWin;
    uint16_t GAME_PTR str = w != NULL && w->text != NULL ? w->str : NULL;
    char text[A11Y_TEXT];

    cr = gCharRef != NULL ? gCharRef->state : -1;
    if (cr != crState) { /* (the comment's first line can be the very text the page's menu was drawing) */
        if (cr == CHARREF_ST_COMMENT) {
            shown = NULL;
        }
        crState = cr;
    }
    if (str != shown) {
        shown = str;
        first = sBlank;
        done = 0;
        return;
    }
    if (gDiscFusion != NULL && sDiscMsg) {
        return; /* (disc_fusion says the guide's lines itself) */
    }
    if (sSimMsg) {
        done = 1; /* (the board's button or training: sim_day says what it does, with the cursor) */
        return;
    }
    if (dc_pass_window_shut()) {
        shown = NULL; /* (forgotten, so that the same line is said again when the window opens with it: a second wrong
                         password) */
        done = 1;
        return;
    }
    if (gPortShen != NULL && !(gPortShen->flags & SHEN_FLAG_GREETED)) {
        first = sBlank; /* (the window's text is set while the dragon is still being summoned: wait for its voice) */
        return;
    }
    if (done || shown == NULL || sBlank - first < TEXT_STABLE) {
        return;
    }
    if (gPortShen != NULL && !subtitle(first) && sBlank - first < SHEN_VOICE_WAIT) {
        return; /* (the dragon's line is shown before its voice starts: it is said with the voice) */
    }
    done = 1;
    if (shown[0] != 0xFEFF) {
        return;
    }
    if (gCharRef != NULL && gCharRef->state >= CHARREF_ST_DETAILS && gCharRef->state != CHARREF_ST_COMMENT) {
        PortA11y_Note("message window in the character reference: not said (the page's menu and the voice sample draw the last comment's line again)");
    } else if (subtitle(first) && !subtitle_read(in_battle())) {
        PortA11y_Note("message window: a voice says it");
    } else if (PortA11y_Utf8(text, sizeof(text), (const uint16_t *)shown) > 0) {
        PortA11y_Say(text, 0);
    }
}

/* include/menu/menu_n.h: UbRank (src/menu/menu_n_c.c), the ranking ladder of mode 26: 100 places, five plates at a time
   (`top` is the place on the first one, the cursor row is cursor[0]) with the character who holds each place (the
   player's own place shows the player's fighter). The names are the screen's text (section 14, line = character). */
typedef struct {
    char unk0[0x18];
    int foe;          /* 0x18: index into the foe table */
} A11yRankRule;
LAYOUT_ASSERT(sizeof(A11yRankRule) == 0x1C, "NRankRule");
typedef struct {
    int chara;        /* 0x00 */
    char unk4[0x2C - 4];
} A11yRankFoe;
LAYOUT_ASSERT(sizeof(A11yRankFoe) == 0x2C, "NFoe");
typedef struct {
    char unk0[0x1C];
    uint32_t GAME_PTR text;        /* 0x1C: section 14 */
    char unk20[4];
    A11yRankRule GAME_PTR rule;    /* 0x24: one per place, the player's left out */
    char unk28[4];
    A11yRankFoe GAME_PTR foe;      /* 0x2C */
    char unk30[0x4F0 - 0x30];
    int flags;                     /* 0x4F0: UBRANK_ */
    int row;                       /* 0x4F4: cursor[0] */
    char unk4F8[0x538 - 0x4F8];
    int state;                     /* 0x538: UBRANK_ST_ */
    char unk53C[0x564 - 0x53C];
    int top;                       /* 0x564 */
    int unk568;
    A11yRankRule GAME_PTR curRule; /* 0x56C: the opponent chosen: its rule */
    A11yRankFoe GAME_PTR curFoe;   /* 0x570: and its fighter (an intruder's too) */
    int isIntruder;                /* 0x574 */
    int won;                       /* 0x578: the fight just fought was won */
} A11yUbRank;
LAYOUT_ASSERT(offsetof(A11yUbRank, text) == 0x1C && offsetof(A11yUbRank, rule) == 0x24 &&
                   offsetof(A11yUbRank, foe) == 0x2C, "UbRank");
LAYOUT_ASSERT(offsetof(A11yUbRank, flags) == 0x4F0 && offsetof(A11yUbRank, state) == 0x538 &&
                   offsetof(A11yUbRank, top) == 0x564 && offsetof(A11yUbRank, curFoe) == 0x570 &&
                   offsetof(A11yUbRank, won) == 0x578, "UbRank");
extern A11yUbRank GAME_PTR gUbRank; /* NULL outside the screen */
#define MODE_UB_RANK 26
#define UBRANK_STARTED 4
#define UBRANK_CHOSEN_OR_LEAVING 3
#define UBRANK_ST_LIST 0
#define UBRANK_ROWS 5
#define UBRANK_PLACES 100
#define NPROG_CHARA (0x45C / 4)    /* gProgress, in ints: the player's fighter */
#define SAVE_UB_RANK 0x77C         /* gSaveData: the player's place, 0 = first */
#define NPROG_UB_CHOICE (0x688 / 4) /* gProgress, in ints: the place chosen */
#define UBRANK_ST_INTRUDE 1
#define UBRANK_ST_VS 2
#define UBRANK_ST_RESULT 5

/* The ranking, on its own screen (mode 26) from the moment its cursor lights: its reader says every state. */
static A11yUbRank GAME_PTR ub_rank_list(void) {
    A11yUbRank GAME_PTR r = gUbRank;

    if (r == NULL || gProgress == NULL || gProgress->mode != MODE_UB_RANK || !(r->flags & UBRANK_STARTED)) {
        return NULL;
    }
    return r;
}

/* Who holds a place (`place` 0 first): the player on the player's own, else the opponent of the place's rule (the
   rules leave the player's place out). -1 when the tables say nothing sensible. */
static int ub_rank_chara(A11yUbRank GAME_PTR r, int place, int mine) {
    int rule;

    if (place == mine) {
        return ((int GAME_PTR)gProgress)[NPROG_CHARA];
    }
    rule = place > mine ? place - 1 : place;
    if (r->rule == NULL || r->foe == NULL || rule < 0 || r->rule[rule].foe < 0 || r->rule[rule].foe > 0x400) {
        return -1;
    }
    return r->foe[r->rule[rule].foe].chara;
}

/* A character's name from the ranking's own text (line = character), else as cached_name has it. */
static void ub_rank_name(A11yUbRank GAME_PTR r, int chara, char *out, int cap) {
    if (chara < 0 || text_line(out, cap, r->text, chara) <= 0) {
        cached_name(out, cap, chara);
    }
    strip_marks(out);
}

/* The ranking: when the list opens (also back from a fight), the player's place and what can be challenged; then the
   place under the cursor and who holds it ("the one to beat" on the place just above the player's, the only one up
   the list that can be chosen); an intruder that cuts in; the fight about to start; and the fight's result. */
static void ub_rank(void) {
    static int place = -1, state = -1, open;
    A11yUbRank GAME_PTR r = ub_rank_list();
    char text[A11Y_TEXT], name[128], foe[128];
    int mine, now, chara, entered;
    size_t n;

    if (r == NULL || gSaveData == NULL) {
        place = state = -1;
        open = 0;
        return;
    }
    if (r->flags & UBRANK_CHOSEN_OR_LEAVING) {
        return;
    }
    mine = *(int GAME_PTR)((uint8_t GAME_PTR)gSaveData + SAVE_UB_RANK);
    entered = r->state != state;
    state = r->state;
    switch (r->state) {
    case UBRANK_ST_LIST:
        if (entered || !open) {
            open = 1;
            place = -1;
            if (mine > 0) {
                snprintf(text, sizeof(text), tr("Your place: %d of %d. Up: the place above, to beat. Down: the places below"),
                         mine + 1, UBRANK_PLACES);
            } else {
                snprintf(text, sizeof(text), tr("Your place: %d of %d, the first"), mine + 1, UBRANK_PLACES);
            }
            PortA11y_Say(text, follow());
        }
        if (r->row < 0 || r->row >= UBRANK_ROWS || r->top < 0 || r->top >= UBRANK_PLACES) {
            break;
        }
        now = r->top + r->row;
        if (now == place || (chara = ub_rank_chara(r, now, mine)) < 0) {
            break;
        }
        ub_rank_name(r, chara, name, sizeof(name));
        n = (size_t)snprintf(text, sizeof(text), now == mine ? tr("Place %d, your place: %s") : tr("Place %d: %s"), now + 1,
                             name);
        if (now == mine - 1 && n < sizeof(text)) {
            snprintf(text + n, sizeof(text) - n, "%s", tr(", the one to beat"));
        }
        place = now;
        PortA11y_Say(text, follow());
        break;
    case UBRANK_ST_INTRUDE:
        if (entered && r->curFoe != NULL) {
            ub_rank_name(r, r->curFoe->chara, name, sizeof(name));
            snprintf(text, sizeof(text), tr("An intruder cuts in: %s"), name);
            PortA11y_Say(text, A11Y_INTERRUPT);
        }
        break;
    case UBRANK_ST_VS:
        if (entered && r->curFoe != NULL) {
            ub_rank_name(r, ((int GAME_PTR)gProgress)[NPROG_CHARA], name, sizeof(name));
            ub_rank_name(r, r->curFoe->chara, foe, sizeof(foe));
            snprintf(text, sizeof(text), tr("Place %d: %s versus %s. X to start"),
                     ((int GAME_PTR)gProgress)[NPROG_UB_CHOICE] + 1, name, foe);
            PortA11y_Say(text, r->isIntruder ? 0 : A11Y_INTERRUPT);
        }
        break;
    case UBRANK_ST_RESULT:
        if (entered) {
            PortA11y_Say(r->won ? tr("You won") : tr("You lost"), A11Y_INTERRUPT);
        }
        break;
    }
}

/* include/menu/menu_x.h: EvoTop, the top menu of Evolution Z (mode 48, src/menu/menu_w_c.c): three plates, whose names
   are pictures. Its object is a local of EvoTop_Run, so the game (inside #ifdef PORT, there) keeps its address in
   gPortEvoTop while the screen runs. */
typedef struct {
    char unk0[0xB8];
    int cursor;     /* 0xB8: plate 0..2 */
    int voiceLine;  /* 0xBC */
    int result;     /* 0xC0 */
    int timer;      /* 0xC4 */
    int flags;      /* 0xC8: EVOTOP_ */
} A11yEvoTop;
LAYOUT_ASSERT(offsetof(A11yEvoTop, cursor) == 0xB8 && offsetof(A11yEvoTop, flags) == 0xC8, "EvoTop");
extern A11yEvoTop GAME_PTR gPortEvoTop; /* NULL outside the screen */
#define EVOTOP_CHOSEN 1
#define EVOTOP_LEAVING 2
#define EVOTOP_STARTED 4
#define EVOTOP_PLATES 3
static const char *const kEvoTopItems[EVOTOP_PLATES] = {"Character Customize", "Item Shop", "Evolution Z Explanation"};

static void evo_top(void) {
    static int open, plate = -1;
    A11yEvoTop GAME_PTR e = gPortEvoTop;

    if (e == NULL || (e->flags & (EVOTOP_CHOSEN | EVOTOP_LEAVING)) || !(e->flags & EVOTOP_STARTED)) {
        if (e == NULL) {
            open = 0;
        }
        plate = -1;
        return;
    }
    if (e->cursor < 0 || e->cursor >= EVOTOP_PLATES) {
        return;
    }
    if (!open) {
        open = 1; /* (the mode's name was said when the screen changed) */
    }
    if (e->cursor != plate) {
        plate = e->cursor;
        say_item(tr(kEvoTopItems[plate]), plate, EVOTOP_PLATES, follow());
    }
}

/* include/menu/menu_z.h: DcMenu, the top menu of the Data Center (mode 53, src/menu/menu_z_c.c): three plates, whose
   names are pictures. Like EvoTop its object is a local of DcMenu_Run, whose address the game keeps in gPortDcMenu
   (inside #ifdef PORT) while the screen runs. */
typedef struct {
    char unk0[0xC8];
    int cursor;     /* 0xC8: plate: 0 password, 1 character list, 2 replay */
    int result;     /* 0xCC */
    int voiceLine;  /* 0xD0 */
    int unkD4;
    int visits;     /* 0xD8 */
    int flags;      /* 0xDC: DCMENU_ */
} A11yDcMenu;
LAYOUT_ASSERT(offsetof(A11yDcMenu, cursor) == 0xC8 && offsetof(A11yDcMenu, flags) == 0xDC, "DcMenu");
extern A11yDcMenu GAME_PTR gPortDcMenu; /* NULL outside the screen */
#define DCMENU_CHOSEN 1
#define DCMENU_LEAVING 2
#define DCMENU_STARTED 4
#define DCMENU_PLATES 3
static const char *const kDcMenuItems[DCMENU_PLATES] = {"Password Input Screen", "Fighter Catalog", "Replay"};

static void dc_menu(void) {
    static int plate = -1;
    A11yDcMenu GAME_PTR d = gPortDcMenu;

    if (d == NULL || (d->flags & (DCMENU_CHOSEN | DCMENU_LEAVING)) || !(d->flags & DCMENU_STARTED)) {
        plate = -1;
        return;
    }
    if (d->cursor >= 0 && d->cursor < DCMENU_PLATES && d->cursor != plate) {
        plate = d->cursor;
        say_item(tr(kDcMenuItems[plate]), plate, DCMENU_PLATES, follow());
    }
}

/* include/menu/menu_z.h: DcList (src/menu/menu_y_b.c), the saved custom characters of the Data Center (mode 55): the
   list, the menu of the chosen one, its item page and the question about deleting it. The object is a local of
   DcList_Run; the game keeps its address in gPortDcList (inside #ifdef PORT). */
typedef struct {
    unsigned short item[8]; /* 1-based item ids, 0 = empty */
    int unk10;
    unsigned short level, unk16;
    int chara;              /* -1 = empty slot */
} A11yDcRec;                /* ZSaveRec */
typedef struct {
    char unk0[0xC8C];
    uint32_t GAME_PTR nameText; /* 0xC8C */
    uint32_t GAME_PTR formText; /* 0xC90 */
    uint32_t GAME_PTR itemText; /* 0xC94 */
    char unkC98[0xCA4 - 0xC98];
    int state;                  /* 0xCA4: DCLIST_ST_ */
    int menuCursor;             /* 0xCA8: 0 items, 1 password, 2 delete */
    int itemCursor;             /* 0xCAC */
    int top;                    /* 0xCB0 */
    int row;                    /* 0xCB4 */
    int extra;                  /* 0xCB8 */
    A11yDcRec rec[14];          /* 0xCBC */
    char unkE44[0xE84 - 0xE44];
    int flags;                  /* 0xE84 */
} A11yDcList;
LAYOUT_ASSERT(sizeof(A11yDcRec) == 0x1C && offsetof(A11yDcList, state) == 0xCA4 && offsetof(A11yDcList, top) == 0xCB0 &&
               offsetof(A11yDcList, rec) == 0xCBC && offsetof(A11yDcList, flags) == 0xE84, "DcList");
extern A11yDcList GAME_PTR gPortDcList; /* NULL outside the screen */
#define DCL_ST_LIST 0
#define DCL_ST_MENU 1
#define DCL_ST_ITEMS 2
#define DCL_ST_ITEM_HELP 3
#define DCL_ST_PASSWORD 4
#define DCL_ST_DIALOG 5
#define DCL_STARTED 4
#define DC_SLOTS 14
static const char *const kDcListMenu[3] = {"Items", "Password", "Delete"};

static void dc_slot_name(char *out, int cap, uint32_t GAME_PTR nameText, uint32_t GAME_PTR formText, int chara) {
    if (chara < 0) {
        snprintf(out, cap, "%s", tr("Empty slot"));
    } else {
        chara_name(out, cap, nameText, formText, chara);
    }
}

static void dc_list(void) {
    static int open, state, key, pass;
    A11yDcList GAME_PTR d = gPortDcList;
    char text[A11Y_TEXT], name[256];
    int now, item;

    if (d == NULL) {
        open = 0;
        return;
    }
    if (!(d->flags & DCL_STARTED)) {
        return;
    }
    if (!open) {
        heading(tr("Fighter Catalog"));
        open = 1;
        state = key = -1;
    }
    switch (d->state) {
    case DCL_ST_LIST:
        if (d->top < 0 || d->row < 0 || d->top + d->row >= DC_SLOTS) {
            break;
        }
        now = d->top + d->row;
        if (state == DCL_ST_LIST && key == now) {
            break;
        }
        dc_slot_name(name, sizeof(name), d->nameText, d->formText, d->rec[now].chara);
        snprintf(text, sizeof(text), "%s", name);
        add_position(text, sizeof(text), now, DC_SLOTS);
        PortA11y_Say(text, follow());
        key = now;
        break;
    case DCL_ST_MENU:
        if (d->menuCursor < 0 || d->menuCursor > 2 || (state == DCL_ST_MENU && key == d->menuCursor)) {
            break;
        }
        text[0] = '\0';
        now = d->top + d->row;
        if (state == DCL_ST_LIST && now >= 0 && now < DC_SLOTS && d->rec[now].chara >= 0) { /* (coming from the list: whose menu it is) */
            chara_name(name, sizeof(name), d->nameText, d->formText, d->rec[now].chara);
            snprintf(text, sizeof(text), "%s. ", name);
        }
        item = (int)strlen(text);
        snprintf(text + item, sizeof(text) - item, "%s", tr(kDcListMenu[d->menuCursor]));
        add_position(text, sizeof(text), d->menuCursor, 3);
        PortA11y_Say(text, follow());
        key = d->menuCursor;
        break;
    case DCL_ST_ITEMS:
        if (d->itemCursor < 0 || d->itemCursor > 7 || d->top + d->row < 0 || d->top + d->row >= DC_SLOTS ||
            (state == DCL_ST_ITEMS && key == d->itemCursor)) {
            break;
        }
        item = d->rec[d->top + d->row].item[d->itemCursor];
        if (item <= 0 || item > SAVE_ITEMS) {
            snprintf(name, sizeof(name), "%s", tr("Empty"));
        } else if (text_line(name, sizeof(name), d->itemText, item - 1) == 0) {
            snprintf(name, sizeof(name), tr("Item %d"), item);
        }
        if (d->itemCursor == 7) { /* (the eighth slot takes only the special items) */
            snprintf(text, sizeof(text), tr("Special slot: %s"), name);
        } else {
            snprintf(text, sizeof(text), tr("Slot %d: %s"), d->itemCursor + 1, name);
        }
        PortA11y_Say(text, follow());
        key = d->itemCursor;
        break;
    case DCL_ST_ITEM_HELP:
        if (state != DCL_ST_ITEM_HELP && d->top + d->row >= 0 && d->top + d->row < DC_SLOTS && d->itemCursor >= 0 &&
            d->itemCursor < 8) {
            item = d->rec[d->top + d->row].item[d->itemCursor];
            item_help(item - 1);
        }
        break;
    case DCL_ST_DIALOG:
        if (state != DCL_ST_DIALOG) {
            PortA11y_Say(tr("Delete this character?"), A11Y_INTERRUPT);
        }
        break;
    case DCL_ST_PASSWORD: /* the password window: its code, once it is written */
        if (state != DCL_ST_PASSWORD) {
            pass = 1;
        }
        if (pass && say_password()) {
            pass = 0;
        }
        break;
    default:
        break;
    }
    state = d->state; /* (a level that opens says its cursor: "state == X && key == cursor" is false the first time) */
}

/* include/menu/menu_z.h: DcPass (src/menu/menu_z_d.c), the password screen (mode 54): the on-screen keyboard, the
   text typed, then the new character and the slot to keep it in. A local of DcPass_Run, so gPortDcPass. */
typedef struct {
    char unk0[0x85C];
    uint32_t GAME_PTR nameText; /* 0x85C */
    uint32_t GAME_PTR formText; /* 0x860 */
    char unk864[4];
    char text[0x23];            /* 0x868: the 34 cells, ' ' = empty */
    char pass[0x25];            /* 0x88B */
    int cursor;                 /* 0x8B0 */
    char unk8B4[0x8CC - 0x8B4];
    int movie;                  /* 0x8CC */
    unsigned state;             /* 0x8D0 */
    int page, row, col;         /* 0x8D4 */
    int top;                    /* 0x8E0: first slot shown */
    int slotCursor;             /* 0x8E4: row, 0..2 */
    char unk8E8[0x8EC - 0x8E8];
    int chara[14];              /* 0x8EC */
    int newChara;               /* 0x924 */
    char unk928[0x964 - 0x928];
    int flags;                  /* 0x964 */
} A11yDcPass;
LAYOUT_ASSERT(offsetof(A11yDcPass, nameText) == 0x85C && offsetof(A11yDcPass, text) == 0x868 &&
               offsetof(A11yDcPass, cursor) == 0x8B0 && offsetof(A11yDcPass, state) == 0x8D0 &&
               offsetof(A11yDcPass, page) == 0x8D4 && offsetof(A11yDcPass, top) == 0x8E0 && offsetof(A11yDcPass, chara) == 0x8EC &&
               offsetof(A11yDcPass, flags) == 0x964, "DcPass");
extern A11yDcPass GAME_PTR gPortDcPass;  /* NULL outside the screen */
extern char gDcPassKeys[2][5][14];       /* src/menu/menu_z_d.c */
#define DCP_STARTED 4
#define DCPASS_ST_TYPE 0  /* include/menu/menu_z.h */
#define DCPASS_ST_SHOWN 2

/* The password screen draws its message window every frame, with the guide's greeting in it from the start, but
   slides it in only when a password is wrong (DcPass_Run: MsgWin_Open) and for the slot list: it is out of sight
   while the password is typed and while the new character is shown. */
static int dc_pass_window_shut(void) {
    return gPortDcPass != NULL &&
           (gPortDcPass->state == DCPASS_ST_TYPE || gPortDcPass->state == DCPASS_ST_SHOWN);
}

/* What the keyboard's codes 0..6 are (DCKEY_ / DCPASS_KEY_) and the symbols' names. */
static const char *const kDcPassCodes[7] = {"Exit", "Switch capitals and small letters", "OK", "Delete", "0",
                                             "Move left", "Move right"};
static const char *dc_symbol(char c) {
    switch (c) {
    case '#': return "Number sign";
    case '$': return "Dollar";
    case '%': return "Percent";
    case '&': return "Ampersand";
    case '@': return "At sign";
    case '!': return "Exclamation mark";
    case '?': return "Question mark";
    case '-': return "Hyphen";
    case '+': return "Plus";
    case '*': return "Asterisk";
    case '(': return "Open parenthesis";
    case ')': return "Close parenthesis";
    }
    return NULL;
}

static void dc_pass(void) {
    static int open, state, lastPos, lastLen, lastSlot;
    A11yDcPass GAME_PTR p = gPortDcPass;
    char text[A11Y_TEXT], name[256];
    int pos, len, code, k;
    const char *sym;

    if (p == NULL) {
        open = 0;
        return;
    }
    if (!(p->flags & DCP_STARTED) || p->movie == 1) {
        return;
    }
    if (!open) {
        heading(tr("Password Input Screen"));
        open = 1;
        state = lastPos = lastLen = lastSlot = -1;
    }
    switch (p->state) {
    case 0: /* typing */
        if (p->page < 0 || p->page > 1 || p->row < 0 || p->row > 4 || p->col < 0 || p->col > 13) {
            break;
        }
        for (len = 0; len < 0x24 && p->pass[len] != '\0'; len++) {
        }
        code = (unsigned char)gDcPassKeys[p->page][p->row][p->col];
        pos = p->page * 100000 + code;
        text[0] = '\0';
        if (state == 0 && lastLen >= 0 && len != lastLen) {
            snprintf(text, sizeof(text), len > lastLen ? tr("Typed. %d of 34. ") : tr("Deleted. %d of 34. "), len);
            lastPos = -1; /* (the key is said again after it) */
        }
        if (state != 0 || pos != lastPos) {
            k = (int)strlen(text);
            if (state != 0 || (lastPos >= 0 && lastPos / 100000 != p->page)) {
                snprintf(text + k, sizeof(text) - k, "%s. ", p->page == 0 ? tr("Capital letters") : tr("Small letters"));
                k = (int)strlen(text);
            }
            if (code < 7 && code != 4) {
                snprintf(text + k, sizeof(text) - k, "%s", tr(kDcPassCodes[code]));
                if (code == 2 && len > 0) {
                    k = (int)strlen(text);
                    snprintf(text + k, sizeof(text) - k, tr(". Password: %s"), p->pass);
                }
            } else if (code == 4) {
                snprintf(text + k, sizeof(text) - k, "0");
            } else if ((sym = dc_symbol((char)code)) != NULL) {
                snprintf(text + k, sizeof(text) - k, "%s", tr(sym));
            } else {
                snprintf(text + k, sizeof(text) - k, "%c", (char)code);
            }
            PortA11y_Say(text, follow());
            lastPos = pos;
        } else if (text[0] != '\0') {
            PortA11y_Say(text, follow());
        }
        lastLen = len;
        break;
    case 1: /* the password gave nothing (the guide's line about it is the message window's) */
        if (state != 1) {
            PortA11y_Say(tr("Wrong password"), A11Y_INTERRUPT);
        }
        break;
    case 2: /* the new character */
        if (state != 2 && p->newChara >= 0) {
            chara_name(name, sizeof(name), p->nameText, p->formText, p->newChara);
            snprintf(text, sizeof(text), tr("New character: %s"), name);
            PortA11y_Say(text, A11Y_INTERRUPT);
        }
        break;
    case 3: /* the slot to keep it in */
        k = p->top + p->slotCursor;
        if (p->top < 0 || p->slotCursor < 0 || k > 13) {
            break;
        }
        if (state != 3 || lastSlot != k) {
            dc_slot_name(name, sizeof(name), p->nameText, p->formText, p->chara[k]);
            snprintf(text, sizeof(text), "%s", name);
            add_position(text, sizeof(text), k, DC_SLOTS);
            PortA11y_Say(text, follow());
            lastSlot = k;
        }
        break;
    case 4:
        if (state != 4) {
            PortA11y_Say(tr("Give up this character?"), A11Y_INTERRUPT);
        }
        break;
    case 5:
        if (state != 5) {
            PortA11y_Say(tr("Overwrite this slot?"), A11Y_INTERRUPT);
        }
        break;
    default:
        break;
    }
    if (state != (int)p->state) {
        lastPos = lastSlot = -1;
        lastLen = -1;
    }
    state = (int)p->state;
}

/* ---- the reward window (GetWin: the story's rewards, the tournament's prizes, Shenron's wish) ---- */

/* include/battle/view_a.h: GetWin (src/battle/view_a.c), the window that says what was won: a character, a stage,
   an item, zeni, a new mode, an episode or a Dragon Ball. Its lines are its own texts (line1 from text box1, line2
   from text box2; for zeni line2 is the amount). The game counts what it shows in gPortGetWinSeq (#ifdef PORT). */
typedef struct {
    uint32_t GAME_PTR text[5];  /* 0x000 */
    char unk14[0x334 - 0x14];
    int kind;                   /* 0x334: GETWIN_KIND_ */
    int box1;                   /* 0x338 */
    int box2;                   /* 0x33C */
    int line1;                  /* 0x340: -1 none */
    int line2;                  /* 0x344: a line, or the zeni */
} A11yGetWin;
LAYOUT_ASSERT(offsetof(A11yGetWin, kind) == 0x334 && offsetof(A11yGetWin, line2) == 0x344, "GetWin");
extern A11yGetWin GAME_PTR gGetWin;
extern int gPortGetWinSeq;
#define GETWIN_KIND_MONEY 6
static const char *const kGetWinKind[10] = {"New character", "New stage", NULL, "New item", "New item", "New item",
                                            "Zeni", "Unlocked", "New episode", "Dragon Ball"};

static void get_win(void) {
    static int seq = -1;
    A11yGetWin GAME_PTR g = gGetWin;
    char text[A11Y_TEXT], line[256];
    size_t n = 0;

    if (g == NULL) {
        seq = gPortGetWinSeq;
        return;
    }
    if (gPortGetWinSeq == seq) {
        return;
    }
    seq = gPortGetWinSeq;
    text[0] = '\0';
    if (g->kind >= 0 && g->kind < 10 && kGetWinKind[g->kind] != NULL) {
        n = (size_t)snprintf(text, sizeof(text), "%s", tr(kGetWinKind[g->kind]));
    }
    if (g->line1 >= 0 && g->box1 >= 0 && g->box1 < 5 && text_line(line, sizeof(line), g->text[g->box1], g->line1) > 0 &&
        n < sizeof(text)) {
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%s%s", n > 0 ? ": " : "", line);
    }
    if (g->kind == GETWIN_KIND_MONEY && n < sizeof(text)) {
        snprintf(text + n, sizeof(text) - n, tr(": %d zeni"), g->line2);
    } else if (g->line2 >= 0 && g->box2 >= 0 && g->box2 < 5 &&
               text_line(line, sizeof(line), g->text[g->box2], g->line2) > 0 && n < sizeof(text)) {
        snprintf(text + n, sizeof(text) - n, "%s%s", n > 0 ? (g->line1 >= 0 ? ", " : ": ") : "", line);
    }
    if (text[0] != '\0') {
        say_long(text, 0);
    }
}

/* ---- the story's episode result (mode 8) ---- */

/* include/menu/menu_c.h: HistResult (src/menu/menu_c_c.c): won or lost, the points counted up and paid into the
   money, then the rewards (the reward window: get_win). */
typedef struct {
    char unk0[0x80];
    int flags;                  /* 0x080: HISTRESULT_ */
    char unk84[0x90 - 0x84];
    int state;                  /* 0x090: 3 the points are counted, 5 paid */
    int points;                 /* 0x094 */
    int pointsTotal;            /* 0x098 */
} A11yHistResult;
LAYOUT_ASSERT(offsetof(A11yHistResult, flags) == 0x80 && offsetof(A11yHistResult, pointsTotal) == 0x98, "HistResult");
extern A11yHistResult GAME_PTR gHistResult;
#define HISTRESULT_STARTED 4
#define HISTRESULT_LOST 0x20
#define PROGRESS_SUB_ITEM (0x38 / 4) /* gProgress, in ints: the episode */

static void hist_result(void) {
    static int open, said;
    A11yHistResult GAME_PTR h = gHistResult;
    char text[A11Y_TEXT];
    const char *name;
    int saga, ep;
    size_t n;

    if (h == NULL || gProgress == NULL) {
        open = said = 0;
        return;
    }
    if (!(h->flags & HISTRESULT_STARTED) || (said && (h->flags & HISTRESULT_LOST)) || said == 2) {
        return;
    }
    if (!(h->flags & HISTRESULT_LOST) && h->state != 3) {
        return;
    }
    (void)open;
    saga = ((int GAME_PTR)gProgress)[PROGRESS_SUB_MENU];
    ep = ((int GAME_PTR)gProgress)[PROGRESS_SUB_ITEM];
    name = saga >= 0 && saga < HIST_SAGAS ? story_name(saga + 1, ep + 1) : NULL;
    if (name != NULL) {
        n = (size_t)snprintf(text, sizeof(text), "%s. ", name);
    } else {
        n = (size_t)snprintf(text, sizeof(text), tr("Episode %d"), ep + 1);
        n += (size_t)snprintf(text + n, sizeof(text) - n, ". ");
    }
    if (h->flags & HISTRESULT_LOST) {
        snprintf(text + n, sizeof(text) - n, "%s", tr("Lost. X to go on"));
        said = 1;
    } else {
        snprintf(text + n, sizeof(text) - n, tr("Cleared. Points: %d. Money: %d zeni. X to go on"), h->pointsTotal,
                 gSaveData != NULL ? gSaveData->money : 0);
        said = 2;
    }
    PortA11y_Say(text, A11Y_INTERRUPT);
}

/* ---- a character's password (Evolution Z, the Data Center) ---- */

extern char gChrPassText[0x30]; /* src/sys/misc_a_b.c: what ChrPass_Encode wrote, the password window's text */

/* The password the window shows, character by character: capitals as they are, a small letter with "small" before
   it, the symbols by name, in the window's two lines of 17 (the order it is typed in on the password screen). 0
   while it has not been written yet. */
#define PASS_LINE 17
static int say_password(void) {
    char text[2 * A11Y_TEXT], one[64];
    const char *sym;
    size_t n;
    int i, len;
    char c;

    for (len = 0; len < 0x2F && gChrPassText[len] != '\0'; len++) {
    }
    if (len == 0) {
        return 0;
    }
    n = (size_t)snprintf(text, sizeof(text), tr("Password, %d characters: "), len);
    if (len > PASS_LINE && n < sizeof(text)) {
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%s ", tr("Line 1:"));
    }
    for (i = 0; i < len && n < sizeof(text); i++) {
        if (i == PASS_LINE) {
            n += (size_t)snprintf(text + n, sizeof(text) - n, ". %s", tr("Line 2:"));
            if (n >= sizeof(text)) {
                break;
            }
        }
        c = gChrPassText[i];
        if (c >= 'a' && c <= 'z') {
            snprintf(one, sizeof(one), tr("small %c"), c - 'a' + 'A');
        } else if ((sym = dc_symbol(c)) != NULL) {
            snprintf(one, sizeof(one), "%s", tr(sym));
        } else {
            snprintf(one, sizeof(one), "%c", c);
        }
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%s%s", i == PASS_LINE ? " " : i > 0 ? ", " : "", one);
    }
    say_long(text, A11Y_INTERRUPT);
    return 1;
}

/* include/menu/menu_v.h: EvoZ (src/menu/menu_u_g.c, menu_v_b.c; gEvoZ), the character customising screen of Evolution Z
   (mode 49). One state at a time: the character reel (0), the three plates (1: equip items, password, distribute Z
   points; left and right change the item set), the eight item slots (3; left and right choose what to do with
   the slot: change, details, remove, remove all), the list of owned items with its tabs (10), an item's details
   (9), the password (4) and the points page (5; the digit under the cursor and what is to be paid). Its names are
   the game's text files; the plates are pictures. */
typedef struct {
    char unk0[0x20];
    uint32_t GAME_PTR text[3]; /* 0x20: character names, form names, item names */
    char unk2C[0x22C - 0x2C];
    int flags;       /* 0x22C: 4 = started */
    int cur[11];     /* 0x230: [1] plate, [2] item set, [3] slot, [5] digit, [8] action */
    int leaveTimer;  /* 0x25C */
    int state;       /* 0x260 */
    int faceState;   /* 0x264 */
    int listSide;    /* 0x268 */
    int helpItem;    /* 0x26C */
    int zp;          /* 0x270 */
    int set;         /* 0x274 */
    int lastTab;     /* 0x278 */
    int curItem;     /* 0x27C */
    int rowsUsed;    /* 0x280 */
    int dialogState; /* 0x284: 0 closed */
    char unk288[0x2A0 - 0x288];
    int col, row;    /* 0x2A0: the cursor on the character grid (cell = col + row * 7) */
    char unk2A8[0x30C - 0x2A8];
    int chara;       /* 0x30C: the character under the cursor */
    char unk310[0x1A60 - 0x310];
    int capacity;    /* 0x1A60: item slots of the character */
    int fits;        /* 0x1A64 */
    int kind;        /* 0x1A68 */
    int exp;         /* 0x1A6C */
    int nextExp;     /* 0x1A70 */
    int expLeft;     /* 0x1A74: points to the next level */
    char unk1A78[0x1A98 - 0x1A78];
    int listCur[4];  /* 0x1A98 */
    int listTab;     /* 0x1AA8 */
    int listRows;    /* 0x1AAC */
    float listRowsF; /* 0x1AB0 */
    int listEdge;    /* 0x1AB4 */
    int listCount[4]; /* 0x1AB8 */
    int listIds[4][350]; /* 0x1AC8 */
} A11yEvoZ;
LAYOUT_ASSERT(offsetof(A11yEvoZ, text) == 0x20 && offsetof(A11yEvoZ, flags) == 0x22C && offsetof(A11yEvoZ, state) == 0x260 &&
                  offsetof(A11yEvoZ, dialogState) == 0x284 && offsetof(A11yEvoZ, col) == 0x2A0 &&
                  offsetof(A11yEvoZ, chara) == 0x30C && offsetof(A11yEvoZ, capacity) == 0x1A60 &&
                  offsetof(A11yEvoZ, expLeft) == 0x1A74 && offsetof(A11yEvoZ, listCur) == 0x1A98 &&
                  offsetof(A11yEvoZ, listCount) == 0x1AB8 && offsetof(A11yEvoZ, listIds) == 0x1AC8, "EvoZ");
extern A11yEvoZ GAME_PTR gEvoZ; /* NULL outside the screen */
#define EVOZ_STARTED 4
#define EVOZ_ST_GRID 0
#define EVOZ_ST_MENU 1
#define EVOZ_ST_SLOTS 3
#define EVOZ_ST_PASSWORD 4
#define EVOZ_ST_ZP 5
#define EVOZ_ST_LEVEL_UP 7
#define EVOZ_ST_HELP 9
#define EVOZ_ST_LIST 10
#define EVOZ_SLOTS 8
static const char *const kEvoZMenu[3] = {"Equip Item", "Password", "Distribute Z Points"};
static const char *const kEvoZActions[4] = {"Change item", "Item details", "Remove item", "Remove every item"};

/* The customising data of a grid cell in the save (include/menu/menu_v.h, VSaveCustom): 0x38 bytes from 0x1808, the
   three sets of eight items (1-based, 0 empty), then the experience, then the ability limit's level. */
static int evoz_custom_level(int cell) {
    const unsigned char GAME_PTR save = (const unsigned char GAME_PTR)gSaveData;

    if (save == NULL || cell < 0 || cell >= 97) {
        return 0;
    }
    return *(const uint16_t GAME_PTR)(save + 0x1808 + cell * 0x38 + 0x34);
}

static int evoz_slot_item(int cell, int set, int slot) {
    const unsigned char GAME_PTR save = (const unsigned char GAME_PTR)gSaveData;

    if (save == NULL || cell < 0 || cell >= 97 || set < 0 || set > 2 || slot < 0 || slot >= EVOZ_SLOTS) {
        return 0;
    }
    return *(const uint16_t GAME_PTR)(save + 0x1808 + cell * 0x38 + (set * EVOZ_SLOTS + slot) * 2);
}

static void evo_custom(void) {
    static int open, state, chara, plate, set, slot, action, tab, cur, zp, digit, pass;
    A11yEvoZ GAME_PTR e = gEvoZ;
    char text[A11Y_TEXT], name[256];
    int cell, id, len, entered;

    if (e == NULL) {
        open = 0;
        return;
    }
    if (!(e->flags & EVOZ_STARTED) || e->dialogState != 0 || gSaveData == NULL ||
        (gDialog != NULL && (gDialog->flags & DIALOG_FLAG_OPEN))) {
        return; /* (a question: the dialog's reader says it) */
    }
    if (!open) {
        heading(tr("Character Customize"));
        open = 1;
        state = chara = plate = set = slot = action = tab = cur = zp = digit = -1;
    }
    cell = e->col + e->row * 7;
    entered = e->state != state;
    switch (e->state) {
    case EVOZ_ST_GRID:
        if (e->chara >= 0 && (entered || e->chara != chara)) {
            chara_name(name, sizeof(name), e->text[0], e->text[1], e->chara);
            len = snprintf(text, sizeof(text), tr("%s, ability limit %d, %d item slots"), name, evoz_custom_level(cell),
                           e->capacity);
            if (len > 0 && len < (int)sizeof(text)) { /* (the status panel's experience) */
                if (e->nextExp != 0) {
                    snprintf(text + len, sizeof(text) - len, tr(". Experience %d, next level at %d"), e->exp, e->nextExp);
                } else {
                    snprintf(text + len, sizeof(text) - len, "%s", tr(". Last level"));
                }
            }
            PortA11y_Say(text, follow());
            chara = e->chara;
        }
        break;
    case EVOZ_ST_MENU:
        if (e->cur[1] >= 0 && e->cur[1] < 3 && (entered || e->cur[1] != plate)) {
            text[0] = '\0';
            if (entered && e->cur[2] >= 0 && e->cur[2] < 3) {
                snprintf(text, sizeof(text), tr("Item set %d of 3. "), e->cur[2] + 1);
            }
            len = (int)strlen(text);
            snprintf(text + len, sizeof(text) - len, "%s", tr(kEvoZMenu[e->cur[1]]));
            if (e->cur[1] == 2 && e->nextExp == 0) { /* (at the last level the points have nothing to buy) */
                len = (int)strlen(text);
                snprintf(text + len, sizeof(text) - len, ", %s", tr("unavailable"));
            }
            add_position(text, sizeof(text), e->cur[1], 3);
            if (entered) {
                len = (int)strlen(text);
                snprintf(text + len, sizeof(text) - len, ". %s", tr("Left and right change the item set"));
            }
            PortA11y_Say(text, follow());
            plate = e->cur[1];
        } else if (e->cur[2] >= 0 && e->cur[2] < 3 && e->cur[2] != set) {
            snprintf(text, sizeof(text), tr("Item set %d"), e->cur[2] + 1);
            PortA11y_Say(text, follow());
        }
        set = e->cur[2];
        break;
    case EVOZ_ST_SLOTS:
        if (e->cur[3] >= 0 && e->cur[3] < EVOZ_SLOTS && e->cur[8] >= 0 && e->cur[8] < 4 &&
            (entered || e->cur[3] != slot || e->cur[8] != action)) {
            len = 0;
            text[0] = '\0';
            if (entered || e->cur[3] != slot) {
                id = evoz_slot_item(cell, e->set, e->cur[3]);
                if (id <= 0 || text_line(name, sizeof(name), e->text[2], id - 1) == 0) {
                    snprintf(name, sizeof(name), "%s", tr("Empty slot"));
                }
                if (e->cur[3] == EVOZ_SLOTS - 1) { /* (the eighth slot takes only the special items) */
                    len = snprintf(text, sizeof(text), tr("Special slot: %s. "), name);
                } else {
                    len = snprintf(text, sizeof(text), tr("Slot %d of %d: %s. "), e->cur[3] + 1, EVOZ_SLOTS, name);
                }
            }
            snprintf(text + len, sizeof(text) - len, "%s", tr(kEvoZActions[e->cur[8]]));
            if (entered) {
                len = (int)strlen(text);
                snprintf(text + len, sizeof(text) - len, ". %s", tr("Left and right choose the action"));
            }
            PortA11y_Say(text, follow());
            slot = e->cur[3];
            action = e->cur[8];
        }
        break;
    case EVOZ_ST_LIST:
        if (e->listTab >= 0 && e->listTab < 4 && (entered || e->listTab != tab || e->listCur[e->listTab] != cur)) {
            int count = e->listCount[e->listTab], idx = e->listCur[e->listTab];

            text[0] = '\0';
            if (entered || e->listTab != tab) {
                snprintf(text, sizeof(text), tr("Tab %d of %d%s. "), e->listTab + 1, 4,
                         e->listTab == 0 ? tr(", all") : e->listTab == 3 ? tr(", special slot items") : "");
            }
            len = (int)strlen(text);
            if (count <= 0 || idx < 0 || idx >= count || idx >= 350) {
                snprintf(text + len, sizeof(text) - len, "%s", tr("No items"));
            } else {
                id = e->listIds[e->listTab][idx];
                if (id < 0 || text_line(name, sizeof(name), e->text[2], id) == 0) {
                    snprintf(name, sizeof(name), tr("Item %d"), id + 1);
                }
                snprintf(text + len, sizeof(text) - len, "%s", name);
                add_position(text, sizeof(text), idx, count);
            }
            PortA11y_Say(text, follow());
            tab = e->listTab;
            cur = e->listCur[e->listTab];
        }
        break;
    case EVOZ_ST_HELP:
        if (entered) {
            item_help(e->helpItem);
        }
        break;
    case EVOZ_ST_PASSWORD: /* the password window: its code, once it is written */
        if (entered) {
            pass = 1;
        }
        if (pass && say_password()) {
            pass = 0;
        }
        break;
    case EVOZ_ST_ZP:
        if (entered || e->zp != zp) {
            len = snprintf(text, sizeof(text), tr("%d Z points, %d needed for the next level, you have %d"), e->zp,
                           e->expLeft, gSaveData->money);
            if (entered && len > 0 && len < (int)sizeof(text)) {
                snprintf(text + len, sizeof(text) - len, ". %s",
                         tr("Up and down change the amount, left and right choose the digit, X uses them"));
            }
            PortA11y_Say(text, follow());
            zp = e->zp;
        } else if (e->cur[5] != digit && e->cur[5] >= 0 && e->cur[5] < 5) {
            static const char *const kDigits[5] = {"units", "tens", "hundreds", "thousands", "ten thousands"};

            PortA11y_Say(tr(kDigits[e->cur[5]]), follow());
        }
        digit = e->cur[5];
        break;
    case EVOZ_ST_LEVEL_UP:
        if (entered) {
            snprintf(text, sizeof(text), tr("Ability limit up. It is now %d"), evoz_custom_level(cell));
            PortA11y_Say(text, follow());
        }
        break;
    }
    if (e->state != EVOZ_ST_ZP) {
        zp = digit = -1;
    }
    state = e->state;
}

/* (ShenCfm_Update: cursor 0 answers yes, 1 no, and 2 opens the details; the header's comment has the last two swapped) */
static const char *const kShenCfm[3] = {"Choose", "Cancel", "Details"};

/* 1 when the whole name `whole` starts as the list's short `shown` does (its first three letters, case aside): the
   whole name is the same thing's, not another's. */
static int same_start(const char *whole, const char *shown) {
    int i;

    for (i = 0; i < 3; i++) {
        if (whole[i] == '\0' || shown[i] == '\0' || (whole[i] | 0x20) != (shown[i] | 0x20)) {
            return 0;
        }
    }
    return 1;
}

/* One wish of the list: row `n` from the first (the nodes are linked in a circle). The name is the game's line
   `no` of the rows' text, +4 for the dragon that grants three wishes, +11 for the third one. */
static int shen_wish_name(A11yShen GAME_PTR w, int row, char *out, int cap) {
    A11yShenNode GAME_PTR node = w->top;
    int i, line;

    for (i = 0; i < row && node != NULL; i++) {
        node = node->next;
    }
    out[0] = '\0';
    if (node == NULL || w->font == NULL) {
        return 0;
    }
    line = (int)node->no + (w->dragon == 1 ? 4 : w->dragon == 2 ? 11 : 0);
    if (text_line(out, cap, w->font, line) == 0) {
        return 0;
    }
    /* the list shows a short name: an item's whole name from the item text when it is loaded, the money with what
       it is ("50000": Z points) */
    if (node->kind <= 2 && node->id >= 1) {
        char whole[256];

        whole[0] = '\0';
        if (node->kind == 0 && gItemHelp != NULL && node->id <= SAVE_ITEMS) {
            text_line(whole, sizeof(whole), gItemHelp->nameText, node->id - 1);
        } else if (node->kind == 1 && node->id - 1 < CHARSEL_STAGE_RANDOM) {
            snprintf(whole, sizeof(whole), "%s", stage_name(node->id - 1));
        } else if (node->kind == 2 && node->id - 1 < MCHR_RANDOM && sNameCache[node->id - 1][0] != '\0') {
            snprintf(whole, sizeof(whole), "%s", sNameCache[node->id - 1]);
        }
        if (same_start(whole, out) && strlen(whole) > strlen(out)) { /* "Des. - Medi": "Desierto, mediodía" */
            snprintf(out, cap, "%s", whole);
        }
    } else if (node->kind == 3) {
        char money[64];

        snprintf(money, sizeof(money), "%s", out);
        snprintf(out, cap, tr("%s Z Points"), money);
    }
    return (int)strlen(out);
}

static void shen_menu(void) {
    static int open, state, cursor, wish, detail;
    A11yShen GAME_PTR w = gPortShen;
    char text[A11Y_TEXT], name[256];
    int count;

    if (w == NULL) {
        open = 0;
        return;
    }
    if (!(w->flags & SHEN_FLAG_LIST_ON) || w->cursor < 0 || w->cursor > 3) {
        return; /* (the dragon is still greeting) */
    }
    if (!open) {
        heading(tr("Shenron"));
        open = 1;
        state = cursor = wish = -1;
    }
    count = w->dragon == 1 ? 7 : 4;
    if (w->state == SHEN_ST_SELECT) {
        A11yShenNode GAME_PTR node = w->top;
        int i;

        for (i = 0; i < w->cursor && node != NULL; i++) {
            node = node->next;
        }
        if (node != NULL && (state != SHEN_ST_SELECT || (int)node->no != wish)) {
            if (shen_wish_name(w, w->cursor, name, sizeof(name)) == 0) {
                snprintf(name, sizeof(name), tr("Wish %d"), (int)node->no + 1);
            }
            snprintf(text, sizeof(text), "%s", name);
            if (shen_owned((int)node->kind, node->id - 1)) {
                snprintf(text + strlen(text), sizeof(text) - strlen(text), ". %s", tr("You already have this"));
            }
            add_position(text, sizeof(text), (int)node->no, count);
            PortA11y_Say(text, follow());
            wish = (int)node->no;
        }
    } else if (w->state == SHEN_ST_CONFIRM && gShenCfm != NULL && gShenCfm->cursor >= 0 && gShenCfm->cursor < 3 &&
               (state != SHEN_ST_CONFIRM || gShenCfm->cursor != cursor)) {
        text[0] = '\0';
        if (state != SHEN_ST_CONFIRM && shen_wish_name(w, w->cursor, name, sizeof(name)) > 0) {
            snprintf(text, sizeof(text), tr("%s. Is this your wish? "), name);
        }
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s", trc("shenron", kShenCfm[gShenCfm->cursor]));
        if (gShenCfm->cursor == 0 && shen_owned(gShenCfm->kind, gShenCfm->id)) {
            snprintf(text + strlen(text), sizeof(text) - strlen(text), ". %s", tr("You already have this, you cannot wish for it"));
        } else if (gShenCfm->cursor == 2 && !gShenCfm->hasDetail) {
            snprintf(text + strlen(text), sizeof(text) - strlen(text), ". %s", tr("Not available"));
        }
        add_position(text, sizeof(text), gShenCfm->cursor, 3);
        PortA11y_Say(text, follow());
        cursor = gShenCfm->cursor;
    }
    if (w->state == SHEN_ST_CONFIRM && gShenCfm != NULL) { /* the item's details page */
        if (gShenCfm->detail == 1 && !detail && gShenCfm->kind == 0) {
            item_help(gShenCfm->id);
        }
        detail = gShenCfm->detail == 1;
    } else {
        detail = 0;
    }
    state = w->state;
}

/* ---- the item panel of the selects (the items of a set) ---- */

/* include/menu/menu_g.h: ItemPanel (src/menu/menu_g.c), one per side, shared by every select that offers item sets
   (the versus selects, the one-fighter and team selects): the set's items, with the ability limit the character has
   and what the set uses of it. Its names are the caller's text (section 15). The cursor goes through the rows in use
   (`count`) and the eighth row (ITEMPANEL_LAST, menu_g.h's ITEMPANEL_BACK), which is always reachable: an item row
   like the others (ItemPanel_Draw draws its item, X returns it), not a "back" button. */
typedef struct {
    unsigned char type;      /* 0x00 */
    unsigned char unk1[2];
    unsigned char slots;     /* 0x03: item slots it takes */
    char unk4[0x28 - 4];
} A11yItemEntry;             /* MItemEntry */
LAYOUT_ASSERT(sizeof(A11yItemEntry) == 0x28, "MItemEntry");
typedef struct {
    uint32_t GAME_PTR text[3]; /* 0x00: character names, form names, item names */
    char unkC[0x94 - 0xC];
    int flags;               /* 0x94: ITEMPANEL_ */
    int chara;               /* 0x98 */
    int set;                 /* 0x9C: item set + 1 */
    int limit;               /* 0xA0: item slots the character has */
    int used;                /* 0xA4: what the set takes of them */
    int count;               /* 0xA8: rows in use */
    int cursor;              /* 0xAC: row, 0..count - 1 or ITEMPANEL_LAST */
    uint16_t item[8];        /* 0xB0: item ids + 1, 0 empty */
    char unkC0[0x6C4 - 0xC0];
    A11yItemEntry GAME_PTR items; /* 0x6C4 */
} A11yItemPanel;
LAYOUT_ASSERT(offsetof(A11yItemPanel, flags) == 0x94 && offsetof(A11yItemPanel, cursor) == 0xAC &&
                  offsetof(A11yItemPanel, item) == 0xB0 && offsetof(A11yItemPanel, items) == 0x6C4, "ItemPanel");
extern A11yItemPanel GAME_PTR gItemPanel[2];
#define ITEMPANEL_SHOWN 8
#define ITEMPANEL_CLOSING 0x10
#define ITEMPANEL_LAST 7 /* the eighth row, always reachable (menu_g.h: ITEMPANEL_BACK) */

/* The panel of each side while it is open: the set, its character and the slots it takes, then the row under the
   cursor (the item's name and the slots it takes, or an empty row) with its place among the rows the cursor reaches.
   With both sides' panels open, the side is said first. */
extern int gPortItemHelpSeq, gPortItemHelpDrawnSeq, gPortItemHelpItem; /* src/menu/menu_v_c.c */

static void item_panel(void) {
    static int open[2], row[2], helpSaid = -1;
    A11yItemPanel GAME_PTR p;
    char text[A11Y_TEXT], name[256];
    int side, id, both, n, rows, place;

    /* X on an item opens its details page over the panel (the select opens it, then draws the item): said once
       the page has drawn the item it was opened for */
    if (!((gItemPanel[0] != NULL && (gItemPanel[0]->flags & ITEMPANEL_SHOWN)) ||
          (gItemPanel[1] != NULL && (gItemPanel[1]->flags & ITEMPANEL_SHOWN)))) {
        helpSaid = gPortItemHelpSeq; /* (a page opened by another screen, the shop's, is that screen's to say) */
    } else if (gPortItemHelpSeq != helpSaid && gPortItemHelpDrawnSeq == gPortItemHelpSeq) {
        helpSaid = gPortItemHelpSeq;
        item_help(gPortItemHelpItem);
    }

    both = gItemPanel[0] != NULL && gItemPanel[1] != NULL && (gItemPanel[0]->flags & ITEMPANEL_SHOWN) &&
           (gItemPanel[1]->flags & ITEMPANEL_SHOWN);
    for (side = 0; side < 2; side++) {
        p = gItemPanel[side];
        if (p == NULL || !(p->flags & ITEMPANEL_SHOWN) || (p->flags & ITEMPANEL_CLOSING)) {
            open[side] = 0;
            continue;
        }
        n = 0;
        text[0] = '\0';
        if (both) { /* "Player 2: " before what is said */
            n = snprintf(text, sizeof(text), tr("Player %d: %s"), side + 1, "");
        }
        if (!open[side]) {
            open[side] = 1;
            row[side] = -1;
            chara_name(name, sizeof(name), p->text[0], p->text[1], p->chara);
            snprintf(text + n, sizeof(text) - n, tr("Item set %d of %s: %d of %d slots used"), p->set, name, p->used,
                     p->limit);
            PortA11y_Say(text, follow());
            text[n] = '\0'; /* (the prefix again for the row) */
        }
        if (p->cursor == row[side] || p->cursor < 0 || p->cursor > ITEMPANEL_LAST) {
            continue;
        }
        row[side] = p->cursor;
        if ((id = p->item[p->cursor]) == 0 || id > SAVE_ITEMS ||
                   text_line(name, sizeof(name), p->text[2], id - 1) == 0) {
            snprintf(text + n, sizeof(text) - n, "%s", tr("Empty slot"));
        } else if (p->items != NULL && p->items[id - 1].slots > 0) {
            snprintf(text + n, sizeof(text) - n, tr("%s, %d slots"), name, p->items[id - 1].slots);
        } else {
            snprintf(text + n, sizeof(text) - n, "%s", name);
        }
        /* the rows the cursor reaches: those in use, then the eighth (when they do not already take it) */
        rows = p->count < 0 ? 0 : p->count > ITEMPANEL_LAST ? ITEMPANEL_LAST : p->count;
        place = p->cursor == ITEMPANEL_LAST ? rows : p->cursor;
        add_position(text, sizeof(text), place, rows + 1);
        PortA11y_Say(text, follow());
    }
}

/* ---- Sim Dragon: the board (mode 22), its mini games and its result (mode 23) ---- */

/* include/menu/menu_q.h: SimState, the run, kept in gProgress + 0x64C between the screens and the fights. */
typedef struct {
    int level;               /* 0x00: 0..6 */
    int stat[4];             /* 0x04: attack, defence, health in percent, points / 100 */
    int unk14;
    int item[3];             /* 0x18: item ids (0-based), -1 none; a ring */
    int itemHead;            /* 0x24: the oldest */
    int turn;                /* 0x28: turns played; / 10 the round, % 10 the turn of the round */
    int unk2C;
    int wait;                /* 0x30 */
    int off;                 /* 0x34: bit n, button n of the board greyed out */
} A11ySimRun;
LAYOUT_ASSERT(sizeof(A11ySimRun) == 0x38, "SimState");
#define SIM_RUN ((A11ySimRun GAME_PTR)((uint8_t GAME_PTR)gProgress + 0x64C))
#define SIM_PLAYER (((int GAME_PTR)gProgress)[0x45C / 4]) /* the player's fighter (QMember.chara) */
#define SIM_STATS 4
#define SIM_ITEMS 3

/* include/menu/menu_q.h: SimDay (src/menu/menu_q_b.c), the board: four buttons (training, an event, a rest, a full
   recovery), the three trainings behind the first, the turn's event script (whose lines the message window shows:
   msg_window), its yes / no choice, the fight announced on the tenth turn, and the window START opens (back, the
   items carried, quit). The buttons and the window's rows are pictures; the message window's line describes the
   button under the cursor (line 0x50 + button, 0x54 + training). */
typedef struct {
    int max;                 /* highest attack and defence at this level */
    int need;
} A11ySimLevel;
typedef struct {
    char unk0[0x18];
    uint32_t GAME_PTR msgText;  /* 0x018: section 24, the message window's lines */
    uint32_t GAME_PTR text;     /* 0x01C: section 32, the item names */
    char unk20[0x550 - 0x20];
    int flags;                  /* 0x550: SIMDAY_ */
    int loadState;
    int cur[13];                /* 0x558: the cursor of each state */
    int timer;                  /* 0x58C */
    int state;                  /* 0x590: SIMDAY_ST_ */
    int prevState;
    int talk[2];
    int msgLine;                /* 0x5A0: -1 none */
    int menuText;               /* 0x5A4 */
    int bgm;
    int wait;
    int day;                    /* 0x5B0: turn of the round, 0..9 */
    char unk5B4[0xB58 - 0x5B4];
    int enemyChara;             /* 0xB58: the opponent of the fight set up */
    char unkB5C[4];
    A11ySimLevel GAME_PTR level; /* 0xB60: section 30 */
    int event;                  /* 0xB64: the script running (gSimEvent) */
    int seq;                    /* 0xB68: its step */
    int seqTimer;
} A11ySimDay;
LAYOUT_ASSERT(offsetof(A11ySimDay, flags) == 0x550 && offsetof(A11ySimDay, state) == 0x590 &&
                  offsetof(A11ySimDay, msgLine) == 0x5A0 && offsetof(A11ySimDay, day) == 0x5B0 &&
                  offsetof(A11ySimDay, enemyChara) == 0xB58 && offsetof(A11ySimDay, level) == 0xB60 &&
                  offsetof(A11ySimDay, event) == 0xB64 && offsetof(A11ySimDay, seq) == 0xB68, "SimDay");
extern A11ySimDay GAME_PTR gSimDay; /* NULL outside the board */
#define SIMDAY_STARTED 4
#define SIMDAY_FACES_READY 0x10
#define SIMDAY_ST_BOARD 0
#define SIMDAY_ST_TRAIN 1
#define SIMDAY_ST_SELECT 2
#define SIMDAY_ST_SCRIPT 3
#define SIMDAY_ST_VERSUS 5
#define SIMDAY_ST_WINDOW 6
#define SIMDAY_ST_WINDOW_ITEMS 7
#define SIMDAY_ST_ROUND 10       /* the round's picture, then its wait for X (11) */
#define SIMDAY_ST_ROUND_WAIT 11
#define SIMDAY_LINE_BUTTON 0x50  /* + button: what the board's button does */
#define SIMDAY_LINE_TRAIN 0x54   /* + training */
#define SIM_LEVEL_MAX 6
#define SIM_LAST_TURN 69
static const char *const kSimWindow[3] = {"Back to the game", "Confirm Z Items", "End Sim Dragon"};

/* The card game (event 28), the shell game (event 34) and the rock game (event 32): their work in the game's .bss
   (include/menu/menu_t.h, menu_u.h). */
typedef struct {
    int param;               /* cards on the table */
    int seconds;
    int points, gain, loss, turn;
} A11ySimTrain;
extern const A11ySimTrain gSimTrain0[5];
extern int gSimCardShown[10]; /* the card on each place */
extern int gSimCardNext;      /* -1: a wrong pick */
extern int gSimCardRank;
extern unsigned char gSimCardPicked;
extern int gSimPopoTarget, gSimPopoA, gSimPopoB, gSimPopoCount, gSimPopoWon;
extern int gSimRockLeft, gSimRockHits;
#define SIMEV_CARDS 28
#define SIMEV_ROCKS 32
#define SIMEV_SHELLS 34
#define SIM_SHELLS 5


/* An item's name from the board's text, or its number. */
static void sim_item_name(char *out, int cap, int item) {
    A11ySimDay GAME_PTR d = gSimDay;

    if (d == NULL || item < 0 || item >= SAVE_ITEMS || text_line(out, cap, d->text, item) == 0) {
        snprintf(out, cap, tr("Item %d"), item + 1);
    }
}

/* The items carried, oldest first: "a, b" or "No items". */
static void sim_items(char *out, int cap) {
    A11ySimRun GAME_PTR r = SIM_RUN;
    char name[256];
    size_t n = 0;
    int i, item;

    out[0] = '\0';
    for (i = 0; i < SIM_ITEMS; i++) {
        item = r->item[(r->itemHead + i) % SIM_ITEMS];
        if (item < 0) {
            continue;
        }
        sim_item_name(name, sizeof(name), item);
        n += (size_t)snprintf(out + n, cap - n, "%s%s", n > 0 ? ", " : "", name);
        if (n >= (size_t)cap) {
            return;
        }
    }
    if (n == 0) {
        snprintf(out, cap, "%s", tr("No items"));
    }
}

/* The name of board button `button` (0 train, 1 explore, 2 rest, 3 senzu): the bracketed word of its line. */
static void sim_button_name(char *out, int cap, int button) {
    A11ySimDay GAME_PTR d = gSimDay;
    char line[A11Y_TEXT], *end;

    if (d == NULL || text_line(line, sizeof(line), d->msgText, SIMDAY_LINE_BUTTON + button) == 0 || line[0] != '[' ||
        (end = strchr(line, ']')) == NULL) {
        snprintf(out, cap, trc("menu", "Item %d"), button + 1);
        return;
    }
    *end = '\0';
    snprintf(out, cap, "%s", line + 1);
}

/* The board's greyed-out buttons (the cursor skips them) into out at n, as ". Not available: Senzu, 12 turns": the
   senzu waits turns after it is eaten, training and exploring wait for health above 20 percent. */
static size_t sim_blocked(char *out, size_t cap, size_t n) {
    A11ySimRun GAME_PTR r = SIM_RUN;
    char name[128];
    int i, first = 1;

    for (i = 0; i < 4 && n < cap; i++) {
        if (!((r->off >> i) & 1)) {
            continue;
        }
        sim_button_name(name, sizeof(name), i);
        n += (size_t)snprintf(out + n, cap - n, "%s%s", first ? tr(". Not available: ") : ", ", name);
        if (i == 3 && r->wait > 0 && n < cap) {
            n += (size_t)snprintf(out + n, cap - n, tr(" (%d turns)"), r->wait);
        } else if (i < 2 && n < cap) {
            n += (size_t)snprintf(out + n, cap - n, "%s", tr(" (little health)"));
        }
        first = 0;
    }
    return n;
}

/* The turns until the round's fight (it is on the last turn) into out at n. */
static size_t sim_fight_in(char *out, size_t cap, size_t n, int turn) {
    int left = 9 - turn % 10;

    if (n < cap) {
        if (left > 0) {
            n += (size_t)snprintf(out + n, cap - n, left == 1 ? tr(". The fight next turn") : tr(". The fight in %d turns"),
                                  left);
        } else {
            n += (size_t)snprintf(out + n, cap - n, "%s", tr(". The fight is this turn"));
        }
    }
    return n;
}

/* The board's state: round, turn, level, the four stats and the items. Also on F3 while the board is on. */
static void sim_status(int flags) {
    A11ySimDay GAME_PTR d = gSimDay;
    A11ySimRun GAME_PTR r = SIM_RUN;
    char text[A11Y_TEXT], items[A11Y_TEXT / 2];
    int max = d != NULL && d->level != NULL && r->level >= 0 && r->level <= SIM_LEVEL_MAX ? d->level[r->level].max : 0;

    size_t n;

    sim_items(items, sizeof(items));
    n = (size_t)snprintf(text, sizeof(text),
                         tr("Round %d, turn %d of %d. Level %d. Attack %d and defence %d, of %d. Health %d percent. "
                            "Points %d. Items: %s"),
                         r->turn / 10 + 1, r->turn % 10 + 1, 10, r->level + 1, r->stat[0], r->stat[1], max, r->stat[2],
                         r->stat[3] * 100, items);
    n = sim_fight_in(text, sizeof(text), n, r->turn);
    sim_blocked(text, sizeof(text), n);
    say_long(text, flags);
}

/* 1 when the board is on (F3 says its state then: fight_gauges). */
static int sim_day_on(void) {
    return gSimDay != NULL && (gSimDay->flags & SIMDAY_STARTED) && gProgress != NULL;
}

/* What changed in the run since it was last told: the stats, the level and the items, once they have held still
   for a moment (attack and defence count up in steps). */
static void sim_changes(int reset) {
    static A11ySimRun said;
    static int key, since;
    A11ySimRun GAME_PTR r = SIM_RUN;
    static const char *const kStat[SIM_STATS] = {"Attack %+d, now %d", "Defence %+d, now %d",
                                                 "Health %+d percent, now %d", "Points %+d, now %d"};
    char text[A11Y_TEXT], name[256];
    size_t n = 0;
    int i, j, k, now = 0, found, items[SIM_ITEMS];

    for (i = 0; i < SIM_STATS; i++) {
        now = now * 31 + r->stat[i];
    }
    for (i = 0; i < SIM_ITEMS; i++) {
        items[i] = r->item[i];
        now = now * 31 + items[i];
    }
    now = now * 31 + r->level;
    if (reset) {
        said = *r;
        key = now;
        since = sBlank;
        return;
    }
    if (now != key) {
        key = now;
        since = sBlank;
        return;
    }
    if (sBlank - since < 15) {
        return;
    }
    text[0] = '\0';
    for (i = 0; i < SIM_STATS; i++) {
        if (r->stat[i] != said.stat[i] && n < sizeof(text)) {
            int mul = i == 3 ? 100 : 1;

            n += (size_t)snprintf(text + n, sizeof(text) - n, "%s", n > 0 ? ". " : "");
            if (n < sizeof(text)) {
                n += (size_t)snprintf(text + n, sizeof(text) - n, tr(kStat[i]), (r->stat[i] - said.stat[i]) * mul,
                                      r->stat[i] * mul);
            }
        }
    }
    if (r->level > said.level && n < sizeof(text)) {
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%s", n > 0 ? ". " : "");
        if (n < sizeof(text)) {
            n += (size_t)snprintf(text + n, sizeof(text) - n, tr("Level up: level %d"), r->level + 1);
        }
    }
    for (i = 0; i < SIM_ITEMS; i++) { /* an item that came, then one that went */
        for (k = 0; k < 2; k++) {
            const int *a = k == 0 ? items : said.item;
            const int *b = k == 0 ? said.item : items;

            if (a[i] < 0) {
                continue;
            }
            for (found = 0, j = 0; j < SIM_ITEMS; j++) {
                found |= b[j] == a[i];
            }
            if (!found && n < sizeof(text)) {
                sim_item_name(name, sizeof(name), a[i]);
                n += (size_t)snprintf(text + n, sizeof(text) - n, "%s", n > 0 ? ". " : "");
                if (n < sizeof(text)) {
                    n += (size_t)snprintf(text + n, sizeof(text) - n, k == 0 ? tr("New item: %s") : tr("Item lost: %s"),
                                          name);
                }
            }
        }
    }
    said = *r;
    if (text[0] != '\0') {
        PortA11y_Say(text, 0);
    }
}

/* The card game: the cards while they lie face up, then the place under the cursor and each card picked. */
static void sim_cards(A11ySimDay GAME_PTR d, int fresh) {
    static int seq, place;
    char text[A11Y_TEXT];
    size_t n;
    int i, count = gSimCardRank >= 0 && gSimCardRank < 5 ? gSimTrain0[gSimCardRank].param : 0;

    if (fresh) {
        seq = place = -1;
    }
    if (count <= 0 || count > 10) {
        return;
    }
    if (d->seq == 12 && seq != 12) { /* face up: the cards from left to right */
        n = (size_t)snprintf(text, sizeof(text), "%s", tr("Cards, from the left: "));
        for (i = 0; i < count && n < sizeof(text); i++) {
            n += (size_t)snprintf(text + n, sizeof(text) - n, "%s%d", i > 0 ? ", " : "", gSimCardShown[i] + 1);
        }
        PortA11y_Say(text, A11Y_INTERRUPT);
    } else if (d->seq == 16 && seq != 16 && place >= 0 && place < count) { /* the card picked turns over */
        snprintf(text, sizeof(text), gSimCardNext < 0 ? tr("Card %d, wrong") : tr("Card %d, right"),
                 gSimCardShown[place] + 1);
        PortA11y_Say(text, A11Y_INTERRUPT);
    } else if (d->seq == 15 && (seq != 15 || d->cur[SIMDAY_ST_SCRIPT] != place)) {
        place = d->cur[SIMDAY_ST_SCRIPT];
        if (place >= 0 && place < count) {
            snprintf(text, sizeof(text), tr("Place %d of %d"), place + 1, count);
            PortA11y_Say(text, seq != 15 ? 0 : follow());
        }
    }
    seq = d->seq;
}

/* The shell game: where the mark is, each swap as it starts (the pair), then the figure under the cursor and
   whether the pick was right. */
static void sim_shells(A11ySimDay GAME_PTR d, int fresh) {
    static int seq, swaps, pick;
    char text[A11Y_TEXT];

    if (fresh) {
        seq = swaps = pick = -1;
    }
    if (d->seq == 10 && seq != 10 && gSimPopoTarget >= 0 && gSimPopoTarget < SIM_SHELLS) {
        snprintf(text, sizeof(text), tr("The mark is under figure %d of %d"), gSimPopoTarget + 1, SIM_SHELLS);
        PortA11y_Say(text, A11Y_INTERRUPT);
        swaps = 0;
    } else if (d->seq == 15 && gSimPopoCount != swaps) {
        swaps = gSimPopoCount;
        snprintf(text, sizeof(text), tr("%d and %d"), gSimPopoA + 1, gSimPopoB + 1);
        PortA11y_Say(text, 0);
    } else if (d->seq == 16 && (seq != 16 || d->cur[SIMDAY_ST_SCRIPT] != pick)) {
        pick = d->cur[SIMDAY_ST_SCRIPT];
        if (pick >= 0 && pick < SIM_SHELLS) {
            snprintf(text, sizeof(text), tr("Figure %d of %d"), pick + 1, SIM_SHELLS);
            PortA11y_Say(text, seq != 16 ? 0 : follow());
        }
    } else if (d->seq == 18 && seq != 18) {
        PortA11y_Say(gSimPopoWon ? tr("Right") : tr("Wrong"), A11Y_INTERRUPT);
    }
    seq = d->seq;
}

/* The rock game: only how many rocks were broken when it ends (the swing is a matter of timing, not read). */
static void sim_rocks(A11ySimDay GAME_PTR d, int fresh) {
    static int left;
    char text[96];

    if (fresh) {
        left = -1;
    }
    if (gSimRockLeft != left && left > 0 && gSimRockLeft < left) {
        snprintf(text, sizeof(text), tr("Rocks broken: %d"), gSimRockHits);
        PortA11y_Say(text, follow());
    }
    left = gSimRockLeft;
    (void)d;
}

/* The board: the button or the training under the cursor with what the game says it does, the yes / no of an event,
   the fight announced, the START window and its items, the turn when it changes and what an event changed. */
/* A line of the board's message window as said: "[Train] Spend health..." without the brackets ("Train. Spend
   health..."), the name being the button's. */
static void sim_unbracket(char *line) {
    char *end;
    size_t n;

    if (line[0] != '[' || (end = strchr(line, ']')) == NULL || end == line + 1) {
        return;
    }
    n = (size_t)(end - line - 1);
    memmove(line, line + 1, n);
    line[n] = '.';
    memmove(line + n + 1, end + 1, strlen(end + 1) + 1);
}

/* 1 while the run carries an item (the START window's second row is skipped without one). */
static int sim_has_items(void) {
    int i;

    for (i = 0; i < 3; i++) {
        if (SIM_RUN->item[i] >= 0) {
            return 1;
        }
    }
    return 0;
}

static void sim_day(void) {
    static int open, state, cur, turn, event, versus, off, round, said = -1;
    A11ySimDay GAME_PTR d = gSimDay;
    A11ySimRun GAME_PTR r;
    char text[A11Y_TEXT], line[A11Y_TEXT], name[128], foe[128];
    int now, entered;

    sSimMsg = 0;
    if (d == NULL || gProgress == NULL) {
        open = 0;
        said = -1;
        return;
    }
    if (!(d->flags & SIMDAY_STARTED)) {
        return;
    }
    /* the board's message window is read here alone, in every state (msg_window stays quiet) */
    sSimMsg = 1;
    r = SIM_RUN;
    if (!open) {
        open = 1;
        state = cur = event = versus = round = -1;
        turn = r->turn;
        off = r->off;
        sim_status(follow());
        PortA11y_Say(tr("F3 repeats the board's state"), 0);
        sim_changes(1);
    }
    entered = d->state != state;
    switch (d->state) {
    case SIMDAY_ST_BOARD:
    case SIMDAY_ST_TRAIN:
        /* the cursor's button or training: the message window shows its line, said with it */
        if (r->turn != turn) {
            size_t n;

            turn = r->turn;
            n = (size_t)snprintf(text, sizeof(text), tr("Round %d, turn %d of %d"), turn / 10 + 1, turn % 10 + 1, 10);
            sim_fight_in(text, sizeof(text), n, turn);
            PortA11y_Say(text, 0);
        }
        if (r->off != off) { /* a button greyed out or open again (the cursor skips the greyed ones) */
            int i;

            for (i = 0; i < 4; i++) {
                if (((r->off ^ off) >> i) & 1) {
                    sim_button_name(name, sizeof(name), i);
                    snprintf(text, sizeof(text), (r->off >> i) & 1 ? tr("%s: not available") : tr("%s: available again"),
                             name);
                    PortA11y_Say(text, 0);
                }
            }
            off = r->off;
        }
        said = d->msgLine;
        now = d->cur[d->state];
        if (!entered && now == cur) {
            break;
        }
        cur = now;
        if (text_line(line, sizeof(line),
                      d->msgText, (d->state == SIMDAY_ST_BOARD ? SIMDAY_LINE_BUTTON : SIMDAY_LINE_TRAIN) + now) == 0) {
            snprintf(line, sizeof(line), trc("menu", "Item %d"), now + 1);
        }
        sim_unbracket(line);
        say_item(line, now, d->state == SIMDAY_ST_BOARD ? 4 : 3, follow());
        break;
    case SIMDAY_ST_SELECT: /* the question (the message window's line, said here with the answer) and yes / no */
        now = d->cur[SIMDAY_ST_SELECT];
        if ((entered || now != cur) && now >= 0 && now < 2) {
            cur = now;
            if (entered && d->msgLine >= 0 && d->msgLine != said &&
                text_line(line, sizeof(line), d->msgText, d->msgLine) > 0) {
                PortA11y_Say(line, A11Y_INTERRUPT);
            }
            said = d->msgLine;
            say_item(tr(now == 0 ? "Yes" : "No"), now, 2, entered ? 0 : follow());
        }
        break;
    case SIMDAY_ST_VERSUS:
        if (versus != r->turn && (d->flags & SIMDAY_FACES_READY)) {
            versus = r->turn;
            cached_name(name, sizeof(name), SIM_PLAYER);
            cached_name(foe, sizeof(foe), d->enemyChara);
            snprintf(text, sizeof(text), tr("Round %d fight: %s versus %s. X to go on"), r->turn / 10 + 1, name, foe);
            PortA11y_Say(text, 0);
        }
        break;
    case SIMDAY_ST_ROUND:
    case SIMDAY_ST_ROUND_WAIT: /* the round's picture: its number, the fighters' lines (voiced), X starts the fight */
        if (round != r->turn) {
            round = r->turn;
            snprintf(text, sizeof(text), tr("Round %d. X starts the fight"), r->turn / 10 + 1);
            PortA11y_Say(text, 0);
        }
        break;
    case SIMDAY_ST_WINDOW: /* (without an item the game skips "Items": two rows then) */
        now = d->cur[SIMDAY_ST_WINDOW];
        if ((entered || now != cur) && now >= 0 && now < 3) {
            cur = now;
            if (sim_has_items()) {
                say_item(trc("sim", kSimWindow[now]), now, 3, follow());
            } else {
                say_item(trc("sim", kSimWindow[now]), now == 2 ? 1 : 0, 2, follow());
            }
        }
        break;
    case SIMDAY_ST_WINDOW_ITEMS:
        if (entered) {
            sim_items(line, sizeof(line));
            snprintf(text, sizeof(text), tr("Items: %s"), line);
            PortA11y_Say(text, follow());
        }
        break;
    case SIMDAY_ST_SCRIPT:
        if (d->event != event) {
            event = d->event;
            entered = 1;
        }
        if (d->event == SIMEV_CARDS) {
            sim_cards(d, entered);
        } else if (d->event == SIMEV_SHELLS) {
            sim_shells(d, entered);
        } else if (d->event == SIMEV_ROCKS) {
            sim_rocks(d, entered);
        }
        break;
    }
    /* every other line the message window shows, in any state: an event's story and its outcome, a training's
       "training..." and what it gave, a rest, the lines before and after a fight; each as it comes */
    if (d->state != SIMDAY_ST_BOARD && d->state != SIMDAY_ST_TRAIN && d->state != SIMDAY_ST_SELECT &&
        d->state != SIMDAY_ST_WINDOW && d->state != SIMDAY_ST_WINDOW_ITEMS && d->msgLine >= 0 && d->msgLine != said) {
        if (text_line(line, sizeof(line), d->msgText, d->msgLine) > 0) {
            sim_unbracket(line);
            PortA11y_Say(line, d->state == SIMDAY_ST_SCRIPT && (d->event == SIMEV_CARDS || d->event == SIMEV_SHELLS)
                                   ? 0
                                   : follow());
        }
        said = d->msgLine;
    }
    if (d->state != SIMDAY_ST_SCRIPT) {
        event = -1;
    }
    state = d->state;
    sim_changes(0);
}

/* include/menu/menu_r.h SimScore = menu_o.h UoScore, the score sheet of the result screens (SimResult, UbResult):
   its rows (the first is the health left, in percent), the bonuses earned, the time, the total and the rank. */
typedef struct {
    int value;               /* base rows: what was measured; bonus rows: its text line - 0x20 */
    int remain;
    int points;              /* / 100 */
} A11yScoreRow;
typedef struct {
    int total;               /* 0x000: / 100 */
    int count;
    int convert;             /* 0x008: what is turned into money */
    int unkC;
    A11yScoreRow line[4];    /* 0x010 */
    A11yScoreRow bonus[48];  /* 0x040 */
    int shown[3];            /* 0x280 */
    int lineCount;           /* 0x28C */
    int bonusCount;          /* 0x290 */
    int ticks;
    short hours, minutes, seconds; /* 0x298 */
    short unk29E[3];
    int rank;                /* 0x2A4: 0 none, 1..4 (4 the best) */
} A11yScore;
LAYOUT_ASSERT(offsetof(A11yScore, bonus) == 0x40 && offsetof(A11yScore, lineCount) == 0x28C &&
                  offsetof(A11yScore, hours) == 0x298 && offsetof(A11yScore, rank) == 0x2A4 && sizeof(A11yScore) == 0x2A8,
              "UbScore");
#define SCORE_PAGE 3

/* The sheet's first page: `head` (the screen's headline), the rows, the time, the bonuses' count, the total and the
   rank. In a survival run the fourth row is the opponents beaten. */
static void score_sheet(const char *head, A11yScore GAME_PTR s, int survival, int flags) {
    char out[A11Y_TEXT];
    size_t n = 0;
    int i;

    out[0] = '\0';
    if (head != NULL && head[0] != '\0') {
        n += (size_t)snprintf(out, sizeof(out), "%s. ", head);
    }
    for (i = 0; i < s->lineCount && i < 4 && n < sizeof(out); i++) {
        if (i == 3 && survival) {
            n += (size_t)snprintf(out + n, sizeof(out) - n, tr("Opponents beaten: %d, %d points. "), s->line[i].value,
                                  s->line[i].points * 100);
        } else if (i == 0) {
            n += (size_t)snprintf(out + n, sizeof(out) - n, tr("Health left: %d percent, %d points. "), s->line[i].value,
                                  s->line[i].points * 100);
        } else {
            n += (size_t)snprintf(out + n, sizeof(out) - n, tr("Row %d: %d, %d points. "), i + 1, s->line[i].value,
                                  s->line[i].points * 100);
        }
    }
    if (n < sizeof(out)) {
        n += (size_t)snprintf(out + n, sizeof(out) - n, tr("Time %d:%02d:%02d. "), s->hours, s->minutes, s->seconds);
    }
    if (s->bonusCount > 0 && n < sizeof(out)) {
        n += (size_t)snprintf(out + n, sizeof(out) - n, tr("%d bonuses: up and down read them. "), s->bonusCount);
    }
    if (n < sizeof(out)) {
        n += (size_t)snprintf(out + n, sizeof(out) - n, tr("Score %d"), s->total * 100);
    }
    if (s->rank > 0 && n < sizeof(out)) {
        snprintf(out + n, sizeof(out) - n, tr(". Rank %d of %d"), s->rank, 4);
    }
    say_long(out, flags);
}

static void score_bonuses(uint32_t GAME_PTR text, A11yScore GAME_PTR s, int page, int pages);

/* The pages of a result screen as they are turned: the sheet (page 0, and first whatever page the counting left
   open) or a page of bonuses. `*page` is the page last said, -1 when the pages were not on show. */
static void score_pages(int *page, int now, int pages, const char *head, A11yScore GAME_PTR s, int survival,
                        uint32_t GAME_PTR text) {
    int entered = *page < 0;

    if (!entered && now == *page) {
        return;
    }
    if (entered || now == 0) {
        score_sheet(head, s, survival, entered ? follow() : A11Y_INTERRUPT);
    } else {
        score_bonuses(text, s, now, pages);
    }
    *page = now;
}

/* A text line of a screen, or "" (for a headline). */
static const char *line_of(uint32_t GAME_PTR text, int n) {
    static char out[256];

    if (text_line(out, sizeof(out), text, n) <= 0) {
        out[0] = '\0';
    }
    return out;
}

/* A page of bonuses (page 1 on: three each), their names and points. */
static void score_bonuses(uint32_t GAME_PTR text, A11yScore GAME_PTR s, int page, int pages) {
    char out[A11Y_TEXT], name[256];
    size_t n;
    int i, b;

    n = (size_t)snprintf(out, sizeof(out), tr("Bonuses, page %d of %d. "), page, pages);
    for (i = 0; i < SCORE_PAGE && n < sizeof(out); i++) {
        b = (page - 1) * SCORE_PAGE + i;
        if (b >= s->bonusCount || b < 0 || b >= 48) {
            break;
        }
        if (text_line(name, sizeof(name), text, s->bonus[b].value + 0x20) == 0) {
            snprintf(name, sizeof(name), tr("Bonus %d"), s->bonus[b].value + 1);
        }
        n += (size_t)snprintf(out + n, sizeof(out) - n, tr("%s, %d points. "), name, s->bonus[b].points * 100);
    }
    say_long(out, A11Y_INTERRUPT);
}

/* include/menu/menu_r.h: SimResult (src/menu/menu_r_c.c), mode 23. */
typedef struct {
    char unkC0[0xC];
    uint32_t GAME_PTR text;     /* 0x00C: section 12 */
    uint32_t GAME_PTR subtitles;
    uint32_t GAME_PTR itemText; /* 0x014: section 14 */
    char unk18[0x4E4 - 0x18];
    int flags;                  /* 0x4E4: SIMRESULT_ */
    int pick[20];               /* 0x4E8: per state, the yes / no cursor (1 no) */
    int timer;
    int unk53C[2];
    int state;                  /* 0x544 */
    char unk548[0x564 - 0x548];
    int pageMax;                /* 0x564 */
    int page;                   /* 0x568 */
    int outcome;                /* 0x56C: 0 won, 1 lost, 2 aborted */
    int cleared;
    int gotItem;                /* 0x574 */
    char unk578[4];
    A11yScore score;            /* 0x57C */
    int counting;
    int step;                   /* 0x828 */
} A11ySimResult;
LAYOUT_ASSERT(offsetof(A11ySimResult, flags) == 0x4E4 && offsetof(A11ySimResult, state) == 0x544 &&
                  offsetof(A11ySimResult, page) == 0x568 && offsetof(A11ySimResult, score) == 0x57C &&
                  offsetof(A11ySimResult, step) == 0x828, "SimResult");
extern A11ySimResult GAME_PTR gSimResult;
extern const int gUbRewardItems[6]; /* src/menu/menu_p_d.c: the reward items */
#define SIMRES_ST_PAGES 2
#define SIMRES_ST_OVER 3
#define SIMRES_ST_CONTINUE 4
#define SIMRES_ST_TRAIN 5
#define SIMRES_ST_CLEAR 6
#define SIMRES_ST_MONEY 7
#define SIMRES_ST_ITEM 8

/* The money the score turned into (`before`: the money when the paying began), once it has been paid. */
static void score_paid(int before) {
    char text[256];
    int now = gSaveData != NULL ? gSaveData->money : 0;

    snprintf(text, sizeof(text), tr("%d zeni earned. Money: %d zeni. X to go on"), now - before, now);
    PortA11y_Say(text, A11Y_INTERRUPT);
}

/* The reward item's name, from the screen's own text. */
static void score_item(uint32_t GAME_PTR itemText, int reward) {
    char text[A11Y_TEXT], name[256];
    int item = reward >= 0 && reward < 6 ? gUbRewardItems[reward] : -1;

    if (item < 0 || text_line(name, sizeof(name), itemText, item) == 0) {
        snprintf(name, sizeof(name), tr("Item %d"), item + 1);
    }
    snprintf(text, sizeof(text), tr("Item received: %s"), name);
    PortA11y_Say(text, A11Y_INTERRUPT);
}

static void sim_result(void) {
    static int open, state, page, pick, step, before;
    A11ySimResult GAME_PTR s = gSimResult;
    int entered;

    if (s == NULL) {
        open = 0;
        return;
    }
    if (!open) {
        open = 1;
        state = page = pick = step = -1;
    }
    entered = s->state != state;
    switch (s->state) {
    case SIMRES_ST_PAGES:
        if (entered) {
            page = -1;
        }
        score_pages(&page, s->page, s->pageMax, line_of(s->text, s->outcome == 0 ? 0x141 : 0x142), &s->score, 0, s->text);
        break;
    case SIMRES_ST_OVER:
        if (entered) {
            PortA11y_Say(tr("Game over. X to go on"), A11Y_INTERRUPT);
        }
        break;
    case SIMRES_ST_CONTINUE:
        if (entered || s->pick[SIMRES_ST_CONTINUE] != pick) {
            pick = s->pick[SIMRES_ST_CONTINUE];
            if (entered) {
                PortA11y_Say(tr("Go on with the next round?"), A11Y_INTERRUPT);
            }
            say_item(tr(pick == 0 ? "Yes" : "No"), pick, 2, entered ? 0 : follow());
        }
        break;
    case SIMRES_ST_TRAIN:
        if (entered) {
            PortA11y_Say(tr("The run ends here. X to go on"), A11Y_INTERRUPT);
        }
        break;
    case SIMRES_ST_CLEAR:
        if (entered) {
            PortA11y_Say(tr("All rounds cleared. X to go on"), A11Y_INTERRUPT);
        }
        break;
    case SIMRES_ST_MONEY:
        if (entered) {
            before = gSaveData != NULL ? gSaveData->money : 0;
        }
        if (s->step == 4 && step != 4) {
            score_paid(before);
        }
        step = s->step;
        break;
    case SIMRES_ST_ITEM:
        if (entered) {
            score_item(s->itemText, 0);
        }
        break;
    }
    state = s->state;
}

/* ---- Disc Fusion's courses (the Battle Circuit: modes 28..30) and the result of its two modes (27 / 30) ---- */

/* include/menu/menu_n.h: UbzSel (src/menu/menu_n_b.c), mode 28: five courses of up to eight opponents; X opens a
   course's sheet (its opponents, the best time and score), X again starts it. */
typedef struct {
    char unk0[0x18];
    int foe[8];              /* 0x18: indices into the opponent table */
} A11yCourse;                /* NCourse */
LAYOUT_ASSERT(sizeof(A11yCourse) == 0x38, "NCourse");
typedef struct {
    int chara;               /* 0x00: N_NONE ends a course's list */
    char unk4[0x2C - 4];
} A11yCourseFoe;             /* NFoe */
LAYOUT_ASSERT(sizeof(A11yCourseFoe) == 0x2C, "NFoe");
typedef struct {
    char unk0[0xC];
    uint32_t GAME_PTR text;  /* 0x00C: section 10, the course names (line 0x143 + course) */
    char unk10[0x424 - 0x10];
    int flags;               /* 0x424: UBZSEL_ */
    int cursor[4];           /* 0x428: [0] the course */
    int timer;
    int unk43C[2];
    int step;                /* 0x444: 0 the courses, 1 a course's sheet */
    char unk448[0x468 - 0x448];
    A11yCourse GAME_PTR course; /* 0x468: section 8 */
    A11yCourseFoe GAME_PTR foe; /* 0x46C: section 9 */
} A11yUbzSel;
LAYOUT_ASSERT(offsetof(A11yUbzSel, flags) == 0x424 && offsetof(A11yUbzSel, step) == 0x444 &&
                  offsetof(A11yUbzSel, course) == 0x468 && offsetof(A11yUbzSel, foe) == 0x46C, "UbzSel");
extern A11yUbzSel GAME_PTR gUbzSel;
#define UBZSEL_CHOSEN 1
#define UBZSEL_LEAVING 2
#define UBZSEL_STARTED 4
#define UBZ_COURSES 5
#define UBZ_FOES 8
#define UBZ_NONE 999
#define UBZ_LINE_NAME 0x143
#define SAVE_COURSE 0x780    /* gSaveData: NCourseRec[5] {cleared, rank, time[3], -, score / 100} */

static void ubz_sel(void) {
    static int course, step;
    A11yUbzSel GAME_PTR u = gUbzSel;
    const unsigned char GAME_PTR rec;
    char text[A11Y_TEXT], name[128];
    size_t n;
    int cur, i, chara, foe, count;

    if (u == NULL || !(u->flags & UBZSEL_STARTED) || (u->flags & (UBZSEL_CHOSEN | UBZSEL_LEAVING))) {
        course = step = -1;
        return;
    }
    cur = u->cursor[0];
    if (cur < 0 || cur >= UBZ_COURSES || gSaveData == NULL) {
        return;
    }
    rec = (const unsigned char GAME_PTR)gSaveData + SAVE_COURSE + cur * 0xC;
    if (u->step == 0 && (step != 0 || cur != course)) {
        if (text_line(text, sizeof(text), u->text, UBZ_LINE_NAME + cur) == 0) {
            snprintf(text, sizeof(text), tr("Course %d"), cur + 1);
        }
        n = strlen(text);
        if (rec[0] && n < sizeof(text)) {
            n += (size_t)snprintf(text + n, sizeof(text) - n, "%s", trc("ranking", ", cleared"));
        }
        add_position(text, sizeof(text), cur, UBZ_COURSES);
        n = strlen(text);
        if (*(const int GAME_PTR)(rec + 8) > 0 && n < sizeof(text)) {
            snprintf(text + n, sizeof(text) - n, tr(". Best time %d:%02d:%02d, score %d"), rec[2], rec[3], rec[4],
                     *(const int GAME_PTR)(rec + 8) * 100);
        }
        PortA11y_Say(text, follow());
    } else if (u->step == 1 && step != 1 && u->course != NULL && u->foe != NULL) {
        n = (size_t)snprintf(text, sizeof(text), "%s", tr("Opponents: "));
        for (count = 0, i = 0; i < UBZ_FOES && n < sizeof(text); i++) {
            foe = u->course[cur].foe[i];
            if (foe < 0 || foe > 0x400 || (chara = u->foe[foe].chara) == UBZ_NONE || chara < 0) {
                break;
            }
            cached_name(name, sizeof(name), chara);
            n += (size_t)snprintf(text + n, sizeof(text) - n, "%s%s", count++ > 0 ? ", " : "", name);
        }
        if (n < sizeof(text)) {
            snprintf(text + n, sizeof(text) - n, "%s", tr(". X to start, triangle to go back"));
        }
        say_long(text, A11Y_INTERRUPT);
    }
    course = cur;
    step = u->step;
}

/* include/menu/menu_o.h: UbResult (src/menu/menu_n_d.c), the result screen of modes 27 and 30. */
typedef struct {
    char unk0[0xC];
    uint32_t GAME_PTR text;     /* 0x00C: section 12 */
    uint32_t GAME_PTR subtitles;
    uint32_t GAME_PTR itemText; /* 0x014: section 14 */
    char unk18[0x450 - 0x18];
    int flags;                  /* 0x450: UBRES_ */
    char unk454[0x490 - 0x454];
    int step;                   /* 0x490: UBRES_STEP_ */
    char unk494[0x4B0 - 0x494];
    int pageCount;              /* 0x4B0 */
    int page;                   /* 0x4B4 */
    int lose;                   /* 0x4B8: 0 won */
    int newRecord;
    int gotItem;                /* 0x4C0 */
    char unk4C4[4];
    int kind;                   /* 0x4C8: 0 the ladder, 1 the courses */
    int course;
    A11yScore score;            /* 0x4D0 */
    int counting;
    int count;                  /* 0x77C: while the points are paid, 4 = done */
} A11yUbResult;
LAYOUT_ASSERT(offsetof(A11yUbResult, flags) == 0x450 && offsetof(A11yUbResult, step) == 0x490 &&
                  offsetof(A11yUbResult, pageCount) == 0x4B0 && offsetof(A11yUbResult, kind) == 0x4C8 &&
                  offsetof(A11yUbResult, score) == 0x4D0 && offsetof(A11yUbResult, count) == 0x77C, "UbResult");
extern A11yUbResult GAME_PTR gUbResult;
#define UBRES_STEP_SHEET 2
#define UBRES_STEP_PAY 3
#define UBRES_STEP_ITEM 4
#define PROG_DISC_FLAGS (0x684 / 4) /* gProgress, in ints: UB_DISC_ */

static void ub_result(void) {
    static int open, step, page, count, before;
    A11yUbResult GAME_PTR u = gUbResult;
    int headline;

    if (u == NULL) {
        open = 0;
        return;
    }
    if (!open) {
        open = 1;
        step = page = count = -1;
    }
    switch (u->step) {
    case UBRES_STEP_SHEET:
        if (step != UBRES_STEP_SHEET) {
            page = -1;
        }
        headline = u->lose != 0 ? 0x142
                   : u->kind == 0 && gProgress != NULL && (((int GAME_PTR)gProgress)[PROG_DISC_FLAGS] & 8) ? 0x140
                                                                                                         : 0x141;
        score_pages(&page, u->page, u->pageCount, line_of(u->text, headline), &u->score, 0, u->text);
        break;
    case UBRES_STEP_PAY:
        if (step != UBRES_STEP_PAY) {
            before = gSaveData != NULL ? gSaveData->money : 0;
        }
        if (u->count == 4 && count != 4) {
            score_paid(before);
        }
        count = u->count;
        break;
    case UBRES_STEP_ITEM:
        if (step != UBRES_STEP_ITEM) {
            score_item(u->itemText, u->kind == 0 ? 4 : 5);
        }
        break;
    }
    step = u->step;
}

/* ---- the results of Mission 100 (mode 16) and Survival (mode 19) ---- */

/* include/menu/menu_p.h: MisResult (src/menu/menu_p_b.c). */
typedef struct {
    char unk0[0xC];
    uint32_t GAME_PTR text;     /* 0x00C: section 12 (the mission names at 0xD8 + mission, the rewards at 0xF + reward) */
    uint32_t GAME_PTR subtitles;
    uint32_t GAME_PTR itemText; /* 0x014: section 14 */
    char unk18[0x4DC - 0x18];
    int flags;                  /* 0x4DC */
    char unk4E0[0x524 - 0x4E0];
    int state;                  /* 0x524: MISRES_ST_ */
    char unk528[0x544 - 0x528];
    int pages;                  /* 0x544 */
    int page;                   /* 0x548 */
    int outcome;                /* 0x54C: 0 won, 1 lost, 2 aborted */
    int complete;               /* 0x550: the 100th mission was cleared just now */
    int newRecord;              /* 0x554 */
    int cleared;                /* 0x558: missions cleared so far */
    int reward;                 /* 0x55C: 0 none, 1 the new mode, 2 / 3 an item */
    int rewardItem;             /* 0x560 */
    char unk564[4];
    int mission;                /* 0x568 */
    A11yScore score;            /* 0x56C */
    int counting;
    int step;                   /* 0x818 */
} A11yMisResult;
LAYOUT_ASSERT(offsetof(A11yMisResult, flags) == 0x4DC && offsetof(A11yMisResult, state) == 0x524 &&
                  offsetof(A11yMisResult, pages) == 0x544 && offsetof(A11yMisResult, mission) == 0x568 &&
                  offsetof(A11yMisResult, score) == 0x56C && offsetof(A11yMisResult, step) == 0x818, "MisResult");
extern A11yMisResult GAME_PTR gMisResult;
#define MISRES_ST_PAGES 2
#define MISRES_ST_MONEY 3
#define MISRES_ST_COMPLETE 4
#define MISRES_ST_REWARD 5

/* The outcome of a fight of these modes: won, lost or given up, with the new record. */
static size_t outcome_text(char *out, size_t cap, size_t n, int outcome, int record) {
    if (n < cap) {
        n += (size_t)snprintf(out + n, cap - n, "%s", outcome == 0 ? tr("Won") : outcome == 1 ? tr("Lost") : tr("Given up"));
    }
    if (record && n < cap) {
        n += (size_t)snprintf(out + n, cap - n, "%s", tr(", new record"));
    }
    return n;
}

static void mis_result(void) {
    static int open, state, page, step, before;
    A11yMisResult GAME_PTR m = gMisResult;
    char head[A11Y_TEXT], line[256];
    size_t n;
    int entered;

    if (m == NULL) {
        open = 0;
        return;
    }
    if (!open) {
        open = 1;
        state = step = page = -1;
    }
    entered = m->state != state;
    switch (m->state) {
    case MISRES_ST_PAGES:
        if (entered) {
            page = -1;
        }
        n = (size_t)snprintf(head, sizeof(head), tr("Mission %d"), m->mission + 1);
        if (text_line(line, sizeof(line), m->text, MISSEL_NAME_LINE + m->mission) > 0 && n < sizeof(head)) {
            n += (size_t)snprintf(head + n, sizeof(head) - n, ", %s", line);
        }
        if (n < sizeof(head)) {
            n += (size_t)snprintf(head + n, sizeof(head) - n, "%s", ". ");
        }
        n = outcome_text(head, sizeof(head), n, m->outcome, m->outcome == 0 && m->newRecord);
        if (m->outcome == 0 && m->cleared > 0 && n < sizeof(head)) {
            snprintf(head + n, sizeof(head) - n, tr(". %d of %d missions cleared"), m->cleared, MISSION_COUNT);
        }
        score_pages(&page, m->page, m->pages, head, &m->score, 0, m->text);
        break;
    case MISRES_ST_MONEY:
        if (entered) {
            before = gSaveData != NULL ? gSaveData->money : 0;
        }
        if (m->step == 4 && step != 4) {
            score_paid(before);
        }
        step = m->step;
        break;
    case MISRES_ST_COMPLETE:
        if (entered) {
            PortA11y_Say(tr("All the missions cleared. X to go on"), A11Y_INTERRUPT);
        }
        break;
    case MISRES_ST_REWARD:
        if (entered) {
            n = (size_t)snprintf(head, sizeof(head), "%s", line_of(m->text, 0xF + m->reward));
            if (m->reward == 1) {
                snprintf(head + n, sizeof(head) - n, "%s%s", n > 0 ? ". " : "", line_of(m->text, 0x13));
            } else if (text_line(line, sizeof(line), m->itemText, m->rewardItem) > 0) {
                snprintf(head + n, sizeof(head) - n, "%s%s", n > 0 ? ". " : "", line);
            }
            if (head[0] != '\0') {
                say_long(head, A11Y_INTERRUPT);
            }
        }
        break;
    }
    state = m->state;
}

/* include/menu/menu_s.h: SurvResult (src/menu/menu_s_c.c). Its sheet's fourth row is the opponents beaten. */
typedef struct {
    char unk0[0xC];
    uint32_t GAME_PTR text;     /* 0x00C: section 12 */
    uint32_t GAME_PTR subtitles;
    uint32_t GAME_PTR itemText; /* 0x014: section 14 */
    char unk18[0x4CC - 0x18];
    int flags;                  /* 0x4CC */
    char unk4D0[0x50C - 0x4D0];
    int state;                  /* 0x50C: SURVRES_ST_ */
    char unk510[0x52C - 0x510];
    int pages;                  /* 0x52C */
    int page;                   /* 0x530 */
    int outcome;                /* 0x534 */
    int newRecord;              /* 0x538 */
    int gotItem;                /* 0x53C */
    char unk540[4];
    A11yScore score;            /* 0x544 */
    int counting;
    int step;                   /* 0x7F0 */
} A11ySurvResult;
LAYOUT_ASSERT(offsetof(A11ySurvResult, flags) == 0x4CC && offsetof(A11ySurvResult, state) == 0x50C &&
                  offsetof(A11ySurvResult, pages) == 0x52C && offsetof(A11ySurvResult, score) == 0x544 &&
                  offsetof(A11ySurvResult, step) == 0x7F0, "SurvResult");
extern A11ySurvResult GAME_PTR gSurvResult;
#define SURVRES_ST_PAGES 2
#define SURVRES_ST_MONEY 3
#define SURVRES_ST_ITEM 4

static void surv_result(void) {
    static int open, state, page, step, before;
    A11ySurvResult GAME_PTR m = gSurvResult;
    char head[A11Y_TEXT];
    size_t n;
    int entered;

    if (m == NULL) {
        open = 0;
        return;
    }
    if (!open) {
        open = 1;
        state = step = page = -1;
    }
    entered = m->state != state;
    switch (m->state) {
    case SURVRES_ST_PAGES:
        if (entered) {
            page = -1;
        }
        n = (size_t)snprintf(head, sizeof(head), "%s", line_of(m->text, m->outcome == 0 ? 0x141 : 0x142));
        if (n == 0) {
            n = outcome_text(head, sizeof(head), 0, m->outcome, 0);
        }
        if (m->newRecord && n < sizeof(head)) {
            snprintf(head + n, sizeof(head) - n, "%s", tr(", new record"));
        }
        score_pages(&page, m->page, m->pages, head, &m->score, 1, m->text);
        break;
    case SURVRES_ST_MONEY:
        if (entered) {
            before = gSaveData != NULL ? gSaveData->money : 0;
        }
        if (m->step == 4 && step != 4) {
            score_paid(before);
        }
        step = m->step;
        break;
    case SURVRES_ST_ITEM:
        if (entered) {
            score_item(m->itemText, 3);
        }
        break;
    }
    state = m->state;
}

/* Screens with no reader of their own, by mode (docs/systems/menu_overlay.md): the main menu's name for the first
   screen of a mode (item), or a short description. "Not read yet" where a choice is made that is not read. */
#define MODE_TEAM_PICK 15 /* a team (UbTeamSel, ub_team_select) or one fighter (SoloSel, solo_select) */
#define TEAM_SIZE (0x644 / 4) /* gProgress, in ints: fighters to choose there (menu_o.h) */
static const struct {
    int mode, item;
    const char *text;
} kModeNames[] = {
    {6, 0, "choose a saga"},
    {7, -1, "Episode list"},
    {8, -1, "Episode result"},
    {9, -1, "Saga ending"},
    {10, -1, "Save"},
    {13, 1, NULL},
    {14, -1, "Choose a mission"},
    {16, -1, "Mission result"},
    {17, -1, "Survival"},
    {19, -1, "Survival result"},
    {20, -1, "Sim Dragon"},
    {22, -1, "Sim Dragon, the day"},
    {23, -1, "Day result"},
    {24, -1, "Disc Fusion"},
    {26, -1, "Ranking"},
    {27, -1, "Result"},
    {28, -1, "Choose a course"},
    {30, -1, "Result"},
    {33, 2, NULL},
    {35, -1, "Tournament bracket"},
    {40, -1, "Team select"},
    {44, 6, NULL},
    {48, 5, NULL},
    {53, 7, NULL},
    {60, 8, NULL},
    {62, 9, NULL},
    {70, 10, NULL},
};
#define MODE_DUEL_MENU 38
#define MODE_DUEL_CHARSEL 39
#define MODE_PORT_SCREEN 80 /* the port's own screens (include/menu/port_screen.h) */
#define MODE_TRAIN_CHARSEL 45
#define MODE_OPTION 62

/* 1: the game set this mode as it left for a fight, whose result it shows after (the episode's, the mission's...):
   said when the fight is over, not before. */
static int after_fight(int mode) {
    return mode == 8 || mode == 16 || mode == 19 || mode == 23 || mode == 27 || mode == 30;
}

/* The description of a mode into out; 0 when it has none. */
static int mode_text(char *out, int cap, int mode) {
    size_t i;
    int n;

    for (i = 0; i < sizeof(kModeNames) / sizeof(kModeNames[0]); i++) {
        if (kModeNames[i].mode != mode) {
            continue;
        }
        n = snprintf(out, cap, "%s", kModeNames[i].item >= 0 ? tr(kMainMenuItems[kModeNames[i].item]) : "");
        if (kModeNames[i].text != NULL) {
            snprintf(out + n, cap - n, "%s%s", n > 0 ? ", " : "", tr(kModeNames[i].text));
        }
        return 1;
    }
    return 0;
}

/* Notes (in the log) where the game goes; the description of a screen with no reader of its own; the voices' volume
   when a fight starts or ends. */
static void screen_change(void) {
    static int mode = -1, fight = -1;
    char text[256];
    int m = gProgress != NULL ? gProgress->mode : -1, f = in_battle();

    if (f != fight) {
        if (fight != -1) {
            PortA11y_Note(f ? "fight" : "fight over");
            Port_AudioRefresh();
            if (!f && mode_text(text, sizeof(text), m)) {
                heading(text);
            }
        }
        fight = f;
    }
    if (m != mode) {
        snprintf(text, sizeof(text), "mode %d", m);
        PortA11y_Note(text);
        mode = m;
        if (!f && !after_fight(m) && mode_text(text, sizeof(text), m)) {
            heading(text);
        }
    }
}

/* 1: one of the readers above has this screen (what it draws is not read again from the text). */
static int own_screen(void) {
    A11yBtlMenu GAME_PTR btl = btl_menu_shown();
    int m;

    if (gDialog != NULL && (gDialog->flags & DIALOG_FLAG_OPEN)) {
        return 1;
    }
    if (btl != NULL) {
        return !btl_menu_page(btl);
    }
    if (in_battle() || gProgress == NULL) {
        return 0;
    }
    if (gSoloSel != NULL || gEntrySel != NULL || gUbMenu != NULL || gMisSel != NULL || gTourMenu != NULL ||
        gDiscFusion != NULL || gTrain != NULL || gSurvSel != NULL || gSimTop != NULL ||
        gBracket != NULL || gTeamSel != NULL || gReplayMenu != NULL ||
        gCharRef != NULL || gShop != NULL || gUbTeamSel != NULL || gPortEvoTop != NULL || gEvoZ != NULL || gPortShen != NULL || gPortDcMenu != NULL || gPortDcList != NULL || gPortDcPass != NULL || ub_rank_list() != NULL ||
        gSimDay != NULL || gSimResult != NULL || gUbzSel != NULL || gUbResult != NULL ||
        gMisResult != NULL || gSurvResult != NULL || gHistResult != NULL) {
        return 1;
    }
    m = gProgress->mode;
    /* the episode list is read by episode_list; once an episode is opened (its description, which the narrator reads
       out: the story's prologue) what it draws is read as text */
    if (m == MODE_EPISODES && gModeMenu != NULL && (gModeMenu->focus != 0 || gModeMenu->step != 0)) {
        return 0;
    }
    return m == MODE_TITLE || m == MODE_MAIN_MENU || m == MODE_DUEL_MENU || m == MODE_DUEL_CHARSEL ||
           m == MODE_TRAIN_CHARSEL || m == MODE_OPTION || m == MODE_HIST_SEL || m == MODE_EPISODES || m == MODE_PORT_SCREEN;
}

/* The game's strings drawn lately (PortA11y_FontText), by their hash. */
typedef struct {
    uint64_t hash;
    uint32_t str;      /* the game's address */
    int len;           /* UTF-16 units drawn */
    int oneLine;       /* drawn to the first line break */
    int first, last;   /* blanks it was first and last drawn in */
    int order;         /* when it was first drawn, among the others */
    int done;          /* said, or left to another reader */
} A11yShown;
static A11yShown sShown[TEXT_SLOTS];
static int sShownOrder;

/* A letter of some script: a string without one (a counter, a line of dashes) is not said. */
static int is_letter(uint32_t c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || (c >= 0xC0 && c < 0x2000 && c != 0xD7 && c != 0xF7) ||
           (c >= 0x3040 && c < 0xA000) || (c >= 0xAC00 && c < 0xD7A4);
}

/* FNV-1a over the first `len` units of a string; *len is set to how many are drawn (to the terminator, or to the
   first line break when the style draws one line) and *letters to whether there is a letter. */
static uint64_t string_hash(const uint16_t *s, int oneLine, int *len, int *letters) {
    uint64_t h = 0xCBF29CE484222325ULL;
    int n;

    *letters = 0;
    for (n = 0; n < 1024 && s[n] != 0 && !(oneLine && (s[n] == '\n' || s[n] == '\r')); n++) {
        h = (h ^ s[n]) * 0x100000001B3ULL;
        *letters |= is_letter(s[n]);
    }
    *len = n;
    return h;
}

/* src/battle/col_c.c, Font_NewCmd: the game queued a string to draw (kind 0: UTF-16 at `arg`; flags bit 0: one
   line). Only noted here; said at the blank (shown_text). */
void PortA11y_FontText(int kind, int arg, int flags) {
    A11yShown *e, *old = NULL;
    uint64_t h;
    int i, len, letters;

    if (!sOn || gPortResim || kind != 0 || arg == 0) {
        return;
    }
    h = string_hash((const uint16_t *)(uintptr_t)(uint32_t)arg, flags & 1, &len, &letters);
    if (!letters) {
        return;
    }
    for (i = 0; i < TEXT_SLOTS; i++) {
        e = &sShown[i];
        if (e->hash == h && e->last >= sBlank - TEXT_FORGET) {
            e->str = (uint32_t)arg;
            e->last = sBlank;
            return;
        }
        if (old == NULL || e->last < old->last) {
            old = e;
        }
    }
    old->hash = h;
    old->str = (uint32_t)arg;
    old->len = len;
    old->oneLine = flags & 1;
    old->first = old->last = sBlank;
    old->order = sShownOrder++;
    old->done = 0;
}

/* The strings that showed up on a screen no reader has, in the order they were first drawn, once they have
   stayed TEXT_STABLE blanks: together as one message. Not the message window's line (msg_window) nor a line a
   voice says. In a fight with no menu over it (the HUD's technique names), only noted in the log: the gauges
   are said on request instead (fight_gauges). */
static void shown_text(void) {
    A11yMsgWin GAME_PTR w = gMsgWin;
    uint32_t skip = w != NULL ? (uint32_t)(uintptr_t)w->str : 0;
    uint16_t buf[1025];
    char text[A11Y_TEXT], line[A11Y_TEXT], note[A11Y_TEXT + 32];
    int idx[TEXT_SLOTS], n = 0, own = own_screen() || skill_page_shown(), quiet = !own && btl_menu_shown() == NULL && fighting(), i, j, k,
        len, letters, spoken = 0;
    A11yShown *e;
    const uint16_t *s;
    size_t used;

    for (i = 0; i < TEXT_SLOTS; i++) {
        e = &sShown[i];
        if (e->hash == 0 || e->done || e->last < sBlank - 2) { /* (a frame can last two blanks) */
            continue;
        }
        if (own || e->str == skip) {
            e->done = 1;
            continue;
        }
        if (sBlank - e->first < TEXT_STABLE) {
            continue;
        }
        e->done = 1;
        if (subtitle(e->first)) {
            if (!subtitle_read(in_battle())) {
                PortA11y_Note("text: a voice says it");
                continue;
            }
            spoken = 1; /* (a subtitle is said even in a fight: a story scene's lines) */
        }
        for (j = n++; j > 0 && sShown[idx[j - 1]].order > e->order; j--) {
            idx[j] = idx[j - 1];
        }
        idx[j] = i;
    }
    text[0] = '\0';
    used = 0;
    for (k = 0; k < n; k++) {
        e = &sShown[idx[k]];
        s = (const uint16_t *)(uintptr_t)e->str;
        if (string_hash(s, e->oneLine, &len, &letters) != e->hash) {
            continue; /* (the string changed since it was drawn) */
        }
        for (i = j = 0; i < e->len && j < 1024; i++) {
            if (s[i] < 0xE000 || s[i] >= 0xF900) { /* (not the private use area: the font's own marks) */
                buf[j++] = s[i];
            }
        }
        buf[j] = 0;
        if (PortA11y_Utf8(line, sizeof(line), buf) > 0 && used + strlen(line) + 3 < sizeof(text)) {
            used += snprintf(text + used, sizeof(text) - used, "%s%s", used > 0 && strchr(".!?:", text[used - 1]) == NULL ? ". " : used > 0 ? " " : "", line);
        }
    }
    if (text[0] != '\0' && quiet && !spoken) {
        snprintf(note, sizeof(note), "in a fight, not said: %s", text);
        PortA11y_Note(note);
    } else if (text[0] != '\0') {
        PortA11y_Say(text, follow());
    }
}

/* ---- the fight's gauges, on request ---- */

/* src/battle/btl_capi_b.c: the active member's gauges by object id, which is the side (docs/systems/fighter.md);
   0 while there is no such fighter (they only read, and check gBtlChars, NULL outside a battle). */
extern int BtlCharApi_GetHp(int objId), BtlCharApi_GetHpMax(int objId), BtlCharApi_GetKi(int objId),
    BtlCharApi_GetBlast(int objId), BtlCharApi_GetBlastMax(int objId);
extern int BtlSide_IsPoweredUp(int side), BtlSide_CountAlive(int side);
extern int PortA11y_GaugesAsked(int fight); /* gs/a11y.c */

#define GAUGE_HP_BAR 10000  /* docs/systems/hud.md: health per bar */
#define GAUGE_KI_BAR 20000  /* ki per bar, five bars */
#define GAUGE_KI_BARS 5
#define GAUGE_BLAST 100000  /* blast per stock */

/* `value` in units of `per`, with a decimal when it has one ("3,4"); at least 0,1 while above 0. */
static void gauge_units(char *out, int cap, int value, int per) {
    int tenths = value <= 0 ? 0 : (int)((int64_t)value * 10 / per);

    if (value > 0 && tenths == 0) {
        tenths = 1;
    }
    if (tenths % 10 == 0) {
        snprintf(out, cap, "%d", tenths / 10);
    } else {
        snprintf(out, cap, tr("%d.%d"), tenths / 10, tenths % 10); /* (the decimal mark is the language's) */
    }
}

/* The gauges of the player asked for (F3 / F4, or the touchpad click in a fight: gs/a11y.c), as the HUD shows them:
   health and ki in bars, the blast stock, the powered-up mode and how many of a team are still up. */
static void fight_gauges(void) {
    static int shown;
    int fight = fighting(), ask = PortA11y_GaugesAsked(fight && btl_menu_shown() == NULL), side = ask - 1, alive;
    char hp[16], hpMax[16], ki[16], text[256];
    size_t n;

    if (fight != shown) {
        shown = fight;
        PortA11y_Note(fight ? "gauges on screen" : "gauges gone");
    }
    if (ask == 0) {
        return;
    }
    if (!fight) {
        if (sim_day_on()) {
            sim_status(A11Y_INTERRUPT); /* (the Sim Dragon board: its own gauges) */
            return;
        }
        PortA11y_Note("gauges asked for outside a fight");
        return;
    }
    gauge_units(hp, sizeof(hp), BtlCharApi_GetHp(side), GAUGE_HP_BAR);
    gauge_units(hpMax, sizeof(hpMax), BtlCharApi_GetHpMax(side), GAUGE_HP_BAR);
    gauge_units(ki, sizeof(ki), BtlCharApi_GetKi(side), GAUGE_KI_BAR);
    n = (size_t)snprintf(text, sizeof(text),
                         tr("Player %d: health %s of %s bars, ki %s of %d, blast %d of %d"),
                         side + 1, hp, hpMax, ki, GAUGE_KI_BARS, BtlCharApi_GetBlast(side) / GAUGE_BLAST,
                         BtlCharApi_GetBlastMax(side) / GAUGE_BLAST);
    if (BtlSide_IsPoweredUp(side) && n < sizeof(text)) {
        n += (size_t)snprintf(text + n, sizeof(text) - n, tr(", max power"));
    }
    if ((alive = BtlSide_CountAlive(side)) > 1 && n < sizeof(text)) {
        snprintf(text + n, sizeof(text) - n, tr(", %d fighters still up"), alive);
    }
    PortA11y_Say(text, A11Y_INTERRUPT);
}

/* ---- the fight's cues: a transformation or the Ultimate Blast within reach ---- */

/* src/battle: the checks the game makes when the buttons are pressed (btl_act_j.c: BtlAct_CheckTransformInput and
   BtlAct_CanUseTechnique), and what they need. All of them only read; the fighter goes through here by address. */
extern void GAME_PTR BtlChar_FindBySide(int side);
extern int BtlChar_GetFrame(void), BtlCharApi_GetChara(int objId), BtlCharApi_GetActiveMember(int objId);
extern int BtlAct_CanTransform(void GAME_PTR chr, unsigned index, int needBlast, int needAllowed);
extern int BtlChar_TestFlag(void GAME_PTR chr, unsigned n), BtlChar_TestMemberUnk70(void GAME_PTR chr);
extern int BtlMember_HasKi(void GAME_PTR chr, int amount), BtlSuper_GetKiCost(void GAME_PTR chr, int slot);
extern void PortA11y_Cue(int side, int kind); /* gs/a11y.c */

#define CUE_TRANSFORM 0
#define CUE_ULTIMATE 1
#define CUE_STEADY 15          /* blanks a change must hold before it counts: a quarter of a second */
#define CHR_POWERED_UP 6       /* fighter flag: the powered-up mode, which the Ultimate Blast needs */
#define CHR_ANY_FORM 0x10F     /* fighter flag: transforms even where the side's rule refuses it */
#define CHR_FOE_TECHNIQUE 0xAF /* fighter flag: the rival is firing a technique (btl_char_flag_opp.c), no transforming */
#define TECH_ULTIMATE 4        /* include/battle/btl_tech_b.h: BTL_SLOT_ULTIMATE */
#define TRANSFORMS 4

/* How many of its transformations side's fighter could take, or whether it could fire its Ultimate Blast (1 or 0),
   by the game's own checks; left out is what comes and goes from one moment to the next: whether the fighter is
   free to act, the lock-on the Ultimate Blast also needs, and (in fight_cues) the rival's technique under way. */
static int cue_ready(void GAME_PTR chr, int kind) {
    unsigned i;
    int n = 0;

    if (kind == CUE_ULTIMATE) {
        return BtlChar_TestFlag(chr, CHR_POWERED_UP) && !BtlChar_TestMemberUnk70(chr) &&
               BtlMember_HasKi(chr, BtlSuper_GetKiCost(chr, TECH_ULTIMATE));
    }
    for (i = 0; i < TRANSFORMS; i++) {
        n += BtlAct_CanTransform(chr, i, 1, !BtlChar_TestFlag(chr, CHR_ANY_FORM)) != 0;
    }
    return n;
}

/* The cues, a sound on the player's side (gs/a11y.c): one sounds when what it tells has grown (one transformation
   more within reach, the Ultimate Blast within reach) and held a quarter of a second; a change back must hold as
   long too. It all starts again when the fighter changes (another member, a transformation, the next fight).
   Nothing while the gauges are hidden or a menu is over the fight. */
static void fight_cues(void) {
    static int said[2][2], run[2][2], who[2], frame;
    void GAME_PTR chr;
    char note[80];
    int side, kind, now, was;

    if (!fighting() || btl_menu_shown() != NULL || BtlChar_FindBySide(0) == NULL) {
        return;
    }
    if ((now = BtlChar_GetFrame()) < frame) {
        memset(who, 0, sizeof(who));
    }
    frame = now;
    for (side = 0; side < 2; side++) {
        if ((chr = BtlChar_FindBySide(side)) == NULL) {
            continue;
        }
        now = (BtlCharApi_GetActiveMember(side) << 16) | (BtlCharApi_GetChara(side) + 1);
        if (now != who[side]) {
            who[side] = now;
            memset(said[side], 0, sizeof(said[side]));
            memset(run[side], 0, sizeof(run[side]));
        }
        for (kind = CUE_TRANSFORM; kind <= CUE_ULTIMATE; kind++) {
            if (kind == CUE_TRANSFORM && BtlChar_TestFlag(chr, CHR_FOE_TECHNIQUE)) {
                run[side][kind] = 0; /* the count holds until the rival's technique is over */
                continue;
            }
            if ((now = cue_ready(chr, kind)) == (was = said[side][kind])) {
                run[side][kind] = 0;
            } else if (++run[side][kind] >= CUE_STEADY) {
                said[side][kind] = now;
                run[side][kind] = 0;
                if (now > was) {
                    snprintf(note, sizeof(note), kind == CUE_TRANSFORM ? "cue: player %d can take %d transformations"
                                                                       : "cue: player %d can fire the Ultimate Blast",
                             side + 1, now);
                    PortA11y_Note(note);
                    PortA11y_Cue(side, kind);
                }
            }
        }
    }
}

/* ---- the fight's health alerts ---- */

static int sAlerts = 3; /* bt3_settings.txt a11y_alerts: bit 0 player 1's health, bit 1 player 2's, bit 2 player
                           1's ki, bit 3 player 2's ki */
static int sAlertStep;  /* bt3_settings.txt a11y_alerts_step: 0 the three levels below; 5 to 50, every step of that
                           many percent of the whole, down and up */

#define ALERT_LEVELS 3
#define ALERT_RECOVER 5 /* percent above a level that it takes to be told again, after the health has gone up */
#define ALERT_KI 2      /* the bit of a11y_alerts for player 1's ki (<< 1 for player 2's) */
#define ALERT_STEADY 20 /* blanks a step or a ki bar must hold before it is said: a gauge that moves on is said once,
                           where it stops (a big technique that takes three bars: once) */
static const int kAlertPercent[ALERT_LEVELS] = {50, 25, 10};

/* Ki said by itself each time it goes past a whole bar, up or down, for the sides a11y_alerts asks for. */
static void ki_alert(int side, int fresh) {
    static int said[2], run[2];
    char text[96];
    int ki = BtlCharApi_GetKi(side) / GAUGE_KI_BAR;

    if (fresh || ki == said[side]) {
        said[side] = ki;
        run[side] = 0;
        return;
    }
    if (++run[side] < ALERT_STEADY) {
        return;
    }
    said[side] = ki;
    run[side] = 0;
    if (sAlerts & (1 << (ALERT_KI + side))) {
        snprintf(text, sizeof(text), tr("Player %d: ki %d of %d"), side + 1, ki, GAUGE_KI_BARS);
        PortA11y_Say(text, 0);
    }
}

/* Health said by itself when it falls to half, a quarter and a tenth of the bar's full (as the HUD counts it), once
   for each level; if it goes up again past a level (a recovery, a senzu bean) it is told again on the next fall. The
   last level cuts what is being said, the others wait for it. With a11y_alerts_step, instead, at every step of that
   many percent, down or up, once it has held ALERT_STEADY blanks. A fighter that comes in (the next of a team, a new
   fight) starts from where its health is, silently. Nothing while the gauges are hidden or a menu is over the
   fight; the knock-out itself is the game's own voice's to tell. */
static void fight_alerts(void) {
    static int level[2], who[2], run[2];
    char text[96], note[96];
    int side, now, hp, hpMax, percent, l;

    if (sAlerts == 0 || !fighting() || btl_menu_shown() != NULL) {
        return;
    }
    for (side = 0; side < 2; side++) {
        if (BtlChar_FindBySide(side) == NULL || (hpMax = BtlCharApi_GetHpMax(side)) <= 0) {
            continue;
        }
        hp = BtlCharApi_GetHp(side);
        percent = (int)((int64_t)hp * 100 / hpMax);
        l = 0;
        if (sAlertStep > 0) {
            l = percent > 0 ? (percent + sAlertStep - 1) / sAlertStep : 0; /* (100: the top step) */
        } else {
            while (l < ALERT_LEVELS && percent <= kAlertPercent[l]) {
                l++;
            }
        }
        now = (BtlCharApi_GetActiveMember(side) << 16) | (BtlCharApi_GetChara(side) + 1);
        if (now != who[side]) {
            who[side] = now;
            level[side] = l; /* (a new fighter: from where its health is) */
            run[side] = 0;
            ki_alert(side, 1);
            continue;
        }
        ki_alert(side, 0);
        if (sAlertStep > 0) {
            if (l == level[side]) {
                run[side] = 0;
            } else if (++run[side] >= ALERT_STEADY) {
                level[side] = l;
                run[side] = 0;
                if (hp > 0 && (sAlerts & (1 << side))) {
                    snprintf(text, sizeof(text), tr("Player %d: health at %d percent"), side + 1, percent);
                    PortA11y_Say(text, 0);
                }
            }
            continue;
        }
        while (level[side] > 0 && percent > kAlertPercent[level[side] - 1] + ALERT_RECOVER) {
            level[side]--;
        }
        if (l > level[side]) {
            level[side] = l;
            if (hp <= 0 || !(sAlerts & (1 << side))) {
                continue;
            }
            snprintf(text, sizeof(text), tr("Player %d: health at %d percent"), side + 1, kAlertPercent[l - 1]);
            snprintf(note, sizeof(note), "alert: player %d health %d percent (level %d)", side + 1, percent, l);
            PortA11y_Note(note);
            PortA11y_Say(text, l == ALERT_LEVELS ? A11Y_INTERRUPT : 0);
        }
    }
}

/* ---- the rival: where it is, on request and as a tone ---- */

extern int PortA11y_FoeAsked(void);   /* gs/a11y.c */
extern int PortA11y_RadarPressed(void);
extern void PortA11y_Ping(float pan, float closeness, float freq, int behind);

/* include/battle/btl_cam.h: BtlCam, only the views' matrices and which of them is chosen. The camera's matrix is
   world to view, m[row][col] with the translation in row 3 (include/sys/math3d.h), so a direction in the world is
   turned into the view's by the columns: x (the view's right, as assumed) is column 0 and the depth (ahead) column 2.
   That the view's x points right and its z ahead is how these matrices are usually made; it was not checked in a
   run, and bt3_settings.txt a11y_radar_flip swaps them if the reader says left for right or ahead for behind. */
typedef struct {
    float world2view[4][4];        /* 0x000 */
    char unk40[0x280 - 0x40];
    int split;                     /* 0x280: 1 = the half-screen layout */
    char unk284[0x290 - 0x284];
} A11yCamView;
LAYOUT_ASSERT(sizeof(A11yCamView) == 0x290 && offsetof(A11yCamView, split) == 0x280, "BtlCamView");
typedef struct {
    char unk0[0x720];
    A11yCamView views[2];          /* 0x720: one per side */
    A11yCamView GAME_PTR cur;      /* 0xC40: the view BtlCam_SelectView chose */
} A11yCam;
LAYOUT_ASSERT(offsetof(A11yCam, views) == 0x720 && offsetof(A11yCam, cur) == 0xC40, "BtlCam");
extern A11yCam GAME_PTR gBtlCam; /* NULL outside a battle */

#define FOE_POSE 0x10 /* the fighter's pose block (include/battle/btl_char_move.h): pos x, y, z (metres) first */
#define FOE_LEVEL_M 3 /* metres of height difference that are told */
#define RADAR_NEAR 8  /* blanks between two tones when the rival is at hand, and */
#define RADAR_FAR 60  /* when it is far away */
#define RADAR_RANGE 80.0f /* metres at which the tone is at its softest */
#define RADAR_PITCH 440.0f /* Hz at the same height; an octave up for 40 metres above, an octave down for 40 below */

static int sRadar;      /* bt3_settings.txt a11y_radar, and the radar's key */
static int sRadarSide;  /* 0: the radar follows player 1, 1: player 2 */
static int sRadarFlip;  /* bt3_settings.txt a11y_radar_flip: 1 swaps left and right, 2 ahead and behind */

typedef struct {
    float dist;    /* metres between the two fighters' positions */
    float lateral; /* metres to the right of the view's axis (negative: left) */
    float forward; /* metres ahead along it (negative: behind) */
    float up;      /* metres above (negative: below); the game's y points down */
} A11yFoe;

/* The view the side is seen through: the half of a split screen, else the one the camera has chosen. */
static A11yCamView GAME_PTR foe_view(int side) {
    A11yCam GAME_PTR cam = gBtlCam;

    if (cam == NULL) {
        return NULL;
    }
    if (cam->views[0].split || cam->cur == NULL) {
        return &cam->views[side];
    }
    return cam->cur;
}

/* Where the fighter of side ^ 1 is, seen from the fighter of `side`. 0 when either one is not there. Only reads. */
static int foe_where(int side, A11yFoe *out) {
    void GAME_PTR me = BtlChar_FindBySide(side);
    void GAME_PTR foe = BtlChar_FindBySide(side ^ 1);
    A11yCamView GAME_PTR v;
    float GAME_PTR a;
    float GAME_PTR b;
    float dx, dy, dz;

    if (me == NULL || foe == NULL) {
        return 0;
    }
    a = (float GAME_PTR)((uint8_t GAME_PTR)me + FOE_POSE);
    b = (float GAME_PTR)((uint8_t GAME_PTR)foe + FOE_POSE);
    dx = b[0] - a[0];
    dy = b[1] - a[1];
    dz = b[2] - a[2];
    out->dist = sqrtf(dx * dx + dy * dy + dz * dz);
    out->up = -dy;
    out->lateral = out->forward = 0.0f;
    if ((v = foe_view(side)) != NULL) {
        out->lateral = dx * v->world2view[0][0] + dy * v->world2view[1][0] + dz * v->world2view[2][0];
        out->forward = dx * v->world2view[0][2] + dy * v->world2view[1][2] + dz * v->world2view[2][2];
    }
    if (sRadarFlip & 1) {
        out->lateral = -out->lateral;
    }
    if (sRadarFlip & 2) {
        out->forward = -out->forward;
    }
    return out->dist == out->dist && out->dist < 1.0e6f; /* (not a number, or not a place: nothing) */
}

/* The eight directions, by the angle from straight ahead, clockwise, in steps of 45 degrees. */
static const char *const kBearing[8] = {"ahead",
                                        "ahead and to the right",
                                        "to the right",
                                        "behind and to the right",
                                        "behind",
                                        "behind and to the left",
                                        "to the left",
                                        "ahead and to the left"};

static int foe_sector(const A11yFoe *f) {
    float deg = atan2f(f->lateral, f->forward) * (180.0f / 3.14159265f);

    if (deg < 0.0f) {
        deg += 360.0f;
    }
    return (int)((deg + 22.5f) / 45.0f) % 8;
}

/* "Player 2: 34 meters, ahead and to the right, 12 meters above", from the view of the player asked for. */
static void say_foe(int side) {
    A11yFoe f;
    char text[256], note[160];
    size_t n;
    int up;

    if (!fighting() || btl_menu_shown() != NULL || !foe_where(side, &f)) {
        PortA11y_Note("rival asked for outside a fight");
        return;
    }
    up = (int)(f.up >= 0.0f ? f.up + 0.5f : f.up - 0.5f);
    n = (size_t)snprintf(text, sizeof(text), tr("Player %d: %d meters, %s"), (side ^ 1) + 1, (int)(f.dist + 0.5f),
                         tr(kBearing[foe_sector(&f)]));
    if (up >= FOE_LEVEL_M && n < sizeof(text)) {
        snprintf(text + n, sizeof(text) - n, tr(", %d meters above"), up);
    } else if (up <= -FOE_LEVEL_M && n < sizeof(text)) {
        snprintf(text + n, sizeof(text) - n, tr(", %d meters below"), -up);
    } else if (n < sizeof(text)) {
        snprintf(text + n, sizeof(text) - n, "%s", tr(", at the same height"));
    }
    snprintf(note, sizeof(note), "foe: from player %d: dist %.1f lateral %.1f forward %.1f up %.1f", side + 1, f.dist,
             f.lateral, f.forward, f.up);
    PortA11y_Note(note);
    PortA11y_Say(text, A11Y_INTERRUPT);
}

/* The rival's place on request (its key), and the radar: a short tone every few blanks, the closer the rival the
   quicker and louder. It sounds on the side the rival is on (pan), higher the higher the rival is and with a buzzing
   edge when it is behind. Nothing while the gauges are hidden or a menu is over the fight. */
static void fight_radar(void) {
    static int wait;
    A11yFoe f;
    float closeness, pitch, up;
    int ask = PortA11y_FoeAsked(), interval;

    if (PortA11y_RadarPressed()) {
        sRadar = !sRadar;
        wait = 0;
        PortA11y_Say(sRadar ? tr("Radar on") : tr("Radar off"), A11Y_INTERRUPT);
    }
    if (ask > 0) {
        say_foe(ask - 1);
    }
    if (!sRadar || !fighting() || btl_menu_shown() != NULL) {
        wait = 0;
        return;
    }
    if (--wait > 0) {
        return;
    }
    if (!foe_where(sRadarSide, &f)) {
        wait = 15;
        return;
    }
    closeness = 1.0f - (f.dist >= RADAR_RANGE ? 1.0f : f.dist / RADAR_RANGE);
    up = f.up < -40.0f ? -40.0f : f.up > 40.0f ? 40.0f : f.up;
    pitch = RADAR_PITCH * powf(2.0f, up / 40.0f);
    PortA11y_Ping(sinf(atan2f(f.lateral, f.forward)), closeness, pitch, f.forward < 0.0f);
    interval = RADAR_NEAR + (int)((RADAR_FAR - RADAR_NEAR) * (1.0f - closeness));
    wait = interval;
}

/* Once per blank (plat_stub.c: Port_VBlank). */
void PortA11y_GameTick(void) {
    int v;

    if (!PortA11y_Begin() || gPortResim) {
        return;
    }
    sAfterHeading = 0; /* (a screen's name holds back only the first item of the same blank: one said later, after the
                          cursor moved, cuts whatever is still being read) */
    if (!sOn) {
        sOn = 1;
        v = Port_Setting("a11y_menu_voices", 50);
        sMenuVoices = v < 0 ? 0 : v > 100 ? 100 : v;
        v = Port_Setting("a11y_fight_voices", sMenuVoices);
        sFightVoices = v < 0 ? 0 : v > 100 ? 100 : v;
        sAlerts = Port_Setting("a11y_alerts", 3) & 15;
        v = Port_Setting("a11y_alerts_step", 0);
        sAlertStep = v <= 0 ? 0 : v < 5 ? 5 : v > 50 ? 50 : v;
        sSubtitles = Port_Setting("a11y_subtitles", 1) != 0;
        sMenuGuides = Port_Setting("a11y_menu_guides", 1) != 0;
        sStorySubtitles = Port_Setting("a11y_story_subtitles", 1) != 0;
        sRadar = Port_Setting("a11y_radar", 0) != 0;
        sRadarSide = Port_Setting("a11y_radar_side", 1) == 2;
        sRadarFlip = Port_Setting("a11y_radar_flip", 0);
    }
    sBlank++;
    battle_watch();
    screen_change();
    dialog();
    if (gProgress != NULL) {
        title();
        main_menu();
    }
    duel_menu();
    options();
    char_select();
    solo_select();
    entry_select();
    ub_menu();
    mission_select();
    tour_menu();
    hist_select();
    episode_list();
    train_menu();
    survival_select();
    sim_top();
    bracket();
    team_select();
    ub_team_select();
    ub_rank();
    evo_top();
    evo_custom();
    shen_menu();
    boot_screens();
    dc_menu();
    dc_list();
    dc_pass();
    replay_menu();
    char_ref();
    shop();
    disc_fusion();
    sim_day();
    sim_result();
    ubz_sel();
    ub_result();
    mis_result();
    surv_result();
    hist_result();
    get_win();
    item_panel();
    btl_menu();
    msg_window();
    shown_text();
    fight_gauges();
    fight_cues();
    fight_alerts();
    fight_radar();
}
