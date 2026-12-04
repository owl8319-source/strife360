// Strife 360: the Xbox 360 controller, read through SDL3 (SDL-xenon reads it with XamInputGetState), posted to the
// game as Crispy Doom's ev_joystick events with a fixed layout:
//
//   In the game                          In the menus and conversations
//   Left stick    move and strafe        Left stick, D-pad  choose
//   Right stick   turn and look          A                  select (yes, on a question)
//   RT            fire                   B                  back (no, on a question)
//   LT            use (doors, talk)      Start              open the menu
//   A             jump
//   B (hold)      objectives             On the map
//   X             use the chosen item    LB / RB            zoom out / in
//   Y (hold)      quick inventory        Right stick click  follow the player or not
//   LB            previous weapon
//   RB            next weapon; held, the weapon wheel
//   D-pad left / right  choose an item
//   D-pad up      use health
//   D-pad down    keys (press again for the next page)
//   Left stick click  walk (run, with always run off)
//   Right stick click  centre the view
//   Back          map
//   Start         menu
//
// That's the layout as the game starts; joystick_button_<name> in crispy-strife.cfg gives each button but Start
// another action. Strife's own commands (objectives, inventory, keys, health, drop, quick save and load, the map's
// zoom and follow) are keys on a PC, so the controller posts those keys' presses and releases: holding B shows the
// objectives as holding the key does. When the Guide or one of the console's dialogs opens, the game opens its
// menu, which pauses it, and the controller reads as let go until the dialog closes.

#include <stdio.h>
#include <string.h>
#include <strings.h>

#include <SDL3/SDL.h>

#include "d_event.h"
#include "doomtype.h"
#include "i_joystick.h"
#include "i_system.h"
#include "m_config.h"
#include "m_controls.h"
#include "m_fixed.h"
#include "m_misc.h"

#include "xsdk/xam.h"

// Whether a menu, question, conversation or the cheat menu is up (strife/strife360.c): A and B mean select and back
// there. Opens Strife's menu, pausing the game, when the Guide opens over a level.
extern boolean S360_MenuUp(void);
extern void S360_SystemUIOpened(void);
// Whether the map is up (strife/am_map.c): the bumpers and the right stick's click work it.
extern boolean automapactive;

// The virtual buttons the joyb* variables name.
enum
{
    VB_FIRE,
    VB_USE,
    VB_PREV_WEAPON,
    VB_NEXT_WEAPON,
    VB_INV_LEFT,
    VB_INV_RIGHT,
    VB_USE_ARTIFACT,
    VB_FLY_UP,
    VB_FLY_DOWN,
    VB_FLY_CENTER,
    VB_MENU,
    VB_AUTOMAP,
    // 12 is JOY_DEV_COMBO_BUTTON.
    VB_SPEED = 13,
    VB_JUMP,
    VB_MAP_ZOOM_OUT = JOY_MAP_ZOOM_OUT_BUTTON,
    VB_MAP_ZOOM_IN = JOY_MAP_ZOOM_IN_BUTTON,
    VB_MAP_FOLLOW = JOY_MAP_FOLLOW_BUTTON,
    VB_QUICKSAVE = JOY_QUICKSAVE_BUTTON,
    VB_QUICKLOAD = JOY_QUICKLOAD_BUTTON,
};

// Strife's g_game.c treats a speed button past its 20 buttons as always held: always run.
#define ALWAYS_RUN_BUTTON 29

// No speed button: the run button reads as never held (g_game.c's speedkeydown), so the game walks.
#define NO_SPEED_BUTTON -1
// Menus move once the stick is past half its travel.
#define DIRECTION_DEAD_ZONE (50 * 32768 / 100)

static SDL_Gamepad *gamepad = NULL;
static boolean joystick_initialized = false;

int use_analog = 1;
int joystick_turn_sensitivity = 10;
int joystick_move_sensitivity = 10;
int joystick_look_sensitivity = 10;
int joystick_look_invert = 0;
// Percent of a stick's travel.
int joystick_dead_zone = 25;
int joystick_always_run = 1;
int joystick_vibration = 1;

// What each button does: an action's name in the settings (joystick_button_<name>), read into button_action as the
// game starts and whenever the setting changes.

