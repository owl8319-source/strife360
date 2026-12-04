// Strife 360: what the Xbox 360 layer (xenon/) asks of Strife's game code, and what the port adds to the game:
//
// - whether a menu or conversation is up, and opening the menu when the Guide opens (xenon/i_joystick.c);
// - the port's version on the title screen (d_main.c, D_PageDrawer);
// - the INFO controls page, in place of Strife's three PC keyboard pages (m_menu.c, Read This);
// - the developer cheat menu: hold LB + RB + Back for about a second in a level (d_main.c);
// - the weapon wheel (RB held), the quick inventory (Y held) and the objective log (S360_Responder, d_main.c).

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "crispy.h"
#include "deh_str.h"
#include "doomdef.h"
#include "doomstat.h"
#include "d_main.h"
#include "hu_stuff.h"
#include "i_joystick.h"
#include "i_swap.h"
#include "i_truecolor.h"
#include "i_timer.h"
#include "i_video.h"
#include "m_controls.h"
#include "m_menu.h"
#include "m_misc.h"
#include "m_saves.h"
#include "p_dialog.h"
#include "info.h"
#include "s_sound.h"
#include "sounds.h"
#include "st_stuff.h"
#include "r_state.h"
#include "strife360.h"
#include "v_trans.h"
#include "v_video.h"
#include "w_wad.h"
#include "z_zone.h"

// The controller: art/360_controller.svg, as Hexen 360 draws it, in Strife's palette.
#include "info360_art.h"

boolean DM_Active = false;

// Options > 360 Settings, kept in strife.cfg.
int strife360_autosave = 1;

// Whether a menu, a question, a conversation or the cheat menu is up: there the controller's A and B select and
// go back (m_menu.c reads them as the fire and use buttons) rather than jump and show the objectives
// (xenon/i_joystick.c).
boolean S360_MenuUp(void)
{
    return menuactive || menuindialog || DM_Active;
}

// The Guide or one of the console's dialogs opened. Over a level, the menu opens, which pauses the game
// (m_menu.c's menupause), so it waits for the player when the dialog closes.
void S360_SystemUIOpened(void)
{
    if (!menuactive && !menuindialog && !DM_Active && gamestate == GS_LEVEL && !demoplayback)
    {
        M_StartControlPanel();
    }
}

// Text in Strife's small font (hu_font), on its 320x200 screen, moved right by WIDESCREENDELTA in widescreen as
// V_DrawPatch moves everything. Unlike M_WriteText it never starts a new line near the right edge.

int S360_TextWidth(const char *text)
{
    int width = 0;

    for (; *text != '\0'; text++)
    {
        const int c = toupper((unsigned char) *text) - HU_FONTSTART;

        width += (c < 0 || c >= HU_FONTSIZE) ? 4 : SHORT(hu_font[c]->width);
    }

    return width;
}

void S360_DrawText(int x, int y, const char *text)
{
    for (; *text != '\0'; text++)
    {
        const int c = toupper((unsigned char) *text) - HU_FONTSTART;

        if (c < 0 || c >= HU_FONTSIZE)
        {
            x += 4;
            continue;
        }

        V_DrawPatch(x, y, hu_font[c]);
        x += SHORT(hu_font[c]->width);
    }
}

static void DrawTextIn(int x, int y, const char *text, int colour)
{
    dp_translation = cr[colour];
    S360_DrawText(x, y, text);
    dp_translation = NULL;
}

static void DrawCentred(int y, const char *text, int colour)
{
    DrawTextIn(ORIGWIDTH / 2 - S360_TextWidth(text) / 2, y, text, colour);
}

// Darkens a box of the 320x200 screen through COLORMAP, as Strife darkens a dim room: light level 0 (as bright as
// the game) to 31. [crispy] Twice the size with the high resolution, moved right by WIDESCREENDELTA in widescreen.
static void Darken(int left, int top, int right, int bottom, int level)
{
#ifdef CRISPY_TRUECOLOR
    // With true colour the pixels are colours, not palette indexes, so they're scaled towards black, as COLORMAP's
    // level would darken them: level 31 of 32 leaves an eighth. (0.5's look-up through COLORMAP read far past it
    // and crashed the game as the cheat menu opened.)
    const int brightness = 256 - level * 7;
#else
    const byte *colormap = (const byte *) W_CacheLumpName("COLORMAP", PU_CACHE) + 256 * level;
#endif

    left = (left + WIDESCREENDELTA) << crispy->hires;
    right = (right + WIDESCREENDELTA) << crispy->hires;

    for (int y = top << crispy->hires; y < bottom << crispy->hires; y++)
    {
        pixel_t *row = I_VideoBuffer + y * SCREENWIDTH;

        for (int x = left; x < right; x++)
        {
#ifdef CRISPY_TRUECOLOR
            row[x] = I_BlendDark(row[x], brightness);
#else
            row[x] = colormap[row[x]];
#endif
        }
    }
}

