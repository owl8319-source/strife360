// Strife 360: Chocolate Doom's i_joystick.h without SDL. i_joystick.c reads the Xbox 360 controller through SDL3
// and posts ev_joystick events in the form Chocolate Doom's game code expects.

#ifndef __I_JOYSTICK__
#define __I_JOYSTICK__

// Virtual buttons the game code knows by number (joyb* variables in m_controls.c).
#define NUM_VIRTUAL_BUTTONS 17
#define MAX_VIRTUAL_BUTTONS 20

#define TRIGGER_THRESHOLD (30 * 32767 / 255)

// The virtual button held while LB, RB and Back are all held: the developer cheat menu's combination
// (src/strife/strife360.c). Past the buttons the joyb* variables name.
#define JOY_DEV_COMBO_BUTTON 12

// Hexen 360's map buttons; Strife 360 presses am_map.c's keys instead (i_joystick.c).
#define JOY_MAP_ZOOM_OUT_BUTTON 15
#define JOY_MAP_ZOOM_IN_BUTTON 16
#define JOY_MAP_FOLLOW_BUTTON 17

// Hexen 360's quick save and load buttons; Strife 360 presses F6 and F9's keys instead (i_joystick.c).
#define JOY_QUICKSAVE_BUTTON 18
#define JOY_QUICKLOAD_BUTTON 19

// Strife 360: past the buttons Strife's g_game.c reads (MAX_JOY_BUTTONS, 20), so only strife360.c sees them: the
// weapon wheel open (its button held past a moment), the quick inventory's button held, the objective log's pressed.
#define JOY_WEAPON_WHEEL_BUTTON 21
#define JOY_QUICK_INVENTORY_BUTTON 22
#define JOY_OBJECTIVE_LOG_BUTTON 23

// Strife 360: joystick_vibration's values. 1, Normal, is what 0.4 and earlier kept for on.
enum
{
    VIBRATION_OFF,
    VIBRATION_NORMAL,
    VIBRATION_STRONG,
    VIBRATION_LIGHT,
};

// Directional input in an ev_joystick's data6, as the menus read it.
#define DPAD_SHIFT 0
#define LSTICK_SHIFT 4
#define RSTICK_SHIFT 8

#define JOY_GET_DPAD(x) (((x) >> DPAD_SHIFT) & 0xf)
#define JOY_GET_LSTICK(x) (((x) >> LSTICK_SHIFT) & 0xf)
#define JOY_GET_RSTICK(x) (((x) >> RSTICK_SHIFT) & 0xf)

enum
{
    JOY_DIR_NONE = 0x0,
    JOY_DIR_UP = 0x1,
    JOY_DIR_DOWN = 0x2,
    JOY_DIR_LEFT = 0x4,
    JOY_DIR_RIGHT = 0x8
};

extern int use_analog;
extern int joystick_turn_sensitivity;
extern int joystick_move_sensitivity;
extern int joystick_look_sensitivity;

// Strife 360: the Controller menu's settings kept in crispy-strife.cfg.
extern int joystick_look_invert;
extern int joystick_dead_zone;
extern int joystick_always_run;
extern int joystick_vibration;

// Strife 360: shakes the controller, strength 0 to 100, for about ms milliseconds, if vibration is on.
void I_Rumble(int strength, int ms);

// Strife 360: the buttons that can be given other actions, in the order the Button Layout menu lists them
// (xenon/i_joystick.c), and the actions. Start always opens the menu. Each is kept in crispy-strife.cfg as
// joystick_button_<name> "<action>".
#define NUM_MAPPED_BUTTONS 15
#define NUM_BUTTON_ACTIONS 25

int I_ButtonAction(int button);
void I_SetButtonAction(int button, int action);
void I_ResetButtonActions(void);
// What the Button Layout menu shows for a button and an action.
const char *I_MappedButtonLabel(int button);
const char *I_ButtonActionLabel(int action);

void I_InitJoystick(void);
void I_ShutdownJoystick(void);
void I_UpdateJoystick(void);

void I_BindJoystickVariables(void);

#endif