enum
{
    ACTION_NONE,
    ACTION_FIRE,
    ACTION_USE,
    ACTION_JUMP,
    ACTION_SPEED,
    ACTION_PREV_WEAPON,
    ACTION_NEXT_WEAPON,
    ACTION_INV_LEFT,
    ACTION_INV_RIGHT,
    ACTION_USE_ITEM,
    ACTION_USE_HEALTH,
    ACTION_DROP_ITEM,
    ACTION_OBJECTIVES,
    ACTION_INVENTORY,
    ACTION_KEYS,
    ACTION_CENTER,
    ACTION_MAP,
    ACTION_MENU,
    ACTION_QUICKSAVE,
    ACTION_QUICKLOAD,
    ACTION_RECALL,
    ACTION_ITEM_COUNT,
    ACTION_WEAPON_WHEEL,
    ACTION_QUICK_INVENTORY,
    ACTION_OBJECTIVE_LOG,
};

// Held past this, the weapon wheel's button opens the wheel; let go sooner, it's the next weapon.
#define WHEEL_HOLD_MS 200

typedef struct
{
    const char *setting;  // joystick_button_<setting>
    const char *label;    // in the Button Layout menu
    int sdl_button;       // or -1 for a trigger
    int sdl_trigger;
    int default_action;
} mapped_button_t;

static const mapped_button_t mapped_buttons[NUM_MAPPED_BUTTONS] = {
    {"a",          "A",                  SDL_GAMEPAD_BUTTON_SOUTH,          -1, ACTION_JUMP},
    {"b",          "B",                  SDL_GAMEPAD_BUTTON_EAST,           -1, ACTION_OBJECTIVES},
    {"x",          "X",                  SDL_GAMEPAD_BUTTON_WEST,           -1, ACTION_USE_ITEM},
    {"y",          "Y",                  SDL_GAMEPAD_BUTTON_NORTH,          -1, ACTION_QUICK_INVENTORY},
    {"lb",         "LB",                 SDL_GAMEPAD_BUTTON_LEFT_SHOULDER,  -1, ACTION_PREV_WEAPON},
    {"rb",         "RB",                 SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, -1, ACTION_WEAPON_WHEEL},
    {"lt",         "LT",                 -1, SDL_GAMEPAD_AXIS_LEFT_TRIGGER,     ACTION_USE},
    {"rt",         "RT",                 -1, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,    ACTION_FIRE},
    {"back",       "BACK",               SDL_GAMEPAD_BUTTON_BACK,           -1, ACTION_MAP},
    {"lstick",     "LEFT STICK CLICK",   SDL_GAMEPAD_BUTTON_LEFT_STICK,     -1, ACTION_SPEED},
    {"rstick",     "RIGHT STICK CLICK",  SDL_GAMEPAD_BUTTON_RIGHT_STICK,    -1, ACTION_CENTER},
    {"dpad_up",    "D-PAD UP",           SDL_GAMEPAD_BUTTON_DPAD_UP,        -1, ACTION_USE_HEALTH},
    {"dpad_down",  "D-PAD DOWN",         SDL_GAMEPAD_BUTTON_DPAD_DOWN,      -1, ACTION_KEYS},
    {"dpad_left",  "D-PAD LEFT",         SDL_GAMEPAD_BUTTON_DPAD_LEFT,      -1, ACTION_INV_LEFT},
    {"dpad_right", "D-PAD RIGHT",        SDL_GAMEPAD_BUTTON_DPAD_RIGHT,     -1, ACTION_INV_RIGHT},
};

// The actions' names in the settings and labels in the menu, in the ACTION_ order.
static const char *const action_settings[NUM_BUTTON_ACTIONS] = {
    "none", "fire", "use", "jump", "speed", "prevweapon", "nextweapon",
    "invleft", "invright", "useitem", "usehealth", "dropitem", "objectives", "inventory", "keys", "center",
    "map", "menu", "quicksave", "quickload", "recall", "itemcount", "weaponwheel", "quickinventory",
    "objectivelog",
};

static const char *const action_labels[NUM_BUTTON_ACTIONS] = {
    "NOTHING", "FIRE", "USE", "JUMP", "WALK / RUN", "PREV WEAPON", "NEXT WEAPON",
    "INVENTORY LEFT", "INVENTORY RIGHT", "USE ITEM", "USE HEALTH", "DROP ITEM", "OBJECTIVES", "INVENTORY", "KEYS",
    "CENTER VIEW", "MAP", "MENU", "QUICK SAVE", "QUICK LOAD", "RECALL MESSAGE", "ITEM COUNT",
    "WHEEL / NEXT WEAPON", "QUICK INVENTORY", "OBJECTIVE LOG",
};