// The port's version, in the title screen's lower right corner: the screen's corner in widescreen.
void S360_DrawVersion(void)
{
    const char *version = "V" STRIFE360_VERSION;

    DrawTextIn(ORIGWIDTH + WIDESCREENDELTA - S360_TextWidth(version) - 4, ORIGHEIGHT - 11, version, CR_GOLD);
}

// A heartbeat on the controller while health is low: a beat a second at 25 or less, faster at 10 or less. Strife's
// screen doesn't warn of it, and the status bar's number is small on a TV.
void S360_Heartbeat(int health)
{
    static int tics = 0;
    int period;

    if (health <= 0 || health > 25)
    {
        tics = 0;
        return;
    }

    period = health <= 10 ? TICRATE * 2 / 3 : TICRATE;

    // Each beat strong and long enough for the heavy motor to spin up: 0.3's (20% for 70 ms) wasn't felt.
    if (tics % period == 0)
    {
        if (tics == 0)
            printf("strife360: heartbeat at %d health\n", health);
        I_Rumble(health <= 10 ? 70 : 55, 120);
    }
    else if (tics % period == 7)
        I_Rumble(health <= 10 ? 50 : 40, 100);

    tics++;
}

//
// The INFO controls page.
//

typedef struct
{
    const char *button;
    const char *action;
} control_t;

// The controls as the game starts; Options > 360 Settings > Button Layout changes them.
static const control_t left_column[] = {
    { "LT",       "USE" },
    { "RT",       "FIRE" },
    { "LB / RB",  "WEAPONS" },
    { "L STICK",  "MOVE" },
    { "R STICK",  "TURN / LOOK" },
    { "L CLICK",  "WALK / RUN" },
    { "R CLICK",  "CENTER VIEW" },
    { "START",    "MENU" },
};

static const control_t right_column[] = {
    { "A",        "JUMP" },
    { "X",        "USE ITEM" },
    { "B",        "OBJECTIVES" },
    { "Y (HOLD)", "INVENTORY" },
    { "D-PAD",    "PICK ITEM" },
    { "D-UP",     "USE HEALTH" },
    { "D-DOWN",   "KEYS" },
    { "BACK",     "MAP" },
};

// Names beside the shoulder buttons on the drawing.
static const struct
{
    const char *text;
    int x;
    int y;
} tags[] = {
    { "LT", 92, 26 },
    { "RT", 216, 26 },
    { "LB", 74, 38 },
    { "RB", 230, 38 },
};

#define COUNT(a) ((int) (sizeof(a) / sizeof((a)[0])))

#define LIST_TOP 135
#define LIST_ROW 8
#define LEFT_BUTTON_X 10
#define LEFT_ACTION_X 66
#define RIGHT_BUTTON_X 166
#define RIGHT_ACTION_X 226

// Unpacks info360_art.h into its box (the header says how). With Crispy's high resolution each pixel is drawn 2x2,
// and widescreen moves it right by WIDESCREENDELTA, as Crispy draws the menus.
static void DrawController(void)
{
    const int scale = 1 << crispy->hires;
    const unsigned char *in = controls_art;
    const unsigned char *const end = controls_art + sizeof(controls_art);
    int i = 0;

    while (in < end && i < CONTROLS_ART_W * CONTROLS_ART_H)
    {
        const int header = *in++;
        const int count = (header & 0x7f) + 1;

        for (int k = 0; k < count && i < CONTROLS_ART_W * CONTROLS_ART_H; k++, i++)
        {
            if (header & 0x80)
            {
                continue;
            }

            const int x = (CONTROLS_ART_X + WIDESCREENDELTA + i % CONTROLS_ART_W) * scale;
            const int y = (CONTROLS_ART_Y + i / CONTROLS_ART_W) * scale;
#ifdef CRISPY_TRUECOLOR
            // The picture's palette indexes, in colours.
            const pixel_t colour = pal_color[*in++];
#else
            const pixel_t colour = *in++;
#endif

            for (int dy = 0; dy < scale; dy++)
            {
                for (int dx = 0; dx < scale; dx++)
                {
                    I_VideoBuffer[(y + dy) * SCREENWIDTH + x + dx] = colour;
                }
            }
        }
    }
}

static void DrawColumn(const control_t *controls, int count, int button_x, int action_x)
{
    for (int i = 0; i < count; i++)
    {
        const int y = LIST_TOP + i * LIST_ROW;

        DrawTextIn(button_x, y, controls[i].button, CR_GOLD);
        S360_DrawText(action_x, y, controls[i].action);
    }
}

void S360_DrawControlsPage(void)
{
    // The title screen, darkened, behind it all; its sides filled in widescreen as Crispy fills them.
    V_DrawPatchFullScreen(W_CacheLumpName(DEH_String("TITLEPIC"), PU_CACHE), false);
    Darken(-WIDESCREENDELTA, 0, ORIGWIDTH + WIDESCREENDELTA, ORIGHEIGHT, 28);

    DrawCentred(6, "DEFAULT CONTROLS", CR_GOLD);
    DrawController();

    for (int i = 0; i < COUNT(tags); i++)
    {
        S360_DrawText(tags[i].x, tags[i].y, tags[i].text);
    }

    DrawCentred(CONTROLS_ART_Y + CONTROLS_ART_H + 2, "HOLD RB FOR THE WEAPON WHEEL", CR_GRAY);

    DrawColumn(left_column, COUNT(left_column), LEFT_BUTTON_X, LEFT_ACTION_X);
    DrawColumn(right_column, COUNT(right_column), RIGHT_BUTTON_X, RIGHT_ACTION_X);
}

//
// The developer cheat menu.
//
// It opens over the game, paused, with these cheats and no others. Each types its cheat's letters into Strife's own
// cheat code (st_stuff.c, ST_Responder), so it does the same, with the same message; only the keyboard is left
// out. D-pad or left stick: choose. A: select. B: close. (Not Start: the menu opens on Start, so closing on it
// would open that straight after.)
//

// How long LB + RB + Back are held before the menu opens.
#define HOLD_MS 1000

// How long a held direction waits before it moves again, in tics; Strife's menu waits the same.
#define REPEAT_TICS 5

// The box, on Strife's 320x200 screen, above its status bar.
#define BOX_LEFT 30
#define BOX_RIGHT 290
#define BOX_TOP 8
#define BOX_BOTTOM 150
#define TITLE_Y 14
#define FIRST_ITEM_Y 34
#define ITEM_HEIGHT 11
#define ITEM_X 54
#define VALUE_RIGHT 274
#define CURSOR_X 42
#define HINT_Y 132

typedef enum
{
    VALUE_NONE,
    VALUE_GOD,
    VALUE_NOCLIP,
    VALUE_STONECOLD,
    VALUE_FPS,
} devvalue_t;

typedef struct
{
    const char *name;
    const char *cheat;
    devvalue_t value;
} devmenu_item_t;

static const devmenu_item_t items[] = {
    { "GOD MODE",              "omnipotent", VALUE_GOD },
    { "ALL WEAPONS AND AMMO",  "boomstix",   VALUE_NONE },
    { "KEYS (AGAIN FOR MORE)", "jimmy",      VALUE_NONE },
    { "HEALTH ITEMS",          "pumpuph",    VALUE_NONE },
    { "STAMINA AND ACCURACY",  "pumpups",    VALUE_NONE },
    { "NO CLIPPING",           "elvis",      VALUE_NOCLIP },
    { "KILL EVERY MONSTER",    "stonecold",  VALUE_STONECOLD },
    { "FRAME-RATE COUNTER",    "showfps",    VALUE_FPS },
};

static int cursor = 0;
static boolean was_paused;
static int move_wait;

// The combination: when it was first seen held, and whether this hold has opened the menu already.
static boolean combo_held = false;
static int combo_started_ms;
static boolean combo_used = false;

// The buttons the last event had, to act on presses, not holds.
static int last_buttons = 0;

static boolean ButtonPressed(int buttons, int button)
{
    return button >= 0 && (buttons & (1 << button)) != 0 && (last_buttons & (1 << button)) == 0;
}

static boolean CanOpen(void)
{
    return gamestate == GS_LEVEL && !menuactive && !menuindialog && !demoplayback && !netgame && usergame
        && players[consoleplayer].mo != NULL && players[consoleplayer].mo->health > 0;
}

static void Open(void)
{
    DM_Active = true;
    was_paused = paused;
    paused = true;
    S_StartSound(NULL, sfx_swtchn);
}

static void Close(void)
{
    DM_Active = false;
    paused = was_paused;
    S_StartSound(NULL, sfx_swtchn);
}

// Types the cheat into the status bar's cheat code, a letter at a time, as the keyboard would. Only the letters
// are given (data2); data1, the key, is none, so no other command of the status bar's runs.
static void Select(void)
{
    event_t ev;

    memset(&ev, 0, sizeof(ev));
    ev.type = ev_keydown;
    ev.data1 = -1;

    for (const char *c = items[cursor].cheat; *c != '\0'; c++)
    {
        ev.data2 = ev.data3 = *c;
        ST_Responder(&ev);
    }

    S_StartSound(NULL, sfx_mtalht);
}