// Strife's commands that are keys on a PC (m_controls.c): the controller posts a key's press as its button goes down
// and its release as it comes up, as a keyboard would. The status bar (st_stuff.c) shows the objectives, inventory
// and keys while their key is held; g_game.c reads health, drop and centring from the keys held; the menu
// (m_menu.c) takes quick save and load, and the map (am_map.c) its zoom and follow keys.
enum
{
    KEY_SLOT_USE_HEALTH,
    KEY_SLOT_DROP_ITEM,
    KEY_SLOT_OBJECTIVES,
    KEY_SLOT_INVENTORY,
    KEY_SLOT_KEYS,
    KEY_SLOT_CENTER,
    KEY_SLOT_QUICKSAVE,
    KEY_SLOT_QUICKLOAD,
    KEY_SLOT_RECALL,
    KEY_SLOT_ITEM_COUNT,
    KEY_SLOT_MAP_ZOOM_OUT,
    KEY_SLOT_MAP_ZOOM_IN,
    KEY_SLOT_MAP_FOLLOW,
    NUM_KEY_SLOTS
};

static int *const slot_keys[NUM_KEY_SLOTS] = {
    &key_usehealth, &key_invdrop, &key_mission, &key_invpop, &key_invkey, &key_lookcenter,
    &key_menu_qsave, &key_menu_qload, &key_message_refresh, &key_invquery,
    &key_map_zoomout, &key_map_zoomin, &key_map_follow,
};

// Whether each key is held this frame, and the key whose press was posted (0 if none), so it's the one released
// even if the setting changes in between.
static boolean slot_wanted[NUM_KEY_SLOTS];
static int slot_posted[NUM_KEY_SLOTS];

static void PostKey(evtype_t type, int key)
{
    event_t ev;

    memset(&ev, 0, sizeof(ev));
    ev.type = type;
    // data2 is the character typed: the status bar keeps the objectives up only while it's the key itself
    // (st_stuff.c, st_popupdisplaytics).
    ev.data1 = ev.data2 = ev.data3 = key;
    D_PostEvent(&ev);
}

// Posts the presses and releases since the last frame.
static void PostKeys(void)
{
    for (int slot = 0; slot < NUM_KEY_SLOTS; slot++)
    {
        if (slot_wanted[slot] && slot_posted[slot] == 0 && *slot_keys[slot] > 0)
        {
            slot_posted[slot] = *slot_keys[slot];
            PostKey(ev_keydown, slot_posted[slot]);
        }
        else if (!slot_wanted[slot] && slot_posted[slot] != 0)
        {
            PostKey(ev_keyup, slot_posted[slot]);
            slot_posted[slot] = 0;
        }
    }
}

// Lets go of every key: as a menu opens, or the Guide.
static void ReleaseKeys(void)
{
    memset(slot_wanted, 0, sizeof(slot_wanted));
    PostKeys();
}

// The settings as m_config.c keeps them, and the setting each button's action was last read from.
static char *button_settings[NUM_MAPPED_BUTTONS];
static const char *button_read_from[NUM_MAPPED_BUTTONS];
static int button_action[NUM_MAPPED_BUTTONS];

static int ActionFromSetting(const char *setting)
{
    if (setting != NULL)
    {
        for (int action = 0; action < NUM_BUTTON_ACTIONS; action++)
        {
            if (!strcasecmp(setting, action_settings[action]))
            {
                return action;
            }
        }
    }

    return -1;
}

// Reads a button's action again if its setting changed (the settings file was read, or the menu changed it).
static int ButtonAction(int button)
{
    if (button_settings[button] != button_read_from[button])
    {
        int action = ActionFromSetting(button_settings[button]);

        if (action < 0)
        {
            printf("strife360: joystick_button_%s \"%s\" isn't an action; it's %s\n", mapped_buttons[button].setting,
                   button_settings[button] != NULL ? button_settings[button] : "",
                   action_settings[mapped_buttons[button].default_action]);
            action = mapped_buttons[button].default_action;
            button_settings[button] = (char *) action_settings[action];
        }

        button_action[button] = action;
        button_read_from[button] = button_settings[button];
    }

    return button_action[button];
}

int I_ButtonAction(int button)
{
    return ButtonAction(button);
}