static void Move(int direction)
{
    if (I_GetTime() < move_wait)
    {
        return;
    }

    if ((JOY_GET_DPAD(direction) | JOY_GET_LSTICK(direction)) & JOY_DIR_UP)
    {
        cursor = (cursor + COUNT(items) - 1) % COUNT(items);
        S_StartSound(NULL, sfx_pstop);
        move_wait = I_GetTime() + REPEAT_TICS;
    }
    else if ((JOY_GET_DPAD(direction) | JOY_GET_LSTICK(direction)) & JOY_DIR_DOWN)
    {
        cursor = (cursor + 1) % COUNT(items);
        S_StartSound(NULL, sfx_pstop);
        move_wait = I_GetTime() + REPEAT_TICS;
    }
}

// Watches for the combination, and runs the menu while it's open. True when it takes the event.
boolean DM_Responder(event_t *event)
{
    boolean taken = false;

    if (event->type != ev_joystick)
    {
        // With the menu open, nothing reaches the game.
        return DM_Active;
    }

    const int buttons = event->data1;

    if (buttons & (1 << JOY_DEV_COMBO_BUTTON))
    {
        if (!combo_held)
        {
            combo_held = true;
            combo_started_ms = I_GetTimeMS();
        }
        else if (!combo_used && !DM_Active && I_GetTimeMS() - combo_started_ms >= HOLD_MS && CanOpen())
        {
            combo_used = true;
            Open();
            last_buttons = buttons;
            return true;
        }
    }
    else
    {
        combo_held = false;
        combo_used = false;
    }

    if (DM_Active)
    {
        // The level can end under the menu (a death, a conversation's exit); then it closes.
        if (gamestate != GS_LEVEL || menuactive || menuindialog)
        {
            Close();
        }
        else if (ButtonPressed(buttons, joybuse))
        {
            Close();
        }
        else if (ButtonPressed(buttons, joybfire))
        {
            Select();
        }
        else
        {
            Move(event->data6);
        }

        taken = true;
    }

    last_buttons = buttons;

    return taken;
}

static const char *ItemValue(int i)
{
    const player_t *player = &players[consoleplayer];

    switch (items[i].value)
    {
        case VALUE_GOD:
            return (player->cheats & CF_GODMODE) ? "ON" : "OFF";
        case VALUE_NOCLIP:
            return (player->cheats & CF_NOCLIP) ? "ON" : "OFF";
        case VALUE_STONECOLD:
            return stonecold ? "ON" : "OFF";
        case VALUE_FPS:
            return player->powers[pw_showfps] ? "ON" : "OFF";
        default:
            return NULL;
    }
}

void DM_Drawer(void)
{
    if (!DM_Active)
    {
        return;
    }

    Darken(BOX_LEFT, BOX_TOP, BOX_RIGHT, BOX_BOTTOM, 24);

    DrawCentred(TITLE_Y, "CHEATS", CR_GOLD);

    for (int i = 0; i < COUNT(items); i++)
    {
        const int y = FIRST_ITEM_Y + i * ITEM_HEIGHT;
        const char *value = ItemValue(i);

        S360_DrawText(ITEM_X, y, items[i].name);

        if (value != NULL)
        {
            DrawTextIn(VALUE_RIGHT - S360_TextWidth(value), y, value, value[1] == 'N' ? CR_GREEN : CR_DARK);
        }
    }

    // The cursor: Crispness' ">", blinking as it does there.
    DrawTextIn(CURSOR_X, FIRST_ITEM_Y + cursor * ITEM_HEIGHT, ">", (I_GetTime() & 8) ? CR_NONE : CR_DARK);

    DrawCentred(HINT_Y, "A SELECT   B CLOSE", CR_GRAY);
}

//
// The weapon wheel, the quick inventory and the objective log's button (S360_Responder).
//

// The weapon wheel's choice and the quick inventory's use, for g_game.c's G_BuildTiccmd to send in the next ticcmd:
// a weapon number key's slot (0 to 7), or -1; whether to use the chosen item.
int s360_weapon_slot = -1;
boolean s360_use_item = false;

boolean S360_WheelOpen = false;
boolean S360_QuickInventoryOpen = false;

// The wheel's eight places, Strife's eight weapon keys, round from the top: what each is called, the weapons
// that count as having it (the crossbow's two kinds, the grenade launcher's two, the Mauler and its torpedo), and
// the sprite the wheel shows for it, the weapon as it lies on the ground. The dagger has none (it's never picked
// up), so DaggerIcon makes one from the player's dagger hand; the Sigil's sprite follows how many pieces it has.
static const struct
{
    const char *name;
    int weapon;
    int other;
    const char *sprite;
} wheel_slots[8] = {
    { "DAGGER",       wp_fist,      -1,           NULL },
    { "CROSSBOW",     wp_elecbow,   wp_poisonbow, "CBOWA0" },
    { "ASSAULT GUN",  wp_rifle,     -1,           "RIFLA0" },
    { "MISSILES",     wp_missile,   -1,           "MMSLA0" },
    { "GRENADES",     wp_hegrenade, wp_wpgrenade, "GRNDA0" },
    { "FLAMETHROWER", wp_flame,     -1,           "FLAMA0" },
    { "MAULER",       wp_mauler,    wp_torpedo,   "TRPDA0" },
    { "SIGIL",        wp_sigil,     -1,           NULL },
};

static int wheel_choice = -1;

#define WHEEL_X 160
#define WHEEL_Y 84
// The ellipse the eight sprites sit on, across and down, and the box round each.
#define WHEEL_RADIUS_X 92
#define WHEEL_RADIUS_Y 62
#define WHEEL_CELL_W 54
#define WHEEL_CELL_H 30
// PLAYPAL's gold (227,191,0) and green (127,183,79): the box round the weapon pointed at, and round the one in hand.
#define WHEEL_GOLD 226
#define WHEEL_GREEN 99
// The stick must be pushed past this, of its travel, to point at a weapon.
#define WHEEL_STICK (FRACUNIT / 2)

static boolean SlotOwned(const player_t *player, int slot)
{
    return player->weaponowned[wheel_slots[slot].weapon]
        || (wheel_slots[slot].other >= 0 && player->weaponowned[wheel_slots[slot].other]);
}

static int ReadySlot(const player_t *player)
{
    for (int slot = 0; slot < 8; slot++)
    {
        if (player->readyweapon == wheel_slots[slot].weapon || player->readyweapon == wheel_slots[slot].other)
            return slot;
    }

    return -1;
}

// pi, as newlib's math.h may not name it.
#define S360_PI 3.14159265358979323846

static boolean CanUseOverlay(void)
{
    const player_t *player = &players[consoleplayer];

    return gamestate == GS_LEVEL && !menuactive && !menuindialog && !DM_Active && !demoplayback && !automapactive
        && player->mo != NULL && player->playerstate == PST_LIVE;
}

// Which place the right stick points at, or -1 while it's near the middle. x right, y down, as the stick reads.
static int StickSlot(int x, int y)
{
    const double length = sqrt((double) x * x + (double) y * y);
    double angle;
    int slot;

    if (length < WHEEL_STICK)
        return -1;

    // Clockwise from straight up.
    angle = atan2((double) x, (double) -y);
    if (angle < 0)
        angle += 2 * S360_PI;

    slot = (int) floor(angle / (S360_PI / 4) + 0.5) % 8;
    return slot;
}

static void WheelEvent(event_t *ev)
{
    const boolean held = (ev->data1 & (1 << JOY_WEAPON_WHEEL_BUTTON)) != 0;
    player_t *const player = &players[consoleplayer];

    if (held && !S360_WheelOpen && CanUseOverlay())
    {
        S360_WheelOpen = true;
        wheel_choice = -1;
        S_StartSound(NULL, sfx_swtchn);
    }

    if (!S360_WheelOpen)
        return;

    if (!held || !CanUseOverlay())
    {
        // Let go: the weapon pointed at, if the player has it.
        if (held == false && wheel_choice >= 0 && SlotOwned(player, wheel_choice))
            s360_weapon_slot = wheel_choice;

        S360_WheelOpen = false;
        return;
    }

    {
        // The right stick: data2 across, data5 down (up if the look is inverted, i_joystick.c).
        const int y = joystick_look_invert ? -ev->data5 : ev->data5;
        const int slot = StickSlot(ev->data2, y);

        if (slot >= 0 && slot != wheel_choice)
        {
            wheel_choice = slot;
            S_StartSound(NULL, sfx_pstop);
        }
    }

    // The right stick picks the weapon, not the view, while the wheel is open.
    ev->data2 = 0;
    ev->data5 = 0;
}

// The dagger's sprite for the wheel: the top left of PNCHD0 (the dagger hand, thrust forward), the blade and fist
// without the arm, at half size, made once as a patch V_DrawPatch can draw (little-endian, as in the WAD).
#define DAGGER_CROP_W 80
#define DAGGER_CROP_H 42
#define DAGGER_W (DAGGER_CROP_W / 2)
#define DAGGER_H (DAGGER_CROP_H / 2)