void I_SetButtonAction(int button, int action)
{
    if (button >= 0 && button < NUM_MAPPED_BUTTONS && action >= 0 && action < NUM_BUTTON_ACTIONS)
    {
        button_settings[button] = (char *) action_settings[action];
    }
}

void I_ResetButtonActions(void)
{
    for (int button = 0; button < NUM_MAPPED_BUTTONS; button++)
    {
        button_settings[button] = (char *) action_settings[mapped_buttons[button].default_action];
    }
}

const char *I_MappedButtonLabel(int button)
{
    return mapped_buttons[button].label;
}

const char *I_ButtonActionLabel(int action)
{
    return action_labels[action];
}

// With always run on, the speed button walks while it's held: Strife runs with its speed button past the 20 it
// knows, and walks with none (g_game.c). With always run off, the speed button is an ordinary button that runs.
static void SetSpeedButton(boolean held)
{
    if (joystick_always_run)
    {
        joybspeed = held ? NO_SPEED_BUTTON : ALWAYS_RUN_BUTTON;
    }
    else
    {
        joybspeed = VB_SPEED;
    }
}

static void SetButtonLayout(void)
{
    joybfire = VB_FIRE;
    joybuse = VB_USE;
    joybstrafe = -1;
    joybstrafeleft = -1;
    joybstraferight = -1;
    joybjump = VB_JUMP;
    joybprevweapon = VB_PREV_WEAPON;
    joybnextweapon = VB_NEXT_WEAPON;
    joybmenu = VB_MENU;
    joybautomap = VB_AUTOMAP;
    joybuseartifact = VB_USE_ARTIFACT;
    joybinvleft = VB_INV_LEFT;
    joybinvright = VB_INV_RIGHT;
    joybflyup = VB_FLY_UP;
    joybflydown = VB_FLY_DOWN;
    joybflycenter = VB_FLY_CENTER;
}

static void OpenFirstGamepad(void)
{
    SDL_JoystickID *ids;
    int count = 0;

    ids = SDL_GetGamepads(&count);
    if (ids == NULL)
    {
        return;
    }

    if (count > 0)
    {
        gamepad = SDL_OpenGamepad(ids[0]);
        if (gamepad == NULL)
        {
            printf("I_InitJoystick: SDL_OpenGamepad failed: %s\n", SDL_GetError());
        }
        else
        {
            printf("I_InitJoystick: using \"%s\"\n", SDL_GetGamepadName(gamepad));
        }
    }

    SDL_free(ids);
}

// The button layout's version, kept in crispy-strife.cfg as joystick_layout_version. The settings file keeps every
// button's action, so a new default never reached a settings file written before it: 0.6 made RB the weapon wheel and
// Y the quick inventory, yet a file from 0.5 still said "nextweapon" and "inventory", and the wheel never opened.
#define LAYOUT_VERSION 1
static int layout_version = 0;

static int MappedButton(const char *setting)
{
    for (int button = 0; button < NUM_MAPPED_BUTTONS; button++)
    {
        if (!strcasecmp(mapped_buttons[button].setting, setting))
        {
            return button;
        }
    }

    return -1;
}

// Moves a button from its old default to its new one, if it's still at the old: a button the player chose an action
// for keeps it.
static void MigrateButton(const char *setting, const char *old_action)
{
    const int button = MappedButton(setting);

    if (button >= 0 && button_settings[button] != NULL && !strcasecmp(button_settings[button], old_action))
    {
        button_settings[button] = (char *) action_settings[mapped_buttons[button].default_action];
        printf("I_InitJoystick: joystick_button_%s \"%s\" is now \"%s\", the new default\n", setting, old_action,
               button_settings[button]);
    }
}

static void MigrateButtonLayout(void)
{
    if (layout_version < 1)
    {
        // 0.6: RB's weapon wheel (a tap still the next weapon), Y's quick inventory.
        MigrateButton("rb", "nextweapon");
        MigrateButton("y", "inventory");
    }

    layout_version = LAYOUT_VERSION;
}

void I_InitJoystick(void)
{
    // The settings file has been read by now (d_main.c).
    MigrateButtonLayout();

    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    {
        printf("I_InitJoystick: SDL_InitSubSystem failed: %s\n", SDL_GetError());
        return;
    }

    joystick_initialized = true;
    use_analog = 1;
    SetButtonLayout();
    OpenFirstGamepad();

    I_AtExit(I_ShutdownJoystick, true);
}