static patch_t *DaggerIcon(void)
{
    static patch_t *icon = NULL;
    static boolean tried = false;
    byte pixels[DAGGER_W * DAGGER_H];
    boolean opaque[DAGGER_W * DAGGER_H];
    const patch_t *hand;
    byte *out;
    int size, at;

    if (tried)
        return icon;

    tried = true;

    if (W_CheckNumForName("PNCHD0") < 0)
        return NULL;

    hand = W_CacheLumpName("PNCHD0", PU_STATIC);
    memset(opaque, 0, sizeof(opaque));

    for (int x = 0; x < DAGGER_CROP_W && x < SHORT(hand->width); x += 2)
    {
        const column_t *column = (const column_t *) ((const byte *) hand + LONG(hand->columnofs[x]));

        while (column->topdelta != 0xff)
        {
            const byte *source = (const byte *) column + 3;

            for (int j = 0; j < column->length; j++)
            {
                const int y = column->topdelta + j;

                if (y < DAGGER_CROP_H && (y & 1) == 0)
                {
                    pixels[(y / 2) * DAGGER_W + x / 2] = source[j];
                    opaque[(y / 2) * DAGGER_W + x / 2] = true;
                }
            }

            column = (const column_t *) ((const byte *) column + column->length + 4);
        }
    }

    W_ReleaseLumpName("PNCHD0");

    // The header, a column offset for each column, and each column's posts: at worst a post for every other pixel,
    // 4 bytes and its pixels each, and the end mark.
    size = 8 + 4 * DAGGER_W + DAGGER_W * (DAGGER_H * 5 + 1);
    out = Z_Malloc(size, PU_STATIC, NULL);
    memset(out, 0, size);
    icon = (patch_t *) out;
    icon->width = SHORT(DAGGER_W);
    icon->height = SHORT(DAGGER_H);
    icon->leftoffset = 0;
    icon->topoffset = 0;
    at = 8 + 4 * DAGGER_W;

    for (int x = 0; x < DAGGER_W; x++)
    {
        int y = 0;

        icon->columnofs[x] = LONG(at);

        while (y < DAGGER_H)
        {
            int top, length;

            if (!opaque[y * DAGGER_W + x])
            {
                y++;
                continue;
            }

            top = y;
            while (y < DAGGER_H && opaque[y * DAGGER_W + x])
                y++;
            length = y - top;

            out[at++] = top;
            out[at++] = length;
            out[at++] = pixels[top * DAGGER_W + x];
            for (int j = 0; j < length; j++)
                out[at++] = pixels[(top + j) * DAGGER_W + x];
            out[at++] = pixels[(y - 1) * DAGGER_W + x];
        }

        out[at++] = 0xff;
    }

    return icon;
}

// The sprite for a place on the wheel, or NULL if the WAD hasn't one (its name is shown instead).
static patch_t *SlotIcon(const player_t *player, int slot)
{
    char name[9];

    if (slot == 0)
        return DaggerIcon();

    if (wheel_slots[slot].sprite != NULL)
        M_StringCopy(name, wheel_slots[slot].sprite, sizeof(name));
    else
        M_snprintf(name, sizeof(name), "SIGL%c0", 'A' + BETWEEN(0, 4, player->sigiltype));

    return W_CheckNumForName(name) >= 0 ? W_CacheLumpName(name, PU_CACHE) : NULL;
}

// A box round a place on the wheel, on the 320x200 screen, in one of PLAYPAL's colours: two pixels wide with the
// high resolution.
static void WheelBox(int cx, int cy, int index)
{
#ifdef CRISPY_TRUECOLOR
    const pixel_t colour = pal_color[index];
#else
    const pixel_t colour = index;
#endif
    const int x = (cx - WHEEL_CELL_W / 2 + WIDESCREENDELTA) << crispy->hires;
    const int y = (cy - WHEEL_CELL_H / 2) << crispy->hires;
    const int w = WHEEL_CELL_W << crispy->hires;
    const int h = WHEEL_CELL_H << crispy->hires;

    V_DrawBox(x, y, w, h, colour);
    if (crispy->hires)
        V_DrawBox(x + 1, y + 1, w - 2, h - 2, colour);
}

// Each weapon's sprite round the wheel, dark if the player hasn't found it yet, the one in hand boxed in green and
// the one the stick points at in gold; its name in the middle.
static void WheelDrawer(void)
{
    const player_t *player = &players[consoleplayer];
    const int ready = ReadySlot(player);
    const char *centre;
    int colour;

    Darken(WHEEL_X - 140, WHEEL_Y - 84, WHEEL_X + 140, WHEEL_Y + 84, 25);

    for (int slot = 0; slot < 8; slot++)
    {
        const double angle = slot * (S360_PI / 4);
        const int cx = WHEEL_X + (int) floor(sin(angle) * WHEEL_RADIUS_X + 0.5);
        const int cy = WHEEL_Y - (int) floor(cos(angle) * WHEEL_RADIUS_Y + 0.5);
        const boolean owned = SlotOwned(player, slot);
        patch_t *icon = SlotIcon(player, slot);

        if (slot == wheel_choice)
            WheelBox(cx, cy, WHEEL_GOLD);
        else if (slot == ready)
            WheelBox(cx, cy, WHEEL_GREEN);

        if (icon != NULL)
        {
            // Centred in its box, whatever the sprite's offsets.
            const int x = cx - SHORT(icon->width) / 2 + SHORT(icon->leftoffset);
            const int y = cy - SHORT(icon->height) / 2 + SHORT(icon->topoffset);

            dp_translation = owned ? NULL : cr[CR_DARK];
            V_DrawPatch(x, y, icon);
            dp_translation = NULL;
        }
        else
        {
            const char *name = wheel_slots[slot].name;

            DrawTextIn(cx - S360_TextWidth(name) / 2, cy - 3, name, owned ? CR_NONE : CR_DARK);
        }
    }

    if (wheel_choice >= 0 && SlotOwned(player, wheel_choice))
    {
        centre = wheel_slots[wheel_choice].name;
        colour = CR_GOLD;
    }
    else if (wheel_choice >= 0)
    {
        centre = "NOT FOUND YET";
        colour = CR_GRAY;
    }
    else if (ready >= 0)
    {
        centre = wheel_slots[ready].name;
        colour = CR_GREEN;
    }
    else
    {
        centre = "RIGHT STICK";
        colour = CR_GRAY;
    }

    DrawTextIn(WHEEL_X - S360_TextWidth(centre) / 2, WHEEL_Y - 3, centre, colour);
}

// The quick inventory: every item the player carries, eight to a row, the chosen one under Strife's own inventory
// cursor; the D-pad or the left stick chooses, A uses it. Letting go of its button closes it, the item chosen staying
// chosen, as the status bar's D-pad left and right leave it.

#define QI_COLUMNS 8
#define QI_CELL_W 35
#define QI_CELL_H 30
#define QI_LEFT 20
#define QI_TOP 30
#define QI_REPEAT_TICS 6

static int qi_wait = 0;
static int qi_last_buttons = 0;

static void QuickInventoryEvent(event_t *ev)
{
    const boolean held = (ev->data1 & (1 << JOY_QUICK_INVENTORY_BUTTON)) != 0;
    player_t *const player = &players[consoleplayer];

    if (held && !S360_QuickInventoryOpen && CanUseOverlay())
    {
        S360_QuickInventoryOpen = true;
        qi_wait = 0;
        qi_last_buttons = ev->data1;
    }

    if (!S360_QuickInventoryOpen)
        return;

    if (!held || !CanUseOverlay())
    {
        S360_QuickInventoryOpen = false;
        return;
    }

    if (player->numinventory > 0 && I_GetTime() >= qi_wait)
    {
        const int dir = JOY_GET_DPAD(ev->data6) | JOY_GET_LSTICK(ev->data6);
        int cursor = player->inventorycursor;

        if (dir & JOY_DIR_LEFT)
            cursor--;
        else if (dir & JOY_DIR_RIGHT)
            cursor++;
        else if (dir & JOY_DIR_UP)
            cursor -= QI_COLUMNS;
        else if (dir & JOY_DIR_DOWN)
            cursor += QI_COLUMNS;

        if (cursor != player->inventorycursor && cursor >= 0 && cursor < player->numinventory)
        {
            player->inventorycursor = cursor;
            S_StartSound(NULL, sfx_pstop);
        }

        if (dir != JOY_DIR_NONE)
            qi_wait = I_GetTime() + QI_REPEAT_TICS;
    }

    // A uses the chosen item (g_game.c, as the use item button), pressed, not held.
    if (joybjump >= 0 && (ev->data1 & (1 << joybjump)) && !(qi_last_buttons & (1 << joybjump)))
        s360_use_item = true;

    qi_last_buttons = ev->data1;

    // While it's open, the D-pad and the left stick are the quick inventory's: the player doesn't walk, jump or move
    // the status bar's cursor too.
    if (joybjump >= 0) ev->data1 &= ~(1 << joybjump);
    if (joybinvleft >= 0) ev->data1 &= ~(1 << joybinvleft);
    if (joybinvright >= 0) ev->data1 &= ~(1 << joybinvright);
    if (joybuseartifact >= 0) ev->data1 &= ~(1 << joybuseartifact);
    ev->data3 = 0;
    ev->data4 = 0;
}