void I_ShutdownJoystick(void)
{
    if (gamepad != NULL)
    {
        SDL_CloseGamepad(gamepad);
        gamepad = NULL;
    }

    if (joystick_initialized)
    {
        SDL_QuitSubSystem(SDL_INIT_GAMEPAD);
        joystick_initialized = false;
    }
}

static boolean Pressed(SDL_GamepadButton button)
{
    return SDL_GetGamepadButton(gamepad, button);
}

static boolean TriggerPressed(SDL_GamepadAxis trigger)
{
    return SDL_GetGamepadAxis(gamepad, trigger) > TRIGGER_THRESHOLD;
}

static int Axis(SDL_GamepadAxis axis)
{
    int value = SDL_GetGamepadAxis(gamepad, axis);
    const int dead_zone = joystick_dead_zone * 32768 / 100;

    if (value < dead_zone && value > -dead_zone)
    {
        return 0;
    }

    // Fixed point, -1 to 1.
    return value * (FRACUNIT / 32768);
}

static int Direction(int x, int y)
{
    int direction = JOY_DIR_NONE;

    if (y < -DIRECTION_DEAD_ZONE) direction |= JOY_DIR_UP;
    if (y > DIRECTION_DEAD_ZONE) direction |= JOY_DIR_DOWN;
    if (x < -DIRECTION_DEAD_ZONE) direction |= JOY_DIR_LEFT;
    if (x > DIRECTION_DEAD_ZONE) direction |= JOY_DIR_RIGHT;

    return direction;
}

static int DirectionalInput(void)
{
    int dpad = JOY_DIR_NONE;

    if (Pressed(SDL_GAMEPAD_BUTTON_DPAD_UP)) dpad |= JOY_DIR_UP;
    if (Pressed(SDL_GAMEPAD_BUTTON_DPAD_DOWN)) dpad |= JOY_DIR_DOWN;
    if (Pressed(SDL_GAMEPAD_BUTTON_DPAD_LEFT)) dpad |= JOY_DIR_LEFT;
    if (Pressed(SDL_GAMEPAD_BUTTON_DPAD_RIGHT)) dpad |= JOY_DIR_RIGHT;

    const int left = Direction(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTX),
                               SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_LEFTY));
    const int right = Direction(SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTX),
                                SDL_GetGamepadAxis(gamepad, SDL_GAMEPAD_AXIS_RIGHTY));

    return (dpad << DPAD_SHIFT) | (left << LSTICK_SHIFT) | (right << RSTICK_SHIFT);
}