static void QuickInventoryDrawer(void)
{
    const player_t *player = &players[consoleplayer];
    const int rows = (player->numinventory + QI_COLUMNS - 1) / QI_COLUMNS;
    char text[64];

    Darken(QI_LEFT - 6, QI_TOP - 18, QI_LEFT + QI_COLUMNS * QI_CELL_W + 6,
           QI_TOP + (rows > 0 ? rows : 1) * QI_CELL_H + 22, 22);

    DrawCentred(QI_TOP - 14, "INVENTORY", CR_GOLD);

    if (player->numinventory == 0)
    {
        DrawCentred(QI_TOP + 10, "NOTHING CARRIED", CR_GRAY);
        return;
    }

    for (int i = 0; i < player->numinventory; i++)
    {
        const int x = QI_LEFT + (i % QI_COLUMNS) * QI_CELL_W;
        const int y = QI_TOP + (i / QI_COLUMNS) * QI_CELL_H;
        char icon[9];
        int lump;

        if (i == player->inventorycursor)
            V_DrawPatch(x, y, W_CacheLumpName(DEH_String("INVCURS"), PU_CACHE));

        DEH_snprintf(icon, sizeof(icon), "I_%s", DEH_String(sprnames[player->inventory[i].sprite]));
        lump = W_CheckNumForName(icon);
        if (lump >= 0)
            V_DrawPatch(x + 6, y + 2, W_CacheLumpNum(lump, PU_CACHE));

        M_snprintf(text, sizeof(text), "%d", player->inventory[i].amount);
        DrawTextIn(x + QI_CELL_W - 4 - S360_TextWidth(text), y + 20, text, CR_GOLD);
    }

    // The chosen item's name, under the grid.
    if (player->inventorycursor >= 0 && player->inventorycursor < player->numinventory)
    {
        const inventory_t *inv = &player->inventory[player->inventorycursor];

        M_snprintf(text, sizeof(text), "%s", mobjinfo[inv->type].name ? mobjinfo[inv->type].name : "");
        DrawCentred(QI_TOP + rows * QI_CELL_H + 6, text, CR_NONE);
    }
}

// The objective log's button, pressed.
static int log_last_buttons = 0;

boolean S360_Responder(event_t *ev)
{
    if (ev->type != ev_joystick)
        return false;

    WheelEvent(ev);
    QuickInventoryEvent(ev);

    if ((ev->data1 & (1 << JOY_OBJECTIVE_LOG_BUTTON)) && !(log_last_buttons & (1 << JOY_OBJECTIVE_LOG_BUTTON))
        && gamestate == GS_LEVEL && !menuactive && !menuindialog && !DM_Active)
    {
        M_S360OpenObjectiveLog();
        log_last_buttons = ev->data1;
        return true;
    }

    log_last_buttons = ev->data1;

    // The event goes on to the game, without what the wheel or the quick inventory took.
    return false;
}

void S360_Drawer(void)
{
    if (S360_WheelOpen)
        WheelDrawer();
    else if (S360_QuickInventoryOpen)
        QuickInventoryDrawer();
}

//
// The objective log: each objective the game gives, newest last, kept with the game in the "current" save folder
// (strfsav6.ssg, as Strife's own mis_obj is), so a save takes it with it and a load brings it back (m_saves.c copies
// the whole folder).
//

#define LOG_MAX 64
#define LOG_FILE "objlog"

static char objective_log[LOG_MAX][OBJECTIVE_LEN];
static int log_count = 0;

static char *LogPath(void)
{
    return M_SafeFilePath(savepathtemp, LOG_FILE);
}

static void WriteLog(void)
{
    char *path = LogPath();

    M_WriteFile(path, objective_log, log_count * OBJECTIVE_LEN);
    Z_Free(path);
}

// A new game, or a game loaded: the log as the current save folder has it (none, for a new game).
void S360_ObjectiveLogReset(void)
{
    char *path = LogPath();

    log_count = 0;

    if (M_FileExists(path))
    {
        byte *data;
        const int length = M_ReadFile(path, &data);

        log_count = length / OBJECTIVE_LEN;
        if (log_count > LOG_MAX)
            log_count = LOG_MAX;

        memcpy(objective_log, data, log_count * OBJECTIVE_LEN);
        Z_Free(data);

        for (int i = 0; i < log_count; i++)
            objective_log[i][OBJECTIVE_LEN - 1] = '\0';
    }

    Z_Free(path);
}

// Once a tic in a level: an objective that isn't the log's last goes in it.
void S360_ObjectiveTicker(void)
{
    if (mission_objective[0] == '\0' || !usergame || demoplayback || netgame)
        return;

    if (log_count > 0 && !strncmp(objective_log[log_count - 1], mission_objective, OBJECTIVE_LEN))
        return;

    // Full: the oldest goes.
    if (log_count == LOG_MAX)
    {
        memmove(objective_log[0], objective_log[1], (LOG_MAX - 1) * OBJECTIVE_LEN);
        log_count--;
    }

    M_StringCopy(objective_log[log_count], mission_objective, OBJECTIVE_LEN);
    log_count++;
    WriteLog();
}

int S360_ObjectiveCount(void)
{
    return log_count;
}

// The n-th objective, 0 the newest.
const char *S360_Objective(int n)
{
    if (n < 0 || n >= log_count)
        return "";

    return objective_log[log_count - 1 - n];
}