static int ButtonState(void)
{
    int buttons = 0;
    const boolean bumpers = Pressed(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) && Pressed(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER);

#define SET(vb) (buttons |= 1 << (vb))

    if (Pressed(SDL_GAMEPAD_BUTTON_START)) SET(VB_MENU);
    if (bumpers && Pressed(SDL_GAMEPAD_BUTTON_BACK)) SET(JOY_DEV_COMBO_BUTTON);

    if (S360_MenuUp())
    {
        // The menus and conversations read fire as select and use as back (m_menu.c); the weapon buttons are kept
        // for the menus' page buttons.
        ReleaseKeys();
        if (Pressed(SDL_GAMEPAD_BUTTON_SOUTH)) SET(VB_FIRE);
        if (Pressed(SDL_GAMEPAD_BUTTON_EAST)) SET(VB_USE);
        if (!bumpers && Pressed(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) SET(VB_PREV_WEAPON);
        if (!bumpers && Pressed(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) SET(VB_NEXT_WEAPON);
        // Y deletes a save on the save and load screens (m_menu.c).
        if (Pressed(SDL_GAMEPAD_BUTTON_NORTH)) SET(VB_JUMP);
        return buttons;
    }

    memset(slot_wanted, 0, sizeof(slot_wanted));

    // On the map the bumpers zoom and the right stick's click follows the player or lets the map scroll
    // (am_map.c's keys), whatever they do in the game.
    if (automapactive)
    {
        slot_wanted[KEY_SLOT_MAP_ZOOM_OUT] = Pressed(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER) && !bumpers;
        slot_wanted[KEY_SLOT_MAP_ZOOM_IN] = Pressed(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER) && !bumpers;
        slot_wanted[KEY_SLOT_MAP_FOLLOW] = Pressed(SDL_GAMEPAD_BUTTON_RIGHT_STICK);
    }

    boolean speed_held = false;
    boolean wheel_held = false;

    for (int button = 0; button < NUM_MAPPED_BUTTONS; button++)
    {
        const mapped_button_t *mapped = &mapped_buttons[button];
        const int sdl_button = mapped->sdl_button;
        const boolean held = sdl_button >= 0 ? Pressed((SDL_GamepadButton) sdl_button)
                                             : TriggerPressed((SDL_GamepadAxis) mapped->sdl_trigger);
        // Read for every button, held or not, so a setting that isn't an action is in the log from the start.
        const int action = ButtonAction(button);

        if (!held)
        {
            continue;
        }

        // The map's buttons, and Back while both bumpers are held (the developer menu's combination).
        if (automapactive && (sdl_button == SDL_GAMEPAD_BUTTON_LEFT_SHOULDER
                              || sdl_button == SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER
                              || sdl_button == SDL_GAMEPAD_BUTTON_RIGHT_STICK))
        {
            continue;
        }
        if (bumpers && sdl_button == SDL_GAMEPAD_BUTTON_BACK)
        {
            continue;
        }

        switch (action)
        {
            case ACTION_FIRE:        SET(VB_FIRE); break;
            case ACTION_USE:         SET(VB_USE); break;
            case ACTION_JUMP:        SET(VB_JUMP); break;
            case ACTION_SPEED:       SET(VB_SPEED); speed_held = true; break;
            case ACTION_PREV_WEAPON: SET(VB_PREV_WEAPON); break;
            case ACTION_NEXT_WEAPON: SET(VB_NEXT_WEAPON); break;
            case ACTION_INV_LEFT:    SET(VB_INV_LEFT); break;
            case ACTION_INV_RIGHT:   SET(VB_INV_RIGHT); break;
            case ACTION_USE_ITEM:    SET(VB_USE_ARTIFACT); break;
            case ACTION_USE_HEALTH:  slot_wanted[KEY_SLOT_USE_HEALTH] = true; break;
            case ACTION_DROP_ITEM:   slot_wanted[KEY_SLOT_DROP_ITEM] = true; break;
            case ACTION_OBJECTIVES:  slot_wanted[KEY_SLOT_OBJECTIVES] = true; break;
            case ACTION_INVENTORY:   slot_wanted[KEY_SLOT_INVENTORY] = true; break;
            case ACTION_KEYS:        slot_wanted[KEY_SLOT_KEYS] = true; break;
            case ACTION_CENTER:      slot_wanted[KEY_SLOT_CENTER] = true; break;
            case ACTION_MAP:         SET(VB_AUTOMAP); break;
            case ACTION_MENU:        SET(VB_MENU); break;
            case ACTION_QUICKSAVE:   slot_wanted[KEY_SLOT_QUICKSAVE] = true; break;
            case ACTION_QUICKLOAD:   slot_wanted[KEY_SLOT_QUICKLOAD] = true; break;
            case ACTION_RECALL:      slot_wanted[KEY_SLOT_RECALL] = true; break;
            case ACTION_ITEM_COUNT:  slot_wanted[KEY_SLOT_ITEM_COUNT] = true; break;
            // Not while LB + RB are held for the cheat menu's combination.
            case ACTION_WEAPON_WHEEL: if (!bumpers) wheel_held = true; break;
            case ACTION_QUICK_INVENTORY: SET(JOY_QUICK_INVENTORY_BUTTON); break;
            case ACTION_OBJECTIVE_LOG: SET(JOY_OBJECTIVE_LOG_BUTTON); break;
            default: break;
        }
    }

    // The weapon wheel's button: held past WHEEL_HOLD_MS it opens the wheel (strife/strife360.c), for as long as
    // it's held; let go sooner, it's the next weapon, for one frame.
    {
        static boolean was_held = false;
        static int held_since;
        const int now = (int) SDL_GetTicks();

        if (wheel_held)
        {
            if (!was_held)
            {
                held_since = now;
            }
            if (now - held_since >= WHEEL_HOLD_MS)
            {
                SET(JOY_WEAPON_WHEEL_BUTTON);
            }
        }
        else if (was_held && now - held_since < WHEEL_HOLD_MS)
        {
            SET(VB_NEXT_WEAPON);
        }

        was_held = wheel_held;
    }

    SetSpeedButton(speed_held);
    PostKeys();

#undef SET

    return buttons;
}

static boolean SystemUIOpen(void);

void I_UpdateJoystick(void)
{
    event_t ev;

    if (!joystick_initialized)
    {
        return;
    }

    // Reads the controllers. Nothing else reads SDL's events, so they're dropped rather than left to pile up.
    SDL_PumpEvents();
    SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);

    // Asked once a frame, controller or not (xsdk's docs/GUIDE.md).
    const boolean ui_open = SystemUIOpen();

    if (gamepad != NULL && !SDL_GamepadConnected(gamepad))
    {
        SDL_CloseGamepad(gamepad);
        gamepad = NULL;
    }

    if (gamepad == NULL)
    {
        OpenFirstGamepad();
        if (gamepad == NULL)
        {
            return;
        }
    }

    // The configuration file can't move the buttons.
    SetButtonLayout();

    // While the Guide or a dialog of the console's is up, the game's menu is open and the controller reads as let go.
    if (ui_open)
    {
        ev.type = ev_joystick;
        ev.data1 = ev.data2 = ev.data3 = ev.data4 = ev.data5 = ev.data6 = 0;
        SetSpeedButton(false);
        ReleaseKeys();
        D_PostEvent(&ev);
        return;
    }

    // ButtonState posts the key presses first, so they come before this frame's joystick event.
    ev.data1 = ButtonState();
    ev.type = ev_joystick;
    ev.data2 = Axis(SDL_GAMEPAD_AXIS_RIGHTX);    // turn
    ev.data3 = Axis(SDL_GAMEPAD_AXIS_LEFTY);     // forward and back
    ev.data4 = Axis(SDL_GAMEPAD_AXIS_LEFTX);     // strafe
    ev.data5 = Axis(SDL_GAMEPAD_AXIS_RIGHTY);    // look
    if (joystick_look_invert)
    {
        ev.data5 = -ev.data5;
    }
    ev.data6 = DirectionalInput();

    D_PostEvent(&ev);
}

// Whether the Guide or one of the console's dialogs is up (xsdk_system_ui_open, asked once a frame); as it opens, the
// game's menu opens and the controller stops shaking.
static boolean SystemUIOpen(void)
{
    static boolean was_open = false;
    const boolean open = xsdk_system_ui_open();

    if (open && !was_open)
    {
        if (gamepad != NULL)
        {
            SDL_RumbleGamepad(gamepad, 0, 0, 0);
        }
        S360_SystemUIOpened();
    }

    was_open = open;
    return open;
}

void I_Rumble(int strength, int ms)
{
    if (!joystick_vibration || gamepad == NULL || strength <= 0)
    {
        return;
    }

    // Options > 360 Settings' Vibration: Light 60%, Normal as given, Strong 140%.
    switch (joystick_vibration)
    {
        case VIBRATION_LIGHT:  strength = strength * 6 / 10; break;
        case VIBRATION_STRONG: strength = strength * 14 / 10; break;
        default: break;
    }

    if (strength > 100)
    {
        strength = 100;
    }

    // The left motor is the heavy one, the right the light one.
    SDL_RumbleGamepad(gamepad, (Uint16) (strength * 65535 / 100), (Uint16) (strength * 65535 / 160), (Uint32) ms);
}

void I_BindJoystickVariables(void)
{
    M_BindIntVariable("use_analog",                 &use_analog);
    M_BindIntVariable("joystick_turn_sensitivity",  &joystick_turn_sensitivity);
    M_BindIntVariable("joystick_move_sensitivity",  &joystick_move_sensitivity);
    M_BindIntVariable("joystick_look_sensitivity",  &joystick_look_sensitivity);
    M_BindIntVariable("joystick_look_invert",       &joystick_look_invert);
    M_BindIntVariable("joystick_dead_zone",         &joystick_dead_zone);
    M_BindIntVariable("joystick_always_run",        &joystick_always_run);
    M_BindIntVariable("joystick_vibration",         &joystick_vibration);
    M_BindIntVariable("joystick_layout_version",    &layout_version);

    for (int button = 0; button < NUM_MAPPED_BUTTONS; button++)
    {
        char name[40];

        button_settings[button] = (char *) action_settings[mapped_buttons[button].default_action];
        M_snprintf(name, sizeof(name), "joystick_button_%s", mapped_buttons[button].setting);
        // m_config.c keeps the name.
        M_BindStringVariable(M_StringDuplicate(name), &button_settings[button]);
    }
}
